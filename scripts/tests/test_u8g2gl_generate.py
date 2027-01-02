"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_u8g2gl_generate.py
Description: pytest suite for scripts/u8g2gl_generate.py covering CLI
             resolution, generate/check invocation, hook reporting, exact
             lib_extra_dirs matching, SCons-free import, and regression checks
             ensuring removed build-middleware and npx hooks stay absent.

    Run: pytest scripts/tests/test_u8g2gl_generate.py
"""

import json
import os
import pathlib
import re
import subprocess
import sys
from types import SimpleNamespace

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if SCRIPTS not in sys.path:
    sys.path.insert(0, SCRIPTS)

import u8g2gl_generate  # noqa: E402


class TestResolveCli:
    def test_unset_returns_none(self):
        assert u8g2gl_generate.resolve_cli({}, None) is None

    def test_empty_and_whitespace_return_none(self):
        assert u8g2gl_generate.resolve_cli({"U8G2GL_CLI": "   "}, " \t\n ") is None

    def test_option_used_when_env_unset(self):
        assert u8g2gl_generate.resolve_cli({}, "  /opt/u8g2gl/cli.js  ") == "/opt/u8g2gl/cli.js"

    def test_env_overrides_option(self):
        env = {"U8G2GL_CLI": " /env/cli.js "}
        assert u8g2gl_generate.resolve_cli(env, "/opt/cli.js") == "/env/cli.js"

    def test_expands_tilde(self):
        expected = os.path.expanduser("~/tools/u8g2gl/cli.js")
        assert u8g2gl_generate.resolve_cli({"U8G2GL_CLI": "~/tools/u8g2gl/cli.js"}, None) == expected
        assert u8g2gl_generate.resolve_cli({}, "~/tools/u8g2gl/cli.js") == expected

    def test_path_fallback_disabled_by_default(self):
        assert (
            u8g2gl_generate.resolve_cli({}, None, which=lambda name: "/usr/local/bin/u8g2gl")
            is None
        )

    def test_path_fallback_enabled_finds_binary(self):
        found = u8g2gl_generate.resolve_cli(
            {},
            None,
            allow_path_fallback=True,
            which=lambda name: "/usr/local/bin/u8g2gl" if name == "u8g2gl" else None,
        )
        assert found == "/usr/local/bin/u8g2gl"

    def test_env_beats_path_fallback(self):
        found = u8g2gl_generate.resolve_cli(
            {"U8G2GL_CLI": "/custom/u8g2gl"},
            None,
            allow_path_fallback=True,
            which=lambda name: "/usr/local/bin/u8g2gl",
        )
        assert found == "/custom/u8g2gl"


class TestGenerateUi:
    def test_missing_cli_file_returns_127_without_invoking_runner(self, tmp_path):
        missing = str(tmp_path / "does_not_exist.js")
        called = False

        def fake_runner(*args, **kwargs):
            nonlocal called
            called = True
            return SimpleNamespace(returncode=0, stdout="")

        code, output = u8g2gl_generate.generate_ui(str(tmp_path), missing, runner=fake_runner)
        assert code == 127
        assert not called
        assert "configured CLI not found" in output
        assert missing in output

    def test_missing_node_returns_127(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")

        def fake_runner(*args, **kwargs):
            raise FileNotFoundError("node not found")

        code, output = u8g2gl_generate.generate_ui(str(tmp_path), str(cli), runner=fake_runner)
        assert code == 127
        assert "node is not on PATH" in output

    def test_success_command_shape(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")
        recorded = {}

        def fake_runner(command, **kwargs):
            recorded["command"] = command
            recorded["kwargs"] = kwargs
            return SimpleNamespace(returncode=0, stdout="generated ok\n")

        code, output = u8g2gl_generate.generate_ui(str(tmp_path), str(cli), runner=fake_runner)
        assert code == 0
        assert output == "generated ok\n"
        assert recorded["command"] == [
            "node",
            str(cli),
            "generate",
            u8g2gl_generate.UI_PROJECT,
            "--target",
            u8g2gl_generate.UI_TARGET,
        ]
        assert recorded["kwargs"]["cwd"] == str(tmp_path)
        assert recorded["kwargs"]["stdout"] == subprocess.PIPE
        assert recorded["kwargs"]["stderr"] == subprocess.STDOUT
        assert recorded["kwargs"]["universal_newlines"] is True

    def test_check_flag_command_shape(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")
        recorded = {}

        def fake_runner(command, **kwargs):
            recorded["command"] = command
            return SimpleNamespace(returncode=0, stdout="up to date\n")

        code, output = u8g2gl_generate.generate_ui(
            str(tmp_path), str(cli), check=True, runner=fake_runner
        )
        assert code == 0
        assert output == "up to date\n"
        assert recorded["command"] == [
            "node",
            str(cli),
            "generate",
            "--check",
            u8g2gl_generate.UI_PROJECT,
            "--target",
            u8g2gl_generate.UI_TARGET,
        ]

    def test_nonzero_exit_propagated(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")

        def fake_runner(command, **kwargs):
            return SimpleNamespace(returncode=2, stdout="schema mismatch\n")

        code, output = u8g2gl_generate.generate_ui(str(tmp_path), str(cli), runner=fake_runner)
        assert code == 2
        assert output == "schema mismatch\n"

    def test_binary_cli_invoked_directly_without_node(self, tmp_path):
        cli = tmp_path / "u8g2gl"
        cli.write_text("#!/bin/sh\n", encoding="utf-8")
        cli.chmod(0o755)
        recorded = {}

        def fake_runner(command, **kwargs):
            recorded["command"] = command
            recorded["kwargs"] = kwargs
            return SimpleNamespace(returncode=0, stdout="ok\n")

        code, output = u8g2gl_generate.generate_ui(
            str(tmp_path), str(cli), check=True, runner=fake_runner
        )
        assert code == 0
        assert output == "ok\n"
        assert recorded["command"] == [
            str(cli),
            "generate",
            "--check",
            u8g2gl_generate.UI_PROJECT,
            "--target",
            u8g2gl_generate.UI_TARGET,
        ]

    def test_binary_permission_error_returns_127(self, tmp_path):
        cli = tmp_path / "u8g2gl"
        cli.write_text("not executable", encoding="utf-8")

        def fake_runner(command, **kwargs):
            raise PermissionError("permission denied")

        code, output = u8g2gl_generate.generate_ui(str(tmp_path), str(cli), runner=fake_runner)
        assert code == 127
        assert "not executable" in output


class TestRunHook:
    def test_unset_skips_subprocess_and_returns_zero(self, tmp_path):
        lines = []
        called = False

        def fake_runner(*args, **kwargs):
            nonlocal called
            called = True
            return SimpleNamespace(returncode=0, stdout="")

        code = u8g2gl_generate.run_hook(
            str(tmp_path), {}, None, out=lines.append, runner=fake_runner
        )
        assert code == 0
        assert not called
        assert len(lines) == 1
        assert f"{u8g2gl_generate.UI_PROJECT}/generated" in lines[0]

    def test_success_returns_zero(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")
        lines = []
        recorded = {}

        def fake_runner(command, **kwargs):
            recorded["command"] = command
            return SimpleNamespace(returncode=0, stdout="done\n")

        code = u8g2gl_generate.run_hook(
            str(tmp_path),
            {"U8G2GL_CLI": str(cli)},
            None,
            check=True,
            out=lines.append,
            runner=fake_runner,
        )
        assert code == 0
        assert "--check" in recorded["command"]
        assert any("done" in line for line in lines)
        assert not any("FAILED" in line for line in lines)

    def test_failure_prints_error_and_returns_exit_code(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")
        lines = []

        def fake_runner(command, **kwargs):
            return SimpleNamespace(returncode=3, stdout="bad xml\n")

        code = u8g2gl_generate.run_hook(
            str(tmp_path),
            {},
            str(cli),
            out=lines.append,
            runner=fake_runner,
        )
        assert code == 3
        assert any("bad xml" in line for line in lines)
        assert any("FAILED (exit 3)" in line for line in lines)


class TestMainAllMode:
    def test_all_and_check_invokes_both_projects_via_path_fallback(self, tmp_path):
        cli = tmp_path / "u8g2gl"
        cli.write_text("#!/bin/sh\n", encoding="utf-8")
        cli.chmod(0o755)
        commands = []
        lines = []

        def fake_runner(command, **kwargs):
            commands.append(command)
            return SimpleNamespace(returncode=0, stdout="ok\n")

        code = u8g2gl_generate.main(
            ["--all", "--check", str(tmp_path)],
            environ={},
            out=lines.append,
            runner=fake_runner,
            which=lambda name: str(cli) if name == "u8g2gl" else None,
        )
        assert code == 0
        assert commands == [
            [str(cli), "generate", "--check", u8g2gl_generate.UI_PROJECT, "--target", "ssd1322"],
            [
                str(cli),
                "generate",
                "--check",
                u8g2gl_generate.SAMPLE_APP_UI_PROJECT,
                "--target",
                "ssd1322",
            ],
        ]

    def test_all_reports_both_and_returns_first_error(self, tmp_path):
        cli = tmp_path / "cli.js"
        cli.write_text("// stub", encoding="utf-8")
        commands = []
        lines = []

        def fake_runner(command, **kwargs):
            commands.append(command)
            return SimpleNamespace(returncode=2 if len(commands) == 1 else 0, stdout="drift\n")

        code = u8g2gl_generate.main(
            ["--all", str(tmp_path)],
            environ={"U8G2GL_CLI": str(cli)},
            out=lines.append,
            runner=fake_runner,
        )
        assert code == 2
        assert len(commands) == 2
        assert any(u8g2gl_generate.UI_PROJECT in line for line in lines)
        assert any(u8g2gl_generate.SAMPLE_APP_UI_PROJECT in line for line in lines)


class TestEnvUsesUi:
    @pytest.mark.parametrize(
        "value,expected",
        [
            ("uidesign/ssd1322-256x64", True),
            ("./uidesign/ssd1322-256x64/", True),
            ("uidesign\\ssd1322-256x64", True),
            ("modules, uidesign/ssd1322-256x64", True),
            ("\n    modules\n    uidesign/ssd1322-256x64\n", True),
            (["modules", "uidesign/ssd1322-256x64"], True),
            (("modules", "uidesign/ssd1322-256x64/"), True),
            ("", False),
            (None, False),
            ([], False),
            ("modules", False),
            ("uidesign/crowpanel-128-rotary", False),
            ("uidesign/ssd1322-256x64-extra", False),
            ("uidesign/ssd1322-256x640", False),
            ("other/uidesign/ssd1322-256x64", False),
            ("uidesign/ssd1322", False),
        ],
    )
    def test_matching(self, value, expected):
        assert u8g2gl_generate.env_uses_ui(value) is expected


def test_scons_free_import_and_no_middleware_or_npx():
    assert u8g2gl_generate.env is None
    script_path = pathlib.Path(SCRIPTS) / "u8g2gl_generate.py"
    source = script_path.read_text(encoding="utf-8")
    assert "AddBuildMiddleware" not in source
    assert "npx" not in source
    assert "capacity_header_path" not in source
    assert "capacity_cc_flags" not in source
    assert "CAPACITY_HEADER" not in source
    assert "RUNTIME_SOURCES" not in source


REPO_ROOT = pathlib.Path(SCRIPTS).parent


class TestU8g2glPinConsistency:
    """Ensure all 7 build/manifest pin files agree on the exact U8G2GL ref."""

    _GIT_URL_RE = re.compile(r"https://github\.com/cblabs-org/u8g2gl\.git#([^\s\"',]+)")
    _CMAKE_PIN_RE = re.compile(r'set\(U8G2GL_PINNED_SHA\s+"([^"]+)"\)')
    _MAIN_CPP_COMMENT_RE = re.compile(r"cblabs-org/u8g2gl#([^\s,;)]+)")

    @staticmethod
    def _json_u8g2gl_ref(path):
        data = json.loads(path.read_text(encoding="utf-8"))
        deps = [d for d in data.get("dependencies", []) if d.get("name") == "u8g2gl"]
        assert len(deps) == 1, f"{path}: expected exactly 1 u8g2gl dependency, got {deps}"
        match = TestU8g2glPinConsistency._GIT_URL_RE.fullmatch(deps[0]["version"])
        assert match, f"{path}: unexpected u8g2gl version {deps[0]['version']!r}"
        return match.group(1)

    @staticmethod
    def _ini_u8g2gl_refs(path):
        text = path.read_text(encoding="utf-8")
        refs = TestU8g2glPinConsistency._GIT_URL_RE.findall(text)
        assert refs, f"{path}: no u8g2gl git URL pin found"
        return refs

    def test_all_seven_pin_files_match(self):
        refs = {}
        for rel in (
            "platformio.ini",
            "sample-app/platformio.ini",
            "template-app/platformio.ini",
        ):
            found = self._ini_u8g2gl_refs(REPO_ROOT / rel)
            assert len(set(found)) == 1, f"{rel}: inconsistent u8g2gl refs {found}"
            refs[rel] = found[0]

        for rel in (
            "modules/U8G2GLDisplay/library.json",
            "uidesign/ssd1322-256x64/u8g2gl/library.json",
            "sample-app/uidesign/ssd1322-256x64/u8g2gl/library.json",
        ):
            refs[rel] = self._json_u8g2gl_ref(REPO_ROOT / rel)

        cmake_path = REPO_ROOT / "test/render/CMakeLists.txt"
        cmake_match = self._CMAKE_PIN_RE.search(cmake_path.read_text(encoding="utf-8"))
        assert cmake_match, f"{cmake_path}: U8G2GL_PINNED_SHA not found"
        refs["test/render/CMakeLists.txt"] = cmake_match.group(1)

        assert len(refs) == 7
        unique = set(refs.values())
        assert len(unique) == 1, f"U8G2GL pin mismatch across files: {refs}"

        expected_ref = next(iter(unique))
        main_cpp = (REPO_ROOT / "test/render/main.cpp").read_text(encoding="utf-8")
        comment_match = self._MAIN_CPP_COMMENT_RE.search(main_cpp)
        assert comment_match, "test/render/main.cpp: missing cblabs-org/u8g2gl#<ref> comment"
        assert comment_match.group(1).rstrip(".") == expected_ref, (
            f"test/render/main.cpp comment pin {comment_match.group(1)!r} != {expected_ref!r}"
        )


class TestU8g2glSharedScreenParity:
    """Assert shared XML screens and generated files match root vs sample-app."""

    def test_shared_xml_and_generated_screens_match_byte_for_byte(self):
        root_ui = REPO_ROOT / u8g2gl_generate.UI_PROJECT
        sample_ui = REPO_ROOT / u8g2gl_generate.SAMPLE_APP_UI_PROJECT

        root_screens = {p.name for p in (root_ui / "screens").glob("screen_*.xml")}
        sample_screens = {p.name for p in (sample_ui / "screens").glob("screen_*.xml")}
        shared = sorted(root_screens & sample_screens)
        assert len(shared) >= 7, f"Expected shared system screens, found: {shared}"

        for xml_name in shared:
            assert (root_ui / "screens" / xml_name).read_bytes() == (
                sample_ui / "screens" / xml_name
            ).read_bytes(), f"Shared screen XML diverged: {xml_name}"

            stem = xml_name[:-4]  # strip .xml
            gen_cpp = f"ui_{stem}.cpp"
            assert (root_ui / "generated" / gen_cpp).read_bytes() == (
                sample_ui / "generated" / gen_cpp
            ).read_bytes(), f"Shared generated C++ diverged: {gen_cpp}"

            for hdr_ext in (".h", ".hpp"):
                gen_hdr = f"ui_{stem}{hdr_ext}"
                root_hdr = root_ui / "generated" / gen_hdr
                sample_hdr = sample_ui / "generated" / gen_hdr
                if root_hdr.exists() or sample_hdr.exists():
                    assert root_hdr.read_bytes() == sample_hdr.read_bytes(), (
                        f"Shared generated header diverged: {gen_hdr}"
                    )
