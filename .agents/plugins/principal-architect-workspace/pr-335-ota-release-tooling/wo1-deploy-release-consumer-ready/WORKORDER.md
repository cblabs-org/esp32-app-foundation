---
schema_version: 1
wo_id: WO-335.1
pr_id: PR-335
title: Consumer-ready deploy_release.py, generate_manifest.py, and hermetic pytest
  suite
complexity: architect
status: COMPLETED
allowed_files:
- scripts/deploy_release.py
- scripts/generate_manifest.py
- scripts/tests/test_deploy_release.py
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- modules/BLEManager/README.md
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3
  scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: a15059df434036e059fad5e3aaaf2cb593610a9717e9a3cab0f093110381bbcd
completion:
  status: COMPLETED
  attempt_num: 3
  receipt_id: rcpt_9f574185eabd
  commit_sha: 8aca45c835feed74fe3889e9e76812b8a7cb804f
  files_modified:
  - scripts/deploy_release.py
  - scripts/generate_manifest.py
  - scripts/tests/test_deploy_release.py
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py: [web-tests] All web tests passed (103 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-335.1 — Consumer-ready deploy_release.py, generate_manifest.py, and hermetic pytest suite

## 1. Role & Objective

You are executing `WO-335.1` on branch `feat/pr-335-ota-release-tooling` for `PR-335` (`prog-ota-stabilisation`). Your objective is to make `scripts/deploy_release.py` and `scripts/generate_manifest.py` consumer-ready (`--boards` with `platformio.ini` `default_envs` auto-detection, `--security-version` with `-DSECURITY_VERSION=N` auto-extraction, Python `hashlib.sha256` instead of external `sha256sum`, asset `size` + `sha256` fields in manifest, fixed `preflight_gates()` / `ensure_tag_on_head()` ordering, and deterministic multi-tag HEAD resolution) and expand `scripts/tests/test_deploy_release.py` with hermetic pytest tests.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `scripts/deploy_release.py`, `scripts/generate_manifest.py`, and `scripts/tests/test_deploy_release.py`, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch any files outside `allowed_files` (never modify `README.md`, `docs/design_specification.md`, `platformio.ini`, or PR `#292` files).
- **CRITICAL SAFETY (`03-versioning.md`):** NEVER run `scripts/deploy_release.py` live against any releases repo, NEVER push tags or run `gh release`, and NEVER prompt for passphrases! All tests in `scripts/tests/test_deploy_release.py` MUST be 100% hermetic using `tmp_path`, temporary RSA keys (or mocked subprocesses), and mocks.
- **Cross-platform Python:** Zero GNU-only external binaries (`sha256sum` MUST be completely removed). Preserve all fail-closed signature/tag/floor validation and existing exported symbol compatibility (`BOARDS`, `parse_github_slug`, `get_repo_slug`, `apply_risk_floor`, `update_manifest`, `resolve_tag`, `preflight_gates`, etc.).

## 3. Technical Specification & Checklist

### 3.1 `scripts/generate_manifest.py`
1. Ensure `sha256_file(path: str) -> str` and `build_channel_entry(...)` remain cleanly importable by `scripts/deploy_release.py` (when imported from `scripts/` or via `sys.path`).
2. Add clean helpers (usable by both `generate_manifest.py` and `deploy_release.py` or imported cleanly):
   - `parse_boards_csv(value: str) -> list[str]` / `detect_boards_from_platformio(platformio_ini_path: str = "platformio.ini") -> list[str]` reading `[platformio] default_envs` (handling `,` and newline delimiters plus `;` / `#` inline comments via `configparser.ConfigParser(inline_comment_prefixes=(";", "#"))`) and falling back to `["esp32dev", "esp32s3nano"]` if the file/key is missing or empty.
   - `detect_security_version_from_platformio(platformio_ini_path: str = "platformio.ini") -> int` extracting `-DSECURITY_VERSION=N` (or `-D SECURITY_VERSION=N`, ignoring commented lines/inline `;` `#` comments; if multiple exist, taking the integer max or board-relevant value) and falling back to `0` if absent or unreadable.
3. In `generate_manifest.py` CLI `main()`:
   - In single-channel mode (`--channel`), if `--boards` is omitted, auto-detect via `detect_boards_from_platformio()` (if explicitly passed as `--boards ""`, still fail with error); if `--security-version` is omitted, auto-detect via `detect_security_version_from_platformio()`.
   - In multi-channel mode (`--channels`), if `--boards` is omitted, auto-detect via `detect_boards_from_platformio()` (while still rejecting `--boards ""`).
   - Preserve `"manifestVersion": 1` and existing behavior when all flags are explicitly passed.

### 3.2 `scripts/deploy_release.py`
1. **Board selection (`--boards`) & `platformio.ini` auto-detection:**
   - Keep `DEFAULT_BOARDS = ["esp32dev", "esp32s3nano"]` and `BOARDS = list(DEFAULT_BOARDS)` for backwards compatibility with existing callers/tests.
   - Add `resolve_boards(explicit_boards: str | None = None, platformio_ini_path: str = "platformio.ini") -> list[str]`:
     - If `explicit_boards is not None`: split on `,`, strip whitespace; if empty list, print clear `ERROR:` to `stderr` and `sys.exit(1)`.
     - Otherwise auto-detect `[platformio] default_envs` from `platformio_ini_path`, falling back to `DEFAULT_BOARDS`.
   - Add `--boards` CLI argument (`help="Comma-separated board environments (default: auto-detected from platformio.ini [platformio] default_envs, fallback esp32dev,esp32s3nano)"`).
   - Thread optional `boards: list[str] | None = None` (defaulting to `BOARDS`) through `build_firmware`, `collect_local_binaries`, `sign_firmware`, `generate_hashes`, and `update_manifest` (so existing unit tests calling those functions without `boards` continue to work seamlessly).
2. **Security version (`--security-version`) & `platformio.ini` auto-extraction:**
   - Add `--security-version` CLI argument (`type=int`, `default=None`, `help="Anti-rollback securityVersion counter for manifest channels (default: auto-extracted from -DSECURITY_VERSION=N in platformio.ini, fallback 0)"`).
   - Add `resolve_security_version(explicit_version: int | None = None, platformio_ini_path: str = "platformio.ini") -> int`:
     - If `explicit_version is not None`: validate `explicit_version >= 0` (exit 1 if `< 0`), return `explicit_version`.
     - Otherwise extract `-DSECURITY_VERSION=N` from `platformio.ini`, falling back to `0`.
   - Thread optional `security_version: int | None = None` into `update_manifest(...)` (resolving via `resolve_security_version()` when `None`) and emit `"securityVersion": security_version` in the new channel entry instead of hardcoded `1`.
3. **Replace `sha256sum` with Python `hashlib.sha256` + emit asset `size` and `sha256`:**
   - Import `generate_manifest` cleanly (`_SCRIPTS_DIR = os.path.dirname(os.path.abspath(__file__))` ensured on `sys.path` if needed).
   - Rewrite `generate_hashes(dry_run: bool, boards: list[str] | None = None, artifacts_dir: str | None = None)`:
     - NEVER invoke `sha256sum`.
     - In live mode (`not dry_run`), verify `bin_file` exists (fail-closed `sys.exit(1)` if missing), compute `digest = gm.sha256_file(bin_file)`, and write `f"{digest}  {os.path.basename(bin_file)}\n"` to `firmware-{board}.bin.sha256`.
   - In `update_manifest(..., boards: list[str] | None = None, security_version: int | None = None, artifacts_dir: str | None = None)`:
     - Check `firmware-{board}.bin` inside `artifacts_dir` (default `ARTIFACTS_DIR`):
       - If `not dry_run`: every board binary MUST exist (pass `firmware_dir=artifacts_dir` to `gm.build_channel_entry(...)`), so every asset in `manifest["channels"][channel]["assets"]` includes `"size"` (int byte count) and `"sha256"` (64-char hex digest).
       - If `dry_run`: if all board binaries exist in `artifacts_dir`, pass `firmware_dir=artifacts_dir` so preview includes `size` and `sha256`; otherwise pass `firmware_dir=None` so dry-run previews without staged binaries still succeed cleanly without breaking existing dry-run tests.
4. **Fix `preflight_gates()` vs `ensure_tag_on_head()` ordering & multi-tag HEAD resolution:**
   - Fix `resolve_tag(explicit_tag: str | None = None)`:
     - Uses `git tag --points-at HEAD`, filters to valid SemVer tags via `FirmwareVersion`, sorts deterministically (`key=lambda x: (x[0], x[1]), reverse=True`), and picks `semver_tags[0][1]`.
   - Fix `preflight_gates(tag: str, dry_run: bool, check_clean: bool = True, check_tag: bool = True)`:
     - Gate 1 (`if check_clean`): check `git status --porcelain` (abort in live mode if dirty; warn in `dry_run`).
     - Gate 2 (`if check_tag`): replace `git describe --tags --exact-match HEAD` with `git tag --points-at HEAD`! Sort returned tags deterministically (`sorted(tags)`). Verify `tag in tags` (if empty or missing, warn in `dry_run` or exit 1 in live mode). This handles multiple tags pointing at `HEAD` without spurious failures.
   - Fix ordering in `main()`:
     1. Run `preflight_gates(args.tag, args.dry_run, check_clean=True, check_tag=False)` (clean working tree check first, before mutating any git tags).
     2. Run `check_prerequisites(args.private_key, need_pio=args.build)`.
     3. Run `ensure_tag_on_head(args.tag, args.dry_run)` (creates/moves/pushes tag on HEAD before tag-gate check and before `build_firmware` so `inject_version.py` bakes in the tag).
     4. Run `preflight_gates(args.tag, args.dry_run, check_clean=False, check_tag=True)` (verify tag is on HEAD).
     5. Run build / collect or download / sign / hash / release / manifest update, passing `boards=boards` and `security_version=security_version`.

### 3.3 `scripts/tests/test_deploy_release.py`
Expand the hermetic pytest suite (NO live deploys, NO real keys, use `tmp_path` + `monkeypatch` + ephemeral test files only) covering:
1. `--boards` CLI override and `platformio.ini` `[platformio] default_envs` auto-detection (including multi-line/comma-separated envs, inline comments, empty `--boards` rejection, and fallback to `esp32dev,esp32s3nano` when missing).
2. `--security-version` CLI override, `-DSECURITY_VERSION=N` auto-extraction from `platformio.ini` (ignoring commented lines), negative `--security-version` rejection, fallback to `0`, and propagation into manifest channel `securityVersion` (plus risk-floor promotion preserving `securityVersion`).
3. `generate_hashes()` using Python `hashlib.sha256` (asserting `subprocess.run` is NOT called for `sha256sum`, verifying `.bin.sha256` file content matches `hashlib.sha256`, and testing missing binary fail-closed behavior).
4. `update_manifest()` (both `dry_run=True` with `.bin` present and `dry_run=False` with mocked git/openssl in `tmp_path`) emitting exact `size` (bytes) and `sha256` (64-char hex) on every board asset, and failing closed in non-dry-run mode if a binary is missing.
5. `resolve_tag()` and `preflight_gates()` multi-tag HEAD handling (`git tag --points-at HEAD` with multiple tags on the same commit, e.g. `v1.0.0-beta.5` + `v1.0.0-rc.1` + `v1.0.0`, verifying deterministic highest-SemVer selection and `preflight_gates()` accepting any tag present on HEAD while rejecting an absent tag).
6. `main()` execution order verifying `check_clean` -> `check_prerequisites` -> `ensure_tag_on_head` -> `check_tag` -> build/collect -> sign -> hash -> release -> manifest, and verifying `--boards` + `--security-version` flow end-to-end in `main()`.
7. `generate_manifest.py` single/multi-channel CLI + auto-detected boards/security-version smoke test.

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` — must exit 0 with all pytest cases passing.
2. Verify zero calls to `sha256sum` remain in `scripts/deploy_release.py`.
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, clean `.memory/` drift if any, and run `pa wo verify WO-335.1`.

---

## Completion Report

### Summary of Changes
Completed consumer-ready release tooling (`scripts/generate_manifest.py`, `scripts/deploy_release.py`) and expanded hermetic test coverage (`scripts/tests/test_deploy_release.py`):

1. **`scripts/generate_manifest.py`:**
   - Added `DEFAULT_BOARDS = ["esp32dev", "esp32s3nano"]`, `parse_boards_csv()`, `_read_platformio_ini()` (using `configparser.ConfigParser(inline_comment_prefixes=(";", "#"), interpolation=None, strict=False)`), `detect_boards_from_platformio()`, and `detect_security_version_from_platformio()`.
   - Updated `main()` so omitted `--boards` (single-channel and multi-channel) auto-detects `[platformio] default_envs` with fallback to `DEFAULT_BOARDS`, omitted `--security-version` (single-channel) auto-extracts `-DSECURITY_VERSION=N` (or `-D SECURITY_VERSION=N`) with fallback to `0`, and explicit empty `--boards ""` or negative `--security-version` fail closed with exit 1.

2. **`scripts/deploy_release.py`:**
   - Kept `DEFAULT_BOARDS` and `BOARDS = list(DEFAULT_BOARDS)` for backwards compatibility; imported `generate_manifest as gm` cleanly via `_SCRIPTS_DIR`.
   - Added `--boards` and `--security-version` CLI arguments plus `resolve_boards()` and `resolve_security_version()`.
   - Threaded optional `boards` and `security_version` through `build_firmware()`, `collect_local_binaries()`, `sign_firmware()`, `generate_hashes()`, `update_manifest()`, and `main()`.
   - Replaced external `sha256sum` invocation in `generate_hashes()` with Python `gm.sha256_file()` (`hashlib.sha256`), failing closed if the binary is missing in live mode and emitting standard `<digest>  <filename>` `.bin.sha256` files.
   - Updated `update_manifest()` to assemble channel entries via `gm.build_channel_entry(..., security_version=resolved_security_version, firmware_dir=...)`, emitting `size` (bytes) and `sha256` (hex) on every board asset in live mode (fail-closed if missing) and in dry-run preview when binaries are staged.
   - Replaced `git describe --tags --exact-match HEAD` in `preflight_gates()` with `git tag --points-at HEAD` (sorted deterministically) plus `check_clean` / `check_tag` flags; updated `resolve_tag()` sort key to `(x[0], x[1])`; reordered `main()` to run `check_clean` -> `check_prerequisites` -> `ensure_tag_on_head` -> `check_tag` -> build/collect -> sign -> hash -> release -> manifest.

3. **`scripts/tests/test_deploy_release.py`:**
   - Isolated `dr.ARTIFACTS_DIR` in the existing `update_manifest` dry-run test so it does not depend on workspace `./release/` binaries.
   - Added 18 hermetic pytest cases covering `detect_boards_from_platformio`, `resolve_boards`, `detect_security_version_from_platformio`, `resolve_security_version`, `generate_hashes` (`hashlib.sha256` without `subprocess.run`, fail-closed missing binary), `update_manifest` (`dry_run` with staged binaries, live mode with `size`/`sha256`/`securityVersion` + risk-floor promotion, fail-closed missing binary), `resolve_tag` + `preflight_gates` multi-tag HEAD and dirty-tree behavior, `main()` call ordering and flag/auto-detection flow, and `generate_manifest.py` single/multi-channel CLI auto-detection + empty `--boards` rejection.

### Modified Files
- `scripts/generate_manifest.py`
- `scripts/deploy_release.py`
- `scripts/tests/test_deploy_release.py`

### Decisions Made (`decisions_made`)
- Configured `ConfigParser` with `interpolation=None` and `strict=False` in `_read_platformio_ini()` so consumer `platformio.ini` files containing `%` characters (e.g., URL-encoded flags) or duplicate keys never raise interpolation/duplicate errors during board or security-version auto-detection.
- Isolated `dr.ARTIFACTS_DIR` to `tmp_path` in `test_update_manifest_dry_run_prunes_normalizes_and_leaves_disk_untouched` after observing that a pre-existing `./release/` directory in the workspace caused `update_manifest(dry_run=True)` to auto-include `size` and `sha256` in the preview.

### Dead Ends (`dead_ends`)
- Initial `test_update_manifest_dry_run_prunes_normalizes_and_leaves_disk_untouched` run failed because `./release/` happened to contain built `.bin` files on disk; fixed test hermeticity by monkeypatching `dr.ARTIFACTS_DIR` to a non-existent `tmp_path` subdir.

### Verification Results
- `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`: exited 0
  - `check_newlib_printf`: OK (0 violations)
  - `pytest scripts/tests/`: 220 passed in 2.41s (61 tests in `test_deploy_release.py`, all hermetic)
  - `doc_lint.py`: exited 0
  - `check_doc_cpp_samples.py`: 36 files scanned, 51 contracts passed, 42 samples passed, 0 failed
  - `run_web_tests.py`: 103 passed
- `rg -n "sha256sum" scripts/deploy_release.py`: 0 matches
