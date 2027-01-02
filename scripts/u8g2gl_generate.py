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
                    to an executable u8g2gl binary or a cli.js script), or else
                    the env option custom_u8g2gl_cli in platformio.ini. The
                    environment variable wins, so a developer can override a
                    project setting without editing it.
                    Then:
                        <cli> generate [--check] <ui_project> --target ssd1322
                    (or `node <cli> generate ...` when <cli> ends in .js/.mjs/.cjs)
                    runs from the project root. A non-zero exit fails the build,
                    and the CLI's output is printed.
    Not configured: one line is printed saying the committed generated/ is used,
                    and the build continues.

    A configured path that does not exist is an error, not a silent skip:
    whoever set it expects regeneration, and building from a stale generated/
    would hide that it did not happen.

    Manual run (falls back to `u8g2gl` on PATH if U8G2GL_CLI is unset):
        python3 scripts/u8g2gl_generate.py [--all] [--check] [project_root]
        U8G2GL_CLI=/path/to/u8g2gl python3 scripts/u8g2gl_generate.py [--all] [--check] [project_root]
"""

import argparse
import os
import posixpath
import re
import shutil
import subprocess
import sys

# SCons injects Import() into the script's globals; plain python3 does not.
try:
    Import("env")  # noqa: F821
except NameError:
    env = None

UI_PROJECT = "uidesign/ssd1322-256x64/u8g2gl"
SAMPLE_APP_UI_PROJECT = "sample-app/uidesign/ssd1322-256x64/u8g2gl"
UI_PROJECTS = (UI_PROJECT, SAMPLE_APP_UI_PROJECT)
UI_TARGET = "ssd1322"
CLI_ENV_VAR = "U8G2GL_CLI"
CLI_OPTION = "custom_u8g2gl_cli"
CLI_BINARY_NAME = "u8g2gl"
UI_LIB_DIR = "uidesign/ssd1322-256x64"
PREFIX = "[u8g2gl_generate]"
_JS_EXTENSIONS = (".js", ".mjs", ".cjs")


def is_js_cli(cli):
    """Return True when cli points to a JavaScript entrypoint run via node."""
    return cli.lower().endswith(_JS_EXTENSIONS)


def resolve_cli(environ, option_value, allow_path_fallback=False, which=shutil.which):
    """Return the configured path to the U8G2GL CLI, or None when unset.

    The environment variable takes precedence over the option. Leading and
    trailing whitespace is stripped and a leading ~ is expanded. When
    allow_path_fallback is True (used by the manual CLI entrypoint only, never
    by the opt-in SCons hook), falls back to looking up `u8g2gl` on PATH.

    Args:
        environ: Mapping of environment variables (e.g. os.environ).
        option_value: The env's custom_u8g2gl_cli option, or None/"" if unset.
        allow_path_fallback: When True, fall back to shutil.which("u8g2gl").
        which: shutil.which, replaceable in tests.

    Returns:
        The expanded path to the CLI binary or script, or None when unconfigured.
    """
    chosen = (environ.get(CLI_ENV_VAR) or "").strip() or (option_value or "").strip()
    if chosen:
        return os.path.expanduser(chosen)
    if allow_path_fallback:
        found = which(CLI_BINARY_NAME)
        if found:
            return found
    return None


def generate_ui(
    project_root,
    cli,
    ui_project=UI_PROJECT,
    target=UI_TARGET,
    check=False,
    runner=subprocess.run,
):
    """Run the U8G2GL CLI's generate command for the UI project.

    Supports both JavaScript CLI entrypoints (.js/.mjs/.cjs, invoked via node)
    and native executable binaries (invoked directly).

    Args:
        project_root: Directory the command runs from and ui_project is relative to.
        cli: Path to the CLI binary or cli.js script.
        ui_project: Project directory, relative to project_root.
        target: The <target name> to generate for.
        check: When True, pass --check to verify committed generated/ output.
        runner: subprocess.run, replaceable in tests.

    Returns:
        (exit_code, output): the CLI's exit code and its combined stdout/stderr.
        A missing CLI, missing node executable, or non-executable binary returns
        exit code 127 with an explanation, without failing unexpectedly.
    """
    if not os.path.isfile(cli):
        return 127, f"{PREFIX} configured CLI not found: {cli}\n"

    use_node = is_js_cli(cli)
    command = ["node", cli, "generate"] if use_node else [cli, "generate"]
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
        if use_node:
            return 127, f"{PREFIX} node is not on PATH; it is needed to run {cli}\n"
        return 127, f"{PREFIX} configured CLI not executable or not found: {cli}\n"
    except PermissionError:
        return 127, f"{PREFIX} configured CLI is not executable: {cli}\n"
    return result.returncode, result.stdout


def run_hook(
    project_root,
    environ,
    option_value,
    check=False,
    ui_projects=None,
    allow_path_fallback=False,
    which=shutil.which,
    out=print,
    runner=subprocess.run,
):
    """Execute the generator decision: skip when unconfigured, else run CLI.

    Args:
        project_root: The PlatformIO project directory.
        environ: Mapping of environment variables (e.g. os.environ).
        option_value: The env's custom_u8g2gl_cli option, or None.
        check: When True, pass --check to generate_ui().
        ui_projects: Iterable of UI project paths relative to project_root.
            Defaults to (UI_PROJECT,).
        allow_path_fallback: When True, fall back to `u8g2gl` on PATH.
        which: shutil.which, replaceable in tests.
        out: Output callable (defaults to print).
        runner: subprocess.run, replaceable in tests.

    Returns:
        0 to continue the build, or the first non-zero exit code to fail it.
    """
    projects = tuple(ui_projects) if ui_projects is not None else (UI_PROJECT,)
    cli = resolve_cli(
        environ,
        option_value,
        allow_path_fallback=allow_path_fallback,
        which=which,
    )
    if cli is None:
        hint = ", ".join(f"{p}/generated" for p in projects)
        out(
            f"{PREFIX} {CLI_ENV_VAR} is not set and {CLI_OPTION} is empty: "
            f"using the committed {hint}"
        )
        return 0

    action = "checking" if check else "regenerating"
    first_error = 0
    for ui_project in projects:
        out(f"{PREFIX} {action} {ui_project} with {cli}")
        code, output = generate_ui(
            project_root, cli, ui_project=ui_project, check=check, runner=runner
        )
        if output:
            out(output.rstrip("\n"))
        if code != 0:
            out(
                f"{PREFIX} FAILED (exit {code}) for {ui_project}: "
                "the build stops rather than use a stale generated/"
            )
            if first_error == 0:
                first_error = code
    return first_error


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

def main(argv=None, environ=None, out=print, runner=subprocess.run, which=shutil.which):
    """Manual CLI entrypoint (falls back to `u8g2gl` on PATH if unconfigured)."""
    parser = argparse.ArgumentParser(
        description="Regenerate or check the U8G2GL SSD1322 UI sources."
    )
    parser.add_argument(
        "project_root",
        nargs="?",
        default=os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."),
        help="Project root directory (defaults to this repository).",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Pass --check to verify committed generated/ output matches XML.",
    )
    parser.add_argument(
        "--all",
        action="store_true",
        help="Process both root and sample-app SSD1322 UI projects.",
    )
    args = parser.parse_args(argv)
    projects = UI_PROJECTS if args.all else (UI_PROJECT,)
    return run_hook(
        os.path.abspath(args.project_root),
        os.environ if environ is None else environ,
        None,
        check=args.check,
        ui_projects=projects,
        allow_path_fallback=True,
        which=which,
        out=out,
        runner=runner,
    )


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
    sys.exit(main())
