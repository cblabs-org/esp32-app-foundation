---
schema_version: 1
wo_id: WO-364.1
pr_id: PR-364
title: Enable CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y via hardware/esp32dev/sdkconfig.defaults
complexity: mechanical
depends_on: []
status: COMPLETED
allowed_files:
- hardware/esp32dev/sdkconfig.defaults
- platformio.ini
forbidden_files:
- sdkconfig.defaults
- hardware/esp32dev/partitions.csv
- hardware/esp32s3nano/sdkconfig.defaults
- hardware/crowpanel-128-rotary/sdkconfig.defaults
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: grep -qx 'CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y' hardware/esp32dev/sdkconfig.defaults
  && grep -q 'hardware/esp32dev/sdkconfig.defaults' platformio.ini && python3 scripts/check_newlib_printf.py
  && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3
  scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 35c4595f94ec1e1915ae9fe22860994de8c4f27c0ac7f3a715ac6789841401a7
completion:
  commit_sha: null
  receipt_id: null
  files_modified:
  - hardware/esp32dev/sdkconfig.defaults
  - platformio.ini
  verification_summary: "All host verification checks passed (exit 0): grep checks OK, check_newlib_printf OK (0 violations), pytest scripts/tests/ 233 passed in 1.88s, doc_lint OK, check_doc_cpp_samples 38 files / 50 contracts / 42 samples passed / 0 failed. pa wo verify failed solely on pre-existing out-of-scope dirty paths (.memory/, untracked PROJECT.md, wo2 WORKORDER.md, PROGRAM.md)."
---

# WO-364.1 — Enable CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y via hardware/esp32dev/sdkconfig.defaults

## 1. Role & Objective

Implement Issue `#367` (Option A — board-scoped `sdkconfig.defaults` layering following `pr-19-sdkconfig-layering`):
- Add `hardware/esp32dev/sdkconfig.defaults` enabling `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` for `esp32dev` clones using Boya 4 MB flash chips.
- Chain `hardware/esp32dev/sdkconfig.defaults` in `[env:esp32dev]` in `platformio.ini` (inherited automatically by `[env:esp32dev_ha]`).
- Keep root `sdkconfig.defaults`, `hardware/esp32dev/partitions.csv`, `hardware/esp32s3nano/sdkconfig.defaults`, and `hardware/crowpanel-128-rotary/sdkconfig.defaults` completely untouched.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `hardware/esp32dev/sdkconfig.defaults` (new), `platformio.ini` (edit `[env:esp32dev]` line 64 only).
- **Forbidden files:** `sdkconfig.defaults`, `hardware/esp32dev/partitions.csv`, `hardware/esp32s3nano/sdkconfig.defaults`, `hardware/crowpanel-128-rotary/sdkconfig.defaults`, any generated `sdkconfig.esp32dev`.
- **Pre-existing dirty tree:** Do NOT modify, stage, commit, stash, or revert `.memory/` files or untracked `programme-esp32dev-hardening/PROGRAM.md`.
- **PlatformIO CLI discipline (`04-mcp-tooling.md`):** Do NOT invoke raw `pio`, `platformio`, or `esptool` commands. The PA will run `pio_build(environment: "esp32dev")` and inspect `sdkconfig.esp32dev` / RAM+Flash deltas after this WO completes.
- **No git branch/remote commands:** Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh`. Commit only your allowed files (plus Part II of this `WORKORDER.md` if instructed by the PA).

## 3. Line-Item Instructions

1. Create `hardware/esp32dev/sdkconfig.defaults` matching the header style of `hardware/esp32s3nano/sdkconfig.defaults`:
   ```ini
   # ESP32 App Foundation — hardware/esp32dev/sdkconfig.defaults
   #
   # Delta configuration for the generic ESP32-WROOM-32 (esp32dev) board.
   # Loaded SECOND on top of sdkconfig.defaults (base). Settings here WIN on conflict.
   # Wired via: board_build.cmake_extra_args in platformio.ini [env:esp32dev].

   # Many esp32dev 4 MB clones ship Boya flash chips; enable the vendor-specific
   # spi_flash driver to eliminate boot warning and support chip-specific features (#367).
   CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y
   ```
2. In `platformio.ini`, update `[env:esp32dev]` `board_build.cmake_extra_args` (currently line 64):
   - From: `board_build.cmake_extra_args = -DSDKCONFIG_DEFAULTS="sdkconfig.defaults"`
   - To:   `board_build.cmake_extra_args = -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;hardware/esp32dev/sdkconfig.defaults"`
3. Confirm `[env:esp32dev_ha]` still uses `extends = env:esp32dev` and does not override `board_build.cmake_extra_args` (so it inherits the layered defaults automatically).
4. Do NOT modify any other line in `platformio.ini`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the verification command:
   ```bash
   python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
   ```
2. Confirm `git diff` only touches `hardware/esp32dev/sdkconfig.defaults` and the single line in `platformio.ini` (plus Part II of this `WORKORDER.md` if updated).
3. Update Part II (`## Completion Report`) with exact verification output and summary. Note honestly that `pio_build(environment: "esp32dev")` and `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` check in generated `sdkconfig.esp32dev` are executed by the PA via `pio-antigravity_pio` MCP (since Workers lack MCP build access).
4. Note: Because pre-existing dirty `.memory/` and untracked `PROGRAM.md` are kept intact, if `~/.local/bin/pa wo verify` fails solely on those out-of-scope dirty paths, report that honestly and leave `receipt_id: null` rather than reverting or committing unrelated files.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (`receipt_id: null`, `commit_sha` reported via handoff message because this file is included in the commit)
- **Files modified:**
  - `hardware/esp32dev/sdkconfig.defaults` (created — `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y`, header style matches `hardware/esp32s3nano/sdkconfig.defaults`)
  - `platformio.ini` (line 64 only — chained `hardware/esp32dev/sdkconfig.defaults` into `[env:esp32dev]` `board_build.cmake_extra_args`)
- **Inheritance check:** Confirmed `[env:esp32dev_ha]` (lines 81–85) uses `extends = env:esp32dev` and does not override `board_build.cmake_extra_args`.
- **Forbidden files:** Untouched (`sdkconfig.defaults`, `hardware/esp32dev/partitions.csv`, `hardware/esp32s3nano/sdkconfig.defaults`, `hardware/crowpanel-128-rotary/sdkconfig.defaults`).
- **Verification output (exit 0):**
  - `grep -qx 'CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y' hardware/esp32dev/sdkconfig.defaults` — pass
  - `grep -q 'hardware/esp32dev/sdkconfig.defaults' platformio.ini` — pass
  - `python3 scripts/check_newlib_printf.py` — `check_newlib_printf: OK (0 violations)`
  - `python3.13 -m pytest scripts/tests/` — `233 passed in 1.88s`
  - `python3 scripts/doc_lint.py` — exit 0 (no errors)
  - `python3 scripts/check_doc_cpp_samples.py` — `Scanned files: 38`, `Total C++ blocks: 224`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 132 SKIPPED`, `Failed blocks: 0 FAILED`, `Elapsed time: 8.85s`
- **`pa wo verify WO-364.1`:** Exited `1` solely on scope hygiene for pre-existing out-of-scope dirty/untracked paths (`.memory/*`, `PROJECT.md`, `wo2-rewrite-test-wifi/WORKORDER.md`, `programme-esp32dev-hardening/PROGRAM.md`). Per instructions, none of those paths were modified, staged, committed, stashed, or reverted, and `receipt_id` is left `null`.
- **Pending PA-executed checks:** `pio_build(environment: "esp32dev")` and verifying `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` in generated `sdkconfig.esp32dev` (plus RAM/Flash delta) are deferred to the PA via `pio-antigravity_pio` MCP (no raw `pio`/`platformio`/`esptool` invoked).
- **Note on `scripts/sync_sdkconfig.py`:** Verified `_get_defaults_files()` splits `board_build.cmake_extra_args` `SDKCONFIG_DEFAULTS` on `;`, so `hardware/esp32dev/sdkconfig.defaults` will invalidate any stale `sdkconfig.esp32dev` on the next build.
