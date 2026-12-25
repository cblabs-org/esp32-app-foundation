---
schema_version: 1
wo_id: WO-380.1
pr_id: PR-380
title: Add simplified u8g2gl_generate.py, pytest suite, THIRD-PARTY-NOTICES row, and
  [u8g2gl] pin
complexity: standard
depends_on: []
status: PENDING
allowed_files:
- scripts/u8g2gl_generate.py
- scripts/tests/test_u8g2gl_generate.py
- THIRD-PARTY-NOTICES.md
- platformio.ini
forbidden_files:
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- hardware/
- src/
- sample-app/
- template-app/
- uidesign/
required_skills:
- framework-expert
verification_command: pytest scripts/tests/test_u8g2gl_generate.py && python3 -c "import
  configparser, pathlib; p = configparser.ConfigParser(); p.read('platformio.ini');
  assert 'u8g2gl' in p.sections() and 'f1882b87' in p['u8g2gl']['lib_deps']; assert
  not any('u8g2gl' in s for s in p.sections() if s.startswith('env:')); txt = pathlib.Path('scripts/u8g2gl_generate.py').read_text();
  assert 'AddBuildMiddleware' not in txt and 'npx' not in txt; assert 'cblabs-org/u8g2gl'
  in pathlib.Path('THIRD-PARTY-NOTICES.md').read_text()"
max_attempts: 5
max_structural_failures: 2
spec_hash: d7ad1cded65609607733fe899ba16443e6d0a18a1b880b16385fd954670c1ed5
completion: null
---

# WO-380.1 — Add simplified u8g2gl_generate.py, pytest suite, THIRD-PARTY-NOTICES row, and [u8g2gl] pin

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.1` for `PR-380` (`prog-u8g2gl-display`).
Deliver the thin `scripts/u8g2gl_generate.py` PlatformIO pre-build wrapper (WITHOUT any SCons `AddBuildMiddleware` hack), its pytest test suite, the `cblabs-org/u8g2gl` MIT notice row in `THIRD-PARTY-NOTICES.md`, and the shared non-env `[u8g2gl]` pin section in `platformio.ini`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `scripts/u8g2gl_generate.py`, `scripts/tests/test_u8g2gl_generate.py`, `THIRD-PARTY-NOTICES.md`, `platformio.ini`.
- **Forbidden:** Do NOT touch any `[env:*]` section, `default_envs`, `WITH_DISPLAY_U8G2`, `lib_extra_dirs`, `lib_ignore`, `modules/`, `hardware/`, `src/`, `sample-app/`, `template-app/`, or `uidesign/`.
- **NO `AddBuildMiddleware`:** Upstream `cblabs-org/u8g2gl#f1882b87` (`0.29.8`) owns `ui_binding_pool` inside generated `ui.cpp` via `u8g2gl_set_binding_pool()`. Remove `capacity_header_path`, `capacity_cc_flags`, `CAPACITY_HEADER`, `RUNTIME_SOURCES`, and `env.AddBuildMiddleware` completely.
- **NO `npx` fallback:** Never call `npx` from the build script.
- Read-only reference: `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/scripts/u8g2gl_generate.py` and `scripts/tests/test_portal_builder.py` (for repo pytest conventions).

## 3. Line-Item Instructions

1. **`scripts/u8g2gl_generate.py`:**
   - Apache-2.0 header matching repository style.
   - Constants: `UI_PROJECT = "uidesign/ssd1322-256x64/u8g2gl"`, `UI_TARGET = "ssd1322"`, `CLI_ENV_VAR = "U8G2GL_CLI"`, `CLI_OPTION = "custom_u8g2gl_cli"`, `UI_LIB_DIR = "uidesign/ssd1322-256x64"`, `PREFIX = "[u8g2gl_generate]"`.
   - Implement clean, pure, testable functions:
     - `resolve_cli(environ, option_value)`: `U8G2GL_CLI` env var wins over `custom_u8g2gl_cli`; strips whitespace; expands `~`; returns `None` when neither is configured.
     - `generate_ui(project_root, cli, ui_project=UI_PROJECT, target=UI_TARGET, check=False, runner=subprocess.run)`: if `not os.path.isfile(cli)` return `(127, f"{PREFIX} configured CLI not found: {cli}\n")` without invoking `runner`; run `["node", cli, "generate"] + (["--check"] if check else []) + [ui_project, "--target", target]` with `cwd=project_root`, `stdout=subprocess.PIPE`, `stderr=subprocess.STDOUT`, `universal_newlines=True`; catch `FileNotFoundError` returning `(127, ...)`; return `(result.returncode, result.stdout)`.
     - `run_hook(project_root, environ, option_value, check=False, out=print, runner=subprocess.run)`: when `cli is None`, print one line saying committed `uidesign/ssd1322-256x64/u8g2gl/generated` is used and return `0`; otherwise invoke `generate_ui`, print output, print FAILED banner on non-zero exit, and return exit code.
     - `env_uses_ui(lib_extra_dirs)`: handles `list`, `tuple`, `str`, `None`; checks exact path segment match against `UI_LIB_DIR` (Wait: splitting on comma/newline/whitespace and normalizing slashes cleanly so partial prefix matches don't false-positive).
   - Thin SCons wrapper (`try: Import("env") ... except NameError: env = None`): if `env is not None`, check `env_uses_ui(env.GetProjectOption("lib_extra_dirs", ""))`; if true, call `run_hook` and `env.Exit(1)` on non-zero. Do NOT register any build middleware.
   - `elif __name__ == "__main__":` CLI entry point supporting optional `project_root` argument and optional `--check` flag.
2. **`scripts/tests/test_u8g2gl_generate.py`:**
   - pytest unit tests covering:
     - `resolve_cli`: unset, empty/whitespace, option only, env overrides option, `~` expansion.
     - `generate_ui`: missing CLI file (`127`, runner not called), missing `node` (`FileNotFoundError` -> `127`), success command shape (normal and `--check`), non-zero exit code propagation.
     - `run_hook`: unset skips subprocess and returns `0`; success returns `0`; failure prints error and returns exit code.
     - `env_uses_ui`: string, comma-separated string, multiline string, list, tuple, empty, `None`, unrelated `uidesign/crowpanel-128-rotary`, non-matching prefix.
     - SCons-free import + regression check asserting `"AddBuildMiddleware"` and `"npx"` are absent from `scripts/u8g2gl_generate.py`.
3. **`THIRD-PARTY-NOTICES.md`:**
   - Add row to the `## External Dependencies` table:
     `| **u8g2gl** | [github.com/cblabs-org/u8g2gl](https://github.com/cblabs-org/u8g2gl) | MIT | Declarative XML-to-C++ widget runtime for U8g2 monochrome displays (pinned at #f1882b87, runtime 0.29.8) |`
   - Keep all existing rows and prose untouched.
4. **`platformio.ini`:**
   - Add ONLY a shared non-env `[u8g2gl]` section right after `[ble]`:
     ```ini
     ; ---------------------------------------------------------------------------
     ; U8G2GL mix-in — pinned declarative U8g2 UI runtime (PR-380; wired in PR-381)
     ; ---------------------------------------------------------------------------
     [u8g2gl]
     lib_deps              =
         https://github.com/cblabs-org/u8g2gl.git#f1882b87
     ```
   - Verify with `git diff platformio.ini` that NO other section or line changed.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `pa_wo_verify(wo_id="WO-380.1", path="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` after completing edits.
- Record the receipt ID, commit SHA, modified files, and test output in `## Completion Report`.
- If `pa_wo_verify` flags pre-existing untracked sibling PA workspace directories (`pr-381-*`, `pr-382-*`, `programme-u8g2gl-display/`), do NOT delete or stage them; report the exact output to the PA and set `status: ESCALATED_TO_PA` if blocked.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

_Pending execution._
