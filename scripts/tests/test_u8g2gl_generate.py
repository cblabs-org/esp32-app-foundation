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

import os
import pathlib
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
