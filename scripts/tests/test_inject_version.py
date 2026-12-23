"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_inject_version.py
Description: pytest suite for scripts/inject_version.py covering SemVer tag
             parsing, untagged fallback channel (3 = STABLE), build flag
             injection, and idempotent .pio/ota_project_ver.cmake generation.

    Run: python3 -m pytest scripts/tests/test_inject_version.py
"""

import os
import sys

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, SCRIPTS)

import inject_version  # noqa: E402


class _FakeEnv:
    def __init__(self, project_dir, initial_flags=None):
        self.project_dir = project_dir
        self.build_flags = list(initial_flags or [])
        self.cppdefines = []

    def get(self, key, default=None):
        if key == "BUILD_FLAGS":
            return list(self.build_flags)
        return default

    def subst(self, expr):
        if expr == "$PROJECT_DIR":
            return self.project_dir
        return ""

    def Replace(self, **kwargs):
        if "BUILD_FLAGS" in kwargs:
            self.build_flags = list(kwargs["BUILD_FLAGS"])

    def Append(self, **kwargs):
        if "CPPDEFINES" in kwargs:
            self.cppdefines.extend(kwargs["CPPDEFINES"])


# ---------------------------------------------------------------------------
# _parse_tag()
# ---------------------------------------------------------------------------

def test_parse_tag_stable():
    sort_key, comp = inject_version._parse_tag("v1.2.3")
    assert sort_key == (1, 2, 3, 3, 0)
    assert comp == {
        "major": 1,
        "minor": 2,
        "patch": 3,
        "channel": 3,
        "channel_str": None,
        "pre_num": 0,
    }


def test_parse_tag_rc():
    sort_key, comp = inject_version._parse_tag("v1.2.3-rc.1")
    assert sort_key == (1, 2, 3, 2, 1)
    assert comp == {
        "major": 1,
        "minor": 2,
        "patch": 3,
        "channel": 2,
        "channel_str": "rc",
        "pre_num": 1,
    }


def test_parse_tag_beta():
    sort_key, comp = inject_version._parse_tag("v1.2.3-beta.2")
    assert sort_key == (1, 2, 3, 1, 2)
    assert comp == {
        "major": 1,
        "minor": 2,
        "patch": 3,
        "channel": 1,
        "channel_str": "beta",
        "pre_num": 2,
    }


def test_parse_tag_dev():
    sort_key, comp = inject_version._parse_tag("v1.2.3-dev.4")
    assert sort_key == (1, 2, 3, 0, 4)
    assert comp == {
        "major": 1,
        "minor": 2,
        "patch": 3,
        "channel": 0,
        "channel_str": "dev",
        "pre_num": 4,
    }


def test_parse_tag_overflow_raises():
    with pytest.raises(ValueError, match="out of range"):
        inject_version._parse_tag("v4294967296.0.0")
    with pytest.raises(ValueError, match="out of range"):
        inject_version._parse_tag("v1.0.0-beta.4294967296")


@pytest.mark.parametrize("bad_tag", ["", "not-a-tag", "v1.2", "v1.2.3-alpha.1", "ota-manifest", "v1.2.3.4", "v01.2.3"])
def test_parse_tag_invalid_returns_none(bad_tag):
    assert inject_version._parse_tag(bad_tag) is None


def test_inject_version_high_pre_num_and_large_components(tmp_path, monkeypatch):
    (tmp_path / "platformio.ini").write_text(
        "[platformio]\ndefault_envs = esp32dev\n",
        encoding="utf-8",
    )
    fake_env = _FakeEnv(str(tmp_path))
    monkeypatch.setattr(inject_version, "env", fake_env)
    monkeypatch.setattr(
        inject_version,
        "_get_tags_on_head",
        lambda: ["ota-manifest", "v0.0.12-dev.93", "v0.0.12-beta.4"],
    )

    inject_version.inject_version()

    assert "-DVERSION_MAJOR=0" in fake_env.build_flags
    assert "-DVERSION_MINOR=0" in fake_env.build_flags
    assert "-DVERSION_PATCH=12" in fake_env.build_flags
    assert "-DVERSION_CHANNEL=1" in fake_env.build_flags
    assert "-DVERSION_PRE_NUM=4" in fake_env.build_flags
    assert '-DBUILD_VERSION=\\"0.0.12-beta.4\\"' in fake_env.build_flags


@pytest.mark.parametrize(
    "bad_head_tag",
    ["v1.0.0-alpha.1", "v1.0.0-beta.4294967296", "v01.0.0", "v1.0.0-beta."],
)
def test_inject_version_fails_loudly_on_invalid_semver_candidate(tmp_path, monkeypatch, bad_head_tag):
    (tmp_path / "platformio.ini").write_text(
        "[platformio]\ndefault_envs = esp32dev\n",
        encoding="utf-8",
    )
    fake_env = _FakeEnv(str(tmp_path))
    monkeypatch.setattr(inject_version, "env", fake_env)
    monkeypatch.setattr(inject_version, "_get_tags_on_head", lambda: [bad_head_tag])

    with pytest.raises(ValueError, match="Invalid or out-of-range SemVer tag"):
        inject_version.inject_version()


# ---------------------------------------------------------------------------
# inject_version() fallback channel & CMake propagation
# ---------------------------------------------------------------------------

def test_inject_version_fallback_channel_is_3_when_no_tags(tmp_path, monkeypatch):
    (tmp_path / "platformio.ini").write_text(
        "[platformio]\ndefault_envs = esp32dev, esp32s3nano\n",
        encoding="utf-8",
    )
    fake_env = _FakeEnv(str(tmp_path), initial_flags=["-DVERSION_CHANNEL=15", "-DFOO=1"])
    monkeypatch.setattr(inject_version, "env", fake_env)
    monkeypatch.setattr(inject_version, "_get_tags_on_head", lambda: [])

    inject_version.inject_version()

    assert "-DVERSION_CHANNEL=3" in fake_env.build_flags
    assert "-DVERSION_CHANNEL=15" not in fake_env.build_flags
    assert "-DVERSION_MAJOR=0" in fake_env.build_flags
    assert "-DVERSION_MINOR=0" in fake_env.build_flags
    assert "-DVERSION_PATCH=1" in fake_env.build_flags
    assert '-DBUILD_VERSION=\\"0.0.1\\"' in fake_env.build_flags
    assert "-DMAX_OTA_BOARDS=2" in fake_env.build_flags
    assert "-DFOO=1" in fake_env.build_flags

    cmake_file = tmp_path / ".pio" / "ota_project_ver.cmake"
    assert cmake_file.is_file()
    assert 'set(PROJECT_VER "0.0.1")' in cmake_file.read_text(encoding="utf-8")


# ---------------------------------------------------------------------------
# write_cmake_project_ver()
# ---------------------------------------------------------------------------

def test_write_cmake_project_ver_creates_and_is_idempotent(tmp_path):
    cmake_path = inject_version.write_cmake_project_ver(str(tmp_path), "1.2.3-rc.1")
    expected_path = os.path.join(str(tmp_path), ".pio", "ota_project_ver.cmake")
    assert cmake_path == expected_path
    with open(cmake_path, "r", encoding="utf-8") as fh:
        assert 'set(PROJECT_VER "1.2.3-rc.1")\n' in fh.read()

    # Force a distinct older mtime, then re-run with identical version — must skip rewrite
    os.utime(cmake_path, (1000000000, 1000000000))
    inject_version.write_cmake_project_ver(str(tmp_path), "1.2.3-rc.1")
    assert int(os.stat(cmake_path).st_mtime) == 1000000000

    # Changing version must update the file
    inject_version.write_cmake_project_ver(str(tmp_path), "1.2.3")
    with open(cmake_path, "r", encoding="utf-8") as fh:
        assert 'set(PROJECT_VER "1.2.3")\n' in fh.read()
    assert int(os.stat(cmake_path).st_mtime) != 1000000000
