"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_semver_parity.py
Description: Cross-language parity guard ensuring include/types/semver_spec.json,
             include/types/SemVer.hpp, and scripts/semver_tags.py agree exactly
             on channel names, precedence values, and numeric bounds, and that
             no Python script re-implements SemVer parsing or channel tables.
"""

import ast
import json
import os
import re
import sys

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO_ROOT = os.path.dirname(SCRIPTS)
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import semver_tags  # noqa: E402

SPEC_PATH = os.path.join(REPO_ROOT, "include", "types", "semver_spec.json")
HPP_PATH = os.path.join(REPO_ROOT, "include", "types", "SemVer.hpp")


def _parse_cpp_enum_channels(hpp_text: str) -> list[tuple[str, int]]:
    m = re.search(r"enum\s+class\s+Channel\s*:\s*uint8_t\s*\{([^}]+)\}", hpp_text)
    assert m, "Could not find enum class Channel in include/types/SemVer.hpp"
    entries: list[tuple[str, int]] = []
    for line in m.group(1).splitlines():
        clean = line.split("//", 1)[0].strip().rstrip(",")
        if not clean:
            continue
        em = re.match(r"^([A-Z_]+)\s*=\s*(\d+)$", clean)
        assert em, f"Unexpected enum entry syntax: {clean!r}"
        entries.append((em.group(1).lower(), int(em.group(2))))
    return entries


def test_spec_python_and_cpp_channels_match():
    with open(SPEC_PATH, "r", encoding="utf-8") as fh:
        spec = json.load(fh)
    with open(HPP_PATH, "r", encoding="utf-8") as fh:
        hpp = fh.read()

    expected_channels = tuple(spec["channels"])
    assert semver_tags.CHANNELS == expected_channels
    assert semver_tags.RANK == {name: idx for idx, name in enumerate(expected_channels)}
    assert semver_tags.MAX_COMPONENT == spec["max_component"] == 0xFFFFFFFF

    cpp_entries = _parse_cpp_enum_channels(hpp)
    assert cpp_entries == [(name, idx) for idx, name in enumerate(expected_channels)]
    assert f"kChannelCount = {len(expected_channels)};" in hpp
    assert "kMaxVersionComponent = UINT32_MAX;" in hpp


@pytest.mark.parametrize(
    "script_name",
    [
        "inject_version.py",
        "deploy_release.py",
        "generate_manifest.py",
        "next_version.py",
        "test_ota_pagination.py",
    ],
)
def test_no_duplicate_semver_definitions_in_python_scripts(script_name):
    path = os.path.join(SCRIPTS, script_name)
    with open(path, "r", encoding="utf-8") as fh:
        source = fh.read()

    tree = ast.parse(source, filename=script_name)
    imports_semver_tags = False
    for node in ast.walk(tree):
        if isinstance(node, ast.Import) and any(a.name == "semver_tags" for a in node.names):
            imports_semver_tags = True
        if isinstance(node, ast.ImportFrom) and node.module == "semver_tags":
            imports_semver_tags = True
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name):
                    assert target.id not in {"_SEMVER_RE", "SEMVER_RE", "_CHANNEL_MAP", "CHANNEL_ORDER"}, (
                        f"{script_name} must not redefine {target.id}"
                    )
        if isinstance(node, ast.ClassDef):
            assert node.name != "FirmwareVersion", f"{script_name} must not redefine FirmwareVersion"
        if isinstance(node, ast.FunctionDef):
            assert node.name not in {"parse_version", "get_channel_floor"}, (
                f"{script_name} must not redefine {node.name}()"
            )

    assert imports_semver_tags, f"{script_name} must import semver_tags"


@pytest.mark.parametrize(
    "tag,expected",
    [
        ("v3.1.0", (3, 1, 0, "stable", 0)),
        ("V3.1.0", (3, 1, 0, "stable", 0)),
        ("3.1.0", (3, 1, 0, "stable", 0)),
        ("v0.0.7-beta", (0, 0, 7, "beta", 0)),
        ("v0.0.12-dev.93", (0, 0, 12, "dev", 93)),
        ("v1.0.0-beta.64", (1, 0, 0, "beta", 64)),
        ("v256.0.0", (256, 0, 0, "stable", 0)),
        ("v4294967295.4294967295.4294967295-rc.4294967295", (4294967295, 4294967295, 4294967295, "rc", 4294967295)),
    ],
)
def test_strict_valid_tags(tag, expected):
    ver = semver_tags.parse_tag_strict(tag)
    assert (ver.major, ver.minor, ver.patch, ver.channel, ver.pre) == expected


@pytest.mark.parametrize(
    "bad_tag",
    [
        "",
        "garbage",
        "1.2",
        "2.foo",
        "v1.0.0-alpha.1",
        "v1.0.0-.1",
        "v1.0.0-devfoo",
        "v1.0.0-beta.",
        "v1.0.0-stable.1",
        "v01.0.0",
        "v1.0.0-beta.01",
        "-1.0.0",
        "1.0.0+build.1",
        "v4294967296.0.0",
        "v1.0.0-beta.4294967296",
    ],
)
def test_strict_rejects_invalid_and_overflow_tags(bad_tag):
    with pytest.raises(ValueError):
        semver_tags.parse_tag_strict(bad_tag)
