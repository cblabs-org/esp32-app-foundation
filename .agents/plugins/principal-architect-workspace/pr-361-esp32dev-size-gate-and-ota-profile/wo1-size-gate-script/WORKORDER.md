---
schema_version: 1
wo_id: WO-361.1
pr_id: PR-361
title: Add scripts/check_firmware_size.py app-slot size gate and unit tests
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- scripts/check_firmware_size.py
- scripts/tests/test_check_firmware_size.py
forbidden_files:
- platformio.ini
- .github/workflows/ci.yml
- scripts/deploy_release.py
- hardware/esp32dev/partitions.csv
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3.13 -m pytest scripts/tests/test_check_firmware_size.py
max_attempts: 5
max_structural_failures: 2
spec_hash: f60b82b2cf7efd2d8443905427d302217d2bf1f84b9ba517f13a0e4892480710
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: 2069c1923001fc3da74e92ae0bc66cbd33a2a9c7
  files_modified:
  - scripts/check_firmware_size.py
  - scripts/tests/test_check_firmware_size.py
  verification_summary: 50 passed in 0.07s (python3.13 -m pytest scripts/tests/test_check_firmware_size.py
    -v); python3 scripts/check_firmware_size.py --help exited 0; pa wo verify flagged
    untracked sibling PA files so receipt_id is null.
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-361.1 — Add `scripts/check_firmware_size.py` app-slot size gate and unit tests

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing `WO-361.1` for `PR-361` (Issue `#361`).
Create a lightweight, stdlib-only Python CLI script `scripts/check_firmware_size.py` that computes firmware binary usage against the `ota_0`/`app0` partition slot in a PlatformIO `partitions.csv`, warns above `--warn-pct` (default `85%`), and fails only above `--fail-pct` (default `98%`), together with comprehensive unit tests in `scripts/tests/test_check_firmware_size.py`.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `scripts/check_firmware_size.py`, `scripts/tests/test_check_firmware_size.py`
- **Forbidden files:** `platformio.ini`, `.github/workflows/ci.yml`, `scripts/deploy_release.py`, `hardware/esp32dev/partitions.csv`, and anything outside `allowed_files`.
- **Dependencies:** Python standard library only (`argparse`, `configparser`, `csv`, `os`, `pathlib`, `re`, `sys`, `dataclasses`, etc.). Do not introduce third-party dependencies.
- **No `pio` CLI calls:** Unit tests must run purely with `python3.13 -m pytest` using `tmp_path` fixtures and the repo's real `hardware/esp32dev/partitions.csv`.
- **Follow git rules:** Never run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr *`, or `gh issue *`. Never modify historical PA files or untracked sibling PA directories.
- **Python version note:** Always invoke `python3.13 -m pytest ...` (Homebrew `pytest` has a stale 3.14 shebang).

## 3. Line-Item Instructions

1. Create `scripts/check_firmware_size.py` (with `#!/usr/bin/env python3` and clean module docstring):
   - **`parse_partition_size(raw: str) -> int`**:
     - Strip whitespace and any inline `#` comment; reject empty strings.
     - Support hexadecimal (`0x...` / `0X...`), decimal integers, and Espressif size suffixes `K`/`k` (`* 1024`) and `M`/`m` (`* 1024 * 1024`) applied to either decimal or hex prefixes.
     - Reject zero, negative, or malformed values with `ValueError`.
   - **`find_app_slot(partitions_csv: Path) -> tuple[str, str, int]`** (returns `(name, subtype, size_bytes)`):
     - Parse CSV lines while ignoring blank lines and `#` comment lines (including inline `#` comments if any).
     - Expect at least 5 comma-separated fields: `Name, Type, SubType, Offset, Size[, Flags]`.
     - Strip whitespace around each field.
     - Selection priority:
       1. First row with `type == "app"` and `subtype == "ota_0"`.
       2. Else first row with `name == "app0"` and `type == "app"`.
       3. Else first row with `type == "app"` and `subtype == "factory"`.
     - If no matching app partition is found, raise `ValueError` with a clear message naming the CSV path.
   - **`resolve_env_paths(project_dir: Path, env: str) -> tuple[Path, Path]`**:
     - Read `<project_dir>/platformio.ini` with `configparser.ConfigParser(interpolation=None, strict=False)`.
     - Walk `[env:<env>]` following `extends` inheritance (handling comma/whitespace-separated parents and guarding against cycles) to find `board_build.partitions`.
     - Resolve relative `board_build.partitions` paths relative to `project_dir`.
     - Compute firmware path as `<project_dir>/.pio/build/<env>/firmware.bin`.
     - Raise `ValueError` if `platformio.ini`, section `[env:<env>]`, or `board_build.partitions` is missing.
   - **`evaluate_size(firmware_bytes: int, slot_bytes: int, warn_pct: float = 85.0, fail_pct: float = 98.0) -> dict`** (or `@dataclass SizeReport`):
     - Compute `pct_used = (firmware_bytes / slot_bytes) * 100.0`.
     - Compute `free_bytes = slot_bytes - firmware_bytes` and `free_kb = free_bytes / 1024.0`.
     - Status rules:
       - `pct_used > fail_pct` → `"FAIL"` (exit code `1`)
       - `pct_used > warn_pct` → `"WARNING"` (exit code `0`)
       - else (`pct_used <= warn_pct`) → `"OK"` (exit code `0`)
   - **CLI (`main(argv: list[str] | None = None) -> int`)**:
     - Arguments:
       - `--firmware <path>`: Path to `firmware.bin` (required unless `--project-dir` and `--env` are provided).
       - `--partitions <path>`: Path to `partitions.csv` (required unless `--project-dir` and `--env` are provided).
       - `--project-dir <dir>`: PlatformIO project directory (used with `--env` to auto-resolve firmware and partitions paths).
       - `--env <name>`: PlatformIO environment name (optional label in explicit mode; required with `--project-dir`).
       - `--warn-pct <float>`: Warning threshold percentage (default `85.0`).
       - `--fail-pct <float>`: Failure threshold percentage (default `98.0`).
       - `--github-annotations`: When set, emit `::warning::...` for `WARNING` or `::error::...` for `FAIL` (in addition to the human-readable summary line).
     - Argument validation (return exit code `2` with clear message to `stderr` on error):
       - Reject mixing invalid partial combinations (e.g., `--firmware` without `--partitions` unless `--project-dir`+`--env` fills it, or `--project-dir` without `--env`, or neither mode provided).
       - Reject non-finite (`NaN`/`inf`), negative thresholds, `warn_pct > fail_pct`, or `fail_pct > 100.0`.
       - Reject missing firmware or partitions files or unparseable partition table with exit code `2`.
     - Output format (exact bytes, `% used` to 1 decimal place, free KB to 1 decimal place):
       - Example: `[OK] esp32dev_ota: 1200000 / 1572864 bytes (76.3% used, 364.1 KB free) [slot app0/ota_0]`
       - Example: `[WARNING] esp32dev_ota: 1456128 / 1572864 bytes (92.6% used, 114.0 KB free) [slot app0/ota_0, warn > 85.0%]`
       - Example: `[FAIL] esp32dev_ota: 1560000 / 1572864 bytes (99.2% used, 12.6 KB free) [slot app0/ota_0, fail > 98.0%]`
       - Note: print `OK` / `WARNING` summaries to stdout (and `::warning::` / `::error::` annotation lines to stdout when `--github-annotations` is enabled, as GitHub Actions parses workflow commands from stdout; print `FAIL` summary to stderr).
   - Provide `if __name__ == "__main__": sys.exit(main())`.

2. Create `scripts/tests/test_check_firmware_size.py` covering:
   - `parse_partition_size`: hex (`0x180000`), uppercase hex (`0X10000`), decimal, `K`/`k`, `M`/`m`, invalid/zero/negative errors.
   - `find_app_slot`: `ota_0` preferred over `factory` and `app0`; `app0` fallback when subtype differs; `factory` fallback; comments and blank lines; missing app partition raises `ValueError`.
   - Real repo `hardware/esp32dev/partitions.csv` parses to `("app0", "ota_0", 1572864)` (`0x180000`).
   - Threshold boundary behavior:
     - below `85%` → exit `0`, `[OK]`
     - exactly `85.0%` → exit `0`, `[OK]`
     - `92.6%` (`1456128 / 1572864`) → exit `0`, `[WARNING]`, `114.0 KB free`
     - exactly `98.0%` → exit `0`, `[WARNING]`
     - `99.2%` (`> 98%`) → exit `1`, `[FAIL]`
     - `> 100%` overflow → exit `1`, `[FAIL]`, negative free KB reported
   - `--github-annotations` emits `::warning::` on warning and `::error::` on failure (and nothing on OK).
   - Invalid thresholds (`warn > fail`, negative, `fail > 100`) exit `2`.
   - Missing firmware file, missing partitions file, missing `--env` with `--project-dir`, missing args exit `2`.
   - `resolve_env_paths` / CLI `--project-dir` + `--env` with multi-level `extends` inheritance, relative `../hardware/...` path resolution, cycle safety, and missing `board_build.partitions`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run: `python3.13 -m pytest scripts/tests/test_check_firmware_size.py -v`
2. Ensure all tests pass with zero warnings/errors.
3. Also verify `python3 scripts/check_firmware_size.py --help` exits `0`.
4. Commit only `scripts/check_firmware_size.py` and `scripts/tests/test_check_firmware_size.py` on the current branch with message referencing `(WO-361.1, #361)`.
5. Do **not** touch sibling untracked PA directories or pre-existing `.memory/` files. If `pa wo verify` flags untracked sibling PA files, record `receipt_id: null` honestly and report it in `## Completion Report`.
6. Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion`, and `## Completion Report`) with exact commit SHA and verbatim test output.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Implementation Commit SHA:** `2069c1923001fc3da74e92ae0bc66cbd33a2a9c7`
- **Receipt ID:** `null` (`~/.local/bin/pa wo verify WO-361.1` failed scope hygiene check due to pre-existing untracked sibling PA workspace files; left untouched per instructions)
- **Files Created:**
  - `scripts/check_firmware_size.py`
  - `scripts/tests/test_check_firmware_size.py`

### Verification Output (Verbatim)

Command: `python3.13 -m pytest scripts/tests/test_check_firmware_size.py -v && python3 scripts/check_firmware_size.py --help` (exit `0`):

```text
============================= test session starts ==============================
platform darwin -- Python 3.13.7, pytest-9.0.2, pluggy-1.6.0 -- /usr/local/bin/python3.13
cachedir: .pytest_cache
rootdir: /Users/mcneillm/Documents/Projects/esp32-app-foundation
collecting ... collected 50 items

scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[0x180000-1572864] PASSED [  2%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[0X10000-65536] PASSED [  4%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[1572864-1572864] PASSED [  6%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[4096-4096] PASSED [  8%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[128K-131072] PASSED [ 10%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[128k-131072] PASSED [ 12%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[2M-2097152] PASSED [ 14%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[2m-2097152] PASSED [ 16%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[0x10K-16384] PASSED [ 18%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[0X2m-2097152] PASSED [ 20%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[  0x180000  # 1.5 MiB app slot-1572864] PASSED [ 22%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_valid[512k # comment-524288] PASSED [ 24%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[] PASSED [ 26%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[   ] PASSED [ 28%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[# only a comment] PASSED [ 30%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[0] PASSED [ 32%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[0x0] PASSED [ 34%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[0K] PASSED [ 36%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[0M] PASSED [ 38%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[-1024] PASSED [ 40%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[-0x1000] PASSED [ 42%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[+1024] PASSED [ 44%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[1.5M] PASSED [ 46%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[1024G] PASSED [ 48%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[0x] PASSED [ 50%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[K] PASSED [ 52%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[10 24] PASSED [ 54%]
scripts/tests/test_check_firmware_size.py::test_parse_partition_size_invalid[abc] PASSED [ 56%]
scripts/tests/test_check_firmware_size.py::test_find_app_slot_prefers_ota0_over_factory_and_app0 PASSED [ 58%]
scripts/tests/test_check_firmware_size.py::test_find_app_slot_falls_back_to_app0 PASSED [ 60%]
scripts/tests/test_check_firmware_size.py::test_find_app_slot_falls_back_to_factory PASSED [ 62%]
scripts/tests/test_check_firmware_size.py::test_find_app_slot_raises_when_missing_app_partition PASSED [ 64%]
scripts/tests/test_check_firmware_size.py::test_find_app_slot_real_esp32dev_partitions PASSED [ 66%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[1200000-1572864-OK-0-76.3% used, 364.1 KB free] PASSED [ 68%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[850000-1000000-OK-0-85.0% used, 146.5 KB free] PASSED [ 70%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[1456128-1572864-WARNING-0-92.6% used, 114.0 KB free] PASSED [ 72%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[980000-1000000-WARNING-0-98.0% used, 19.5 KB free] PASSED [ 74%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[1560000-1572864-FAIL-1-99.2% used, 12.6 KB free] PASSED [ 76%]
scripts/tests/test_check_firmware_size.py::test_threshold_boundaries_cli[1600000-1572864-FAIL-1-101.7% used, -26.5 KB free] PASSED [ 78%]
scripts/tests/test_check_firmware_size.py::test_github_annotations PASSED [ 80%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[90.0-80.0] PASSED [ 82%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[-1.0-98.0] PASSED [ 84%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[85.0--5.0] PASSED [ 86%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[85.0-100.1] PASSED [ 88%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[nan-98.0] PASSED [ 90%]
scripts/tests/test_check_firmware_size.py::test_invalid_thresholds_exit_2[85.0-inf] PASSED [ 92%]
scripts/tests/test_check_firmware_size.py::test_missing_files_and_bad_arg_combinations_exit_2 PASSED [ 94%]
scripts/tests/test_check_firmware_size.py::test_resolve_env_paths_multilevel_extends_and_relative_path PASSED [ 96%]
scripts/tests/test_check_firmware_size.py::test_resolve_env_paths_cycle_safety_and_missing_option PASSED [ 98%]
scripts/tests/test_check_firmware_size.py::test_resolve_env_paths_missing_ini_and_section PASSED [100%]

============================== 50 passed in 0.07s ==============================
```

### `pa wo verify WO-361.1` Output

Command: `~/.local/bin/pa wo verify WO-361.1` (exit `1`):

```text
Error: Scope hygiene check failed for WO-361.1; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/wo2-esp32dev-ota-env-and-ci/WORKORDER.md, .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/wo3-docs-lean-and-ota-channel/WORKORDER.md, .agents/plugins/principal-architect-workspace/pr-362-tickable-names-and-budgets/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md, .agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md
```

No sibling PA files were modified, moved, or deleted.
