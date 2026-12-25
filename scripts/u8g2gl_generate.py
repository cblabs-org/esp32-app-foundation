"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

PlatformIO pre-build script: scripts/u8g2gl_generate.py
Description: Regenerates or checks the committed U8G2GL UI for the 256x64
             SSD1322 boards when a U8G2GL CLI checkout is configured, and
             otherwise leaves the committed generated/ directory as it is.

    The project is uidesign/ssd1322-256x64/u8g2gl; its generated/ output is
    committed and owns ui_binding_pool via u8g2gl_set_binding_pool() (runtime
    0.29.8+), so no build middleware or forced header injection is required.

    Configured:     the CLI path is the environment variable U8G2GL_CLI (a path
                    to cli.js), or else the env option custom_u8g2gl_cli in
                    platformio.ini. The environment variable wins, so a
                    developer can override a project setting without editing it.
                    Then:
                        node <cli> generate [--check] uidesign/ssd1322-256x64/u8g2gl --target ssd1322
                    runs from the project root. A non-zero exit fails the build,
                    and the CLI's output is printed.
    Not configured: one line is printed saying the committed generated/ is used,
                    and the build continues.

    A configured path that does not exist is an error, not a silent skip:
    whoever set it expects regeneration, and building from a stale generated/
    would hide that it did not happen.

    Manual run:
        U8G2GL_CLI=/path/to/cli.js python3 scripts/u8g2gl_generate.py [--check] [project_root]
"""

import argparse
import os
import posixpath
import re
import subprocess
import sys

# SCons injects Import() into the script's globals; plain python3 does not.
try:
    Import("env")  # noqa: F821
except NameError:
    env = None

UI_PROJECT = "uidesign/ssd1322-256x64/u8g2gl"
UI_TARGET = "ssd1322"
CLI_ENV_VAR = "U8G2GL_CLI"
CLI_OPTION = "custom_u8g2gl_cli"
UI_LIB_DIR = "uidesign/ssd1322-256x64"
PREFIX = "[u8g2gl_generate]"


def resolve_cli(environ, option_value):
    """Return the configured path to cli.js, or None when nothing is configured.

    The environment variable takes precedence over the option. Leading and
    trailing whitespace is stripped and a leading ~ is expanded.

    Args:
        environ: Mapping of environment variables (e.g. os.environ).
        option_value: The env's custom_u8g2gl_cli option, or None/"" if unset.

    Returns:
        The expanded path to cli.js, or None when neither source names one.
    """
    chosen = (environ.get(CLI_ENV_VAR) or "").strip() or (option_value or "").strip()
    if not chosen:
        return None
    return os.path.expanduser(chosen)


def generate_ui(
    project_root,
    cli,
    ui_project=UI_PROJECT,
    target=UI_TARGET,
    check=False,
    runner=subprocess.run,
):
    """Run the U8G2GL CLI's generate command for the UI project.

    Args:
        project_root: Directory the command runs from and ui_project is relative to.
        cli: Path to the CLI's cli.js.
        ui_project: Project directory, relative to project_root.
        target: The <target name> to generate for.
        check: When True, pass --check to verify committed generated/ output.
        runner: subprocess.run, replaceable in tests.

    Returns:
        (exit_code, output): the CLI's exit code and its combined stdout/stderr.
        A missing cli.js or a missing node executable returns exit code 127
        with an explanation, without running the CLI.
    """
    if not os.path.isfile(cli):
        return 127, f"{PREFIX} configured CLI not found: {cli}\n"

    command = ["node", cli, "generate"]
    if check:
        command.append("--check")
    command.extend([ui_project, "--target", target])

    try:
        result = runner(
            command,
            cwd=project_root,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            universal_newlines=True,
        )
    except FileNotFoundError:
        return 127, f"{PREFIX} node is not on PATH; it is needed to run {cli}\n"
    return result.returncode, result.stdout


def run_hook(
    project_root,
    environ,
    option_value,
    check=False,
    out=print,
    runner=subprocess.run,
):
    """Execute the generator decision: skip when unconfigured, else run CLI.

    Args:
        project_root: The PlatformIO project directory.
        environ: Mapping of environment variables (e.g. os.environ).
        option_value: The env's custom_u8g2gl_cli option, or None.
        check: When True, pass --check to generate_ui().
        out: Output callable (defaults to print).
        runner: subprocess.run, replaceable in tests.

    Returns:
        0 to continue the build, or the non-zero exit code to fail it.
    """
    cli = resolve_cli(environ, option_value)
    if cli is None:
        out(
            f"{PREFIX} {CLI_ENV_VAR} is not set and {CLI_OPTION} is empty: "
            f"using the committed {UI_PROJECT}/generated"
        )
        return 0

    action = "checking" if check else "regenerating"
    out(f"{PREFIX} {action} {UI_PROJECT} with {cli}")
    code, output = generate_ui(project_root, cli, check=check, runner=runner)
    if output:
        out(output.rstrip("\n"))
    if code != 0:
        out(
            f"{PREFIX} FAILED (exit {code}): "
            "the build stops rather than use a stale generated/"
        )
    return code


def env_uses_ui(lib_extra_dirs):
    """Return True if an env's lib_extra_dirs contains the exact UI directory."""
    if not lib_extra_dirs:
        return False
    if isinstance(lib_extra_dirs, (list, tuple)):
        raw_entries = lib_extra_dirs
    else:
        raw_entries = [lib_extra_dirs]

    expected = posixpath.normpath(UI_LIB_DIR.replace("\\", "/"))
    for raw in raw_entries:
        if not raw:
            continue
        for token in re.split(r"[,\s]+", str(raw)):
            if not token:
                continue
            normalized = posixpath.normpath(token.replace("\\", "/"))
            if normalized == expected:
                return True
    return False


# =============================================================================
# SCons wrapper (thin) and manual entry point
# =============================================================================

if env is not None:
    _libs = env.GetProjectOption("lib_extra_dirs", "")
    if env_uses_ui(_libs):
        _root = env.subst("$PROJECT_DIR")
        _code = run_hook(_root, os.environ, env.GetProjectOption(CLI_OPTION, None))
        if _code != 0:
            env.Exit(1)
    else:
        print(f"{PREFIX} {env.get('PIOENV')} does not use {UI_LIB_DIR}: nothing to do")
elif __name__ == "__main__":
    _parser = argparse.ArgumentParser(
        description="Regenerate or check the U8G2GL SSD1322 UI sources."
    )
    _parser.add_argument(
        "project_root",
        nargs="?",
        default=os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."),
        help="Project root directory (defaults to this repository).",
    )
    _parser.add_argument(
        "--check",
        action="store_true",
        help="Pass --check to verify committed generated/ output matches XML.",
    )
    _args = _parser.parse_args()
    sys.exit(
        run_hook(
            os.path.abspath(_args.project_root),
            os.environ,
            None,
            check=_args.check,
        )
    )
