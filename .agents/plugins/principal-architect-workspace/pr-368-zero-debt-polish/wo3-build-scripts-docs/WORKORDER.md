---
schema_version: 1
wo_id: WO-368.3
pr_id: PR-368
title: Give esp32dev_ota distinct BOARD_ID, harden boot-log/size scripts, clarify
  perf-guide docs
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- platformio.ini
- scripts/read_boot_log.py
- scripts/check_firmware_size.py
- scripts/tests/test_read_boot_log.py
- scripts/tests/test_check_firmware_size.py
- scripts/tests/test_deploy_release.py
- docs/developer/performance-guide.md
- docs/developer/ota-update-system.md
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py
  && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 372644a235d0329f520604c4da5db303457cb4d739347eeba2e09879982ccc2f
completion:
  commit_sha: 2909f751340681cd1e05d9d15e3ee935ef219299
  receipt_id: null
  files_modified:
  - platformio.ini
  - scripts/read_boot_log.py
  - scripts/check_firmware_size.py
  - scripts/tests/test_read_boot_log.py
  - scripts/tests/test_check_firmware_size.py
  - scripts/tests/test_deploy_release.py
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  verification_summary: >-
    python3.13 -m pytest scripts/tests/ (307 passed in 3.48s),
    python3 scripts/doc_lint.py (exit 0),
    python3 scripts/check_doc_cpp_samples.py (50 contracts passed, 42 samples passed, 0 failed),
    deploy_release.validate_board_ids(['esp32dev_ota'], dry_run=False) (OK).
    No git commit or pa wo verify receipt created per Wave 1 parallel-workspace coordination; PA owns atomic commit and receipt.
---

# WO-368.3 — Give esp32dev_ota distinct BOARD_ID, harden boot-log/size scripts, clarify perf-guide docs

## 1. Role & Objective

Close Charter Goal 3 of `PR-368` by:
1. Refactoring `platformio.ini` to introduce `[esp32dev_common]` (mirroring `[esp32s3nano_common]`, omitting `-DBOARD_ID`) so `[env:esp32dev]` / `[env:esp32dev_ha]` keep `-DBOARD_ID=\"esp32dev\"` and `[env:esp32dev_ota]` defines `-DBOARD_ID=\"esp32dev_ota\"` — passing `deploy_release.py validate_board_ids(["esp32dev_ota"], dry_run=False)`.
2. Updating `scripts/tests/test_deploy_release.py` to include `"esp32dev_ota"` in `test_repo_platformio_board_ids_match_env_names`.
3. Updating `docs/developer/ota-update-system.md` to reflect `[esp32dev_common]` and `-DBOARD_ID=\"esp32dev_ota\"` and remove the obsolete parity-abort caveat.
4. Updating `scripts/read_boot_log.py` so Linux `/dev/ttyUSB*` CP210x/CH340 bridges match `classic` in `detect_reset_mode()`, with unit tests in `scripts/tests/test_read_boot_log.py`.
5. Hardening `scripts/check_firmware_size.py` to reject malformed `0x10K` hex+suffix, open files with `utf-8-sig`, and support basic `${env.key}` / `${section.key}` PlatformIO interpolation, with unit tests in `scripts/tests/test_check_firmware_size.py`.
6. Clarifying `docs/developer/performance-guide.md` line 508 (`CORE_DEBUG_LEVEL=3` Arduino `log_*` vs `CONFIG_LOG_MAXIMUM_LEVEL=3` ESP-IDF `ESP_LOGI`/`ESP_LOGW`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** ONLY modify the 8 files listed in `allowed_files` above.
- **Forbidden actions:** Do NOT modify `hardware/esp32dev/partitions.csv`. Do NOT run `pio`, `platformio`, or `esptool` CLI (`04-mcp-tooling.md`). Do NOT touch `.memory/`, `PROGRAM.md`, or any file outside `allowed_files`. Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, or `git merge`.
- **Keep `doc_lint.py` and `pytest` 100% green.**

## 3. Line-Item Instructions

1. **`platformio.ini` (lines 56-98):**
   - Mirror `[esp32s3nano_common]` (lines 102-113):
     ```ini
     [esp32dev_common]
     build_flags           =
         ${env:base_esp32.build_flags}
         -DBOARD_HEADER=\"hardware/esp32dev/board.h\"
         -D WITH_DISPLAY_U8G2 ; Hardware-sourced availability flag (HC-6)
         -D WITH_MCP
         -D WITH_AUDIT
         -DU8G2_WITHOUT_FONT_ROTATION
         -DU8G2_WITHOUT_UNICODE
     ```
   - `[env:esp32dev]`: use `${esp32dev_common.build_flags}` + `-DBOARD_ID=\"esp32dev\"`.
   - `[env:esp32dev_ha]`: inherits `[env:esp32dev]` (keeps `-DBOARD_ID=\"esp32dev\"` + `-D WITH_HOMEASSISTANT`).
   - `[env:esp32dev_ota]`: update comment (distinct `BOARD_ID="esp32dev_ota"`), keep `extends = env:esp32dev` (for board/partitions/cmake/lib_deps), and override `build_flags` to:
     ```ini
     build_flags           =
         ${esp32dev_common.build_flags}
         -DBOARD_ID=\"esp32dev_ota\"
         -D WITH_OTA
     ```
     (Check `lib_deps` keeps `${env:esp32dev.lib_deps}` + `OTAUpdateManager`, and check no duplicate `-DBOARD_ID` flag exists for `[env:esp32dev_ota]`!)
   - Verify with python:
     ```bash
     python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import deploy_release as dr; dr.validate_board_ids(['esp32dev_ota'], dry_run=False)"
     ```

2. **`scripts/tests/test_deploy_release.py` (line 1180):**
   - Add `"esp32dev_ota"` to the tuple in `test_repo_platformio_board_ids_match_env_names`:
     `("esp32dev", "esp32dev_ota", "esp32s3nano", "esp32s3nano_ble_ota", "crowpanel-128-rotary")`.

3. **`docs/developer/ota-update-system.md` (lines 514-540):**
   - Update the `[env:esp32dev]` / `[env:esp32dev_ota]` snippet and remove the obsolete parity-abort callout note at line 538 (noting cleanly that `[env:esp32dev_ota]` now uses `[esp32dev_common]` + `-DBOARD_ID=\"esp32dev_ota\"`, matching `esp32s3nano_ble_ota` and passing `validate_board_ids(["esp32dev_ota"], dry_run=False)`). Keep prose crisp and accurate.

4. **`scripts/read_boot_log.py` and `scripts/tests/test_read_boot_log.py`:**
   - In `detect_reset_mode(port: str)`: match `"usbserial"`, `"wchusbserial"`, or `"ttyusb"` (case-insensitive via `port_lower`). Update the module docstring line 8 to mention `/dev/ttyUSB*` as well.
   - In `scripts/tests/test_read_boot_log.py`: add parametrized cases for `("/dev/ttyUSB0", "classic")` and `("/dev/TTYUSB1", "classic")` in `test_detect_reset_mode`.

5. **`scripts/check_firmware_size.py` and `scripts/tests/test_check_firmware_size.py`:**
   - Reject malformed hex+suffix values like `0x10K` / `0X2m`:
     Change `_SIZE_RE` from `r"^(0[xX][0-9a-fA-F]+|[0-9]+)([kKmM])?$"` to:
     ```python
     _SIZE_RE = re.compile(r"^(?:0[xX][0-9a-fA-F]+|[0-9]+[kKmM]?)$")
     ```
     and update `parse_partition_size()` accordingly (e.g. if `cleaned` starts with `0x`/`0X`, parse base 16 with multiplier 1; otherwise peel optional trailing `[kKmM]` suffix and parse base 10 with `_MULTIPLIERS[suffix]`). Update docstring slightly to state suffixes apply to decimal values only.
   - Open `partitions.csv` and `platformio.ini` with `encoding="utf-8-sig"` (lines 93 and 144).
   - Add basic `${section.key}` PlatformIO interpolation in `resolve_env_paths()` (split with `split(".", 1)` so dotted option names like `${env.board_build.partitions}` yield `section="env"`, `option="board_build.partitions"`; map `section == "env"` to `start_section`, otherwise resolve `section` literally or as `env:<section>`; guard against cycles/max depth and raise `ValueError` cleanly if unresolved or cyclic).
   - In `scripts/tests/test_check_firmware_size.py`:
     - Move `"0x10K"` and `"0X2m"` from `test_parse_partition_size_valid` (lines 55-56) to `test_parse_partition_size_invalid`.
     - Add tests for UTF-8 BOM (`utf-8-sig`) in both `partitions.csv` and `platformio.ini`.
     - Add tests for `${section.key}` / `${env.key}` interpolation in `resolve_env_paths()` (valid interpolation, missing interpolation target, and cyclic interpolation).

6. **`docs/developer/performance-guide.md` (line 508 — note: NOT line 274!):**
   - Clarify the table row at line 508 accurately: `CORE_DEBUG_LEVEL` controls Arduino `log_*` macros (`log_e`/`log_w`/`log_i`/`log_d`/`log_v`), while `CONFIG_LOG_MAXIMUM_LEVEL` (in `sdkconfig.defaults`) controls ESP-IDF `ESP_LOGI`/`ESP_LOGW` format strings and call sites.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`.
- Run `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import deploy_release as dr; dr.validate_board_ids(['esp32dev_ota'], dry_run=False)"`.
- Note `receipt_id: null` honestly if `pa wo verify` cannot pass due to pre-existing dirty `PROGRAM.md`/`pr-362`/`pr-363` files.
- Stage and commit ONLY your `allowed_files` + your `WORKORDER.md` (if in a branch workspace). Do NOT touch `.memory/`.
- Fill out `## Completion Report` in Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata).

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

All line items for `WO-368.3` are complete within `allowed_files`. No git staging/commit or `pa wo verify` was executed per Wave 1 parallel-workspace instructions (`commit_sha: null`, `receipt_id: null`; PA creates the atomic commit).

### Changes
- [platformio.ini](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/platformio.ini): Extracted `[esp32dev_common]` (without `-DBOARD_ID`, mirroring `[esp32s3nano_common]`). `[env:esp32dev]` (and `[env:esp32dev_ha]`) keep `-DBOARD_ID=\"esp32dev\"`; `[env:esp32dev_ota]` extends `env:esp32dev` for board/partitions/cmake/lib_deps and overrides `build_flags` to `${esp32dev_common.build_flags}` + `-DBOARD_ID=\"esp32dev_ota\"` + `-D WITH_OTA` (no duplicate `-DBOARD_ID`).
- [scripts/tests/test_deploy_release.py](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/scripts/tests/test_deploy_release.py): Added `"esp32dev_ota"` to `test_repo_platformio_board_ids_match_env_names`.
- [docs/developer/ota-update-system.md](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/docs/developer/ota-update-system.md): Updated the `§8.2` INI snippet to reflect `[esp32dev_common]` and `-DBOARD_ID=\"esp32dev_ota\"`, and replaced the obsolete parity-abort callout note.
- [scripts/read_boot_log.py](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/scripts/read_boot_log.py): Updated `detect_reset_mode()` and module docstring to match `ttyusb` (`/dev/ttyUSB*`) as `classic` (case-insensitive).
- [scripts/tests/test_read_boot_log.py](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/scripts/tests/test_read_boot_log.py): Added `("/dev/ttyUSB0", "classic")` and `("/dev/TTYUSB1", "classic")` parametrized cases.
- [scripts/check_firmware_size.py](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/scripts/check_firmware_size.py):
  - Tightened `_SIZE_RE` and `parse_partition_size()` so `K`/`k`/`M`/`m` suffixes apply only to decimal values (rejecting `0x10K` / `0X2m`).
  - Switched `find_app_slot()` and `resolve_env_paths()` to `encoding="utf-8-sig"`.
  - Added `${section.key}` / `${env.key}` PlatformIO interpolation in `resolve_env_paths()` (using `partition(".")` for dotted option names like `board_build.partitions`, mapping `env` to `start_section`, checking `extends` trees, and guarding against unresolved references, cycles via per-branch `frozenset`, and max depth 16).
- [scripts/tests/test_check_firmware_size.py](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/scripts/tests/test_check_firmware_size.py): Moved `"0x10K"` and `"0X2m"` to `test_parse_partition_size_invalid`; added UTF-8 BOM tests for both `partitions.csv` and `platformio.ini`; added valid, missing-target, and cyclic interpolation tests.
- [docs/developer/performance-guide.md](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/docs/developer/performance-guide.md): Clarified line 508 to distinguish `CORE_DEBUG_LEVEL` (Arduino `log_*` macros in `platformio.ini`) from `CONFIG_LOG_MAXIMUM_LEVEL` (ESP-IDF `ESP_LOGI`/`ESP_LOGW` in `sdkconfig.defaults`).

### Verification
- `python3.13 -m pytest scripts/tests/` -> **307 passed in 3.48s**
- `python3 scripts/doc_lint.py` -> **exit 0**
- `python3 scripts/check_doc_cpp_samples.py` -> **50 contracts PASSED, 42 samples PASSED, 132 SKIPPED, 0 FAILED**
- `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import deploy_release as dr; dr.validate_board_ids(['esp32dev_ota'], dry_run=False); print('OK')"` -> **OK**
- `generate_manifest.detect_board_id_from_platformio` check -> `esp32dev -> esp32dev`, `esp32dev_ha -> esp32dev`, `esp32dev_ota -> esp32dev_ota`, `esp32s3nano -> esp32s3nano`, `esp32s3nano_ble_ota -> esp32s3nano_ble_ota`, `crowpanel-128-rotary -> crowpanel-128-rotary`
- Expanded `build_flags` check -> single `-DBOARD_ID` in each of `env:esp32dev`, `env:esp32dev_ha`, and `env:esp32dev_ota`
