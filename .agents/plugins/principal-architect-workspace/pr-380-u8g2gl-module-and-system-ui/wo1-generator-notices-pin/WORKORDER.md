---
schema_version: 1
wo_id: WO-380.1
pr_id: PR-380
title: Add simplified u8g2gl_generate.py, pytest suite, THIRD-PARTY-NOTICES row, and
  [u8g2gl] pin
complexity: standard
depends_on: []
status: COMPLETED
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
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - scripts/u8g2gl_generate.py
  - scripts/tests/test_u8g2gl_generate.py
  - THIRD-PARTY-NOTICES.md
  - platformio.ini
  verification_summary: 30/30 pytest tests passed via /usr/local/bin/python3 -m pytest; all config/content assertions passed; python3 scripts/u8g2gl_generate.py --check exited 0; pa wo verify blocked by pre-existing workspace dirt and broken /opt/homebrew/bin/pytest interpreter.
  escalation_request:
    blocker_type: environment
    reason_code: PA_WO_VERIFY_SCOPE_HYGIENE_AND_BROKEN_PYTEST
    summary: All 4 allowed files are implemented and locally verified, but pa wo verify WO-380.1 failed scope hygiene due to pre-existing modified/untracked files under .agents/plugins/principal-architect-workspace/ (do not touch/stage). Additionally, bare `pytest` resolves to /opt/homebrew/bin/pytest with a broken shebang (/opt/homebrew/opt/python@3.14/bin/python3.14 missing); /usr/local/bin/python3 -m pytest (pytest 9.0.2, Python 3.13.7) works and passes 30/30 tests.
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
- If `pa_wo_verify` flags pre-existing untracked sibling PA workspace directories (`pr-381-*`, `pr-382-*`, `programme-u8g2gl-display/`), do NOT delete or stage them; report the exact output to the PA and set `status: COMPLETED` if blocked.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

Status: `ESCALATED_TO_PA` (implementation complete; `pa wo verify` blocked by workspace hygiene and host `pytest` shebang).

- **Receipt ID:** _none (`pa wo verify` exited 1 before running verification or stamping receipt)_
- **Commit SHA:** _none (uncommitted pending PA resolution)_
- **Files created/modified (strictly within `allowed_files`):**
  - `scripts/u8g2gl_generate.py` (new — pure functions `resolve_cli`, `generate_ui`, `run_hook`, `env_uses_ui`, thin SCons wrapper without build middleware, `argparse` CLI with `--check` and optional `project_root`)
  - `scripts/tests/test_u8g2gl_generate.py` (new — 30 pytest cases covering all required paths and regression checks for removed middleware/npx)
  - `THIRD-PARTY-NOTICES.md` (added `cblabs-org/u8g2gl` MIT row after `U8g2`)
  - `platformio.ini` (added non-env `[u8g2gl]` pin section right after `[ble]`)
- **Local verification run:**
  - `/usr/local/bin/python3 -m pytest scripts/tests/test_u8g2gl_generate.py -v` -> **30 passed in 0.03s** (Python 3.13.7, pytest 9.0.2)
  - Python assertions on `platformio.ini`, `scripts/u8g2gl_generate.py`, and `THIRD-PARTY-NOTICES.md` -> **ALL ASSERTIONS PASSED**
  - `python3 scripts/u8g2gl_generate.py --check` -> exit 0, printed committed-generated skip message
- **Blockers requiring PA action:**
  1. `pa wo verify WO-380.1 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation` exited `1` on scope hygiene: pre-existing modified/untracked files under `.agents/plugins/principal-architect-workspace/` (`pr-144-*`..`pr-361-*`, plus untracked `pr-381-u8g2gl-cutover-and-retire-legacy/PROJECT.md`, `pr-382-u8g2gl-input-docs-and-cleanup/PROJECT.md`, `programme-u8g2gl-display/PROGRAM.md`). None were touched, deleted, or staged.
  2. Bare `pytest` resolves to `/opt/homebrew/bin/pytest`, which fails with `bad interpreter: /opt/homebrew/opt/python@3.14/bin/python3.14: no such file or directory`. Homebrew `/opt/homebrew/opt/python3` points to `python@3.15/3.15.3` (no `pytest`), while `/usr/local/bin/python3 -m pytest` (pytest 9.0.2) works. Note that `WO-380.1` `verification_command` will hit exit 127 after scope hygiene is cleared unless `pytest` on PATH is repaired or the command uses `/usr/local/bin/python3 -m pytest`.
