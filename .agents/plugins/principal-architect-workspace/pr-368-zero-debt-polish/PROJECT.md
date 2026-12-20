---
schema_version: 1
charter:
  pr_id: PR-368
  programme_id: prog-esp32dev-hardening
  slug: pr-368-zero-debt-polish
  title: 'fix(ota,app,ci,tests): close all audit non-blocking items and tech debt
    from esp32dev hardening'
  branch: feat/pr-368-zero-debt-polish
  base_branch: test/esp32dev-verify-all
  depends_on: []
  allowed_modules:
  - platformio.ini
  - modules/Application/
  - modules/OTAUpdateManager/
  - lib/OTADownloadEngine/
  - test/stubs/platform/esp_partition.h
  - test/test_unit/test_application/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_otaUpdateManager/
  - test/test_hardware/test_wifi/
  - test/web/tests/display.spec.ts
  - scripts/read_boot_log.py
  - scripts/check_firmware_size.py
  - scripts/tests/
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: 3ed277814458d6eea607922b6b2412cfa7859ccaa2067e91f350550fc249042d
status: AUDIT_APPROVED
approved_at: '2026-12-20T11:07:12.143484Z'
github_pr: null
work_orders:
- id: WO-368.1
  slug: wo1-ota-and-stubs
  title: Scrub inactive slot on pull-OTA aborts, investigate 409 flush, fix esp_partition_t
    linkage
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: be13c76fdb17e38023bd6aebca18c9fe28bcc55a
- id: WO-368.2
  slug: wo2-app-and-tests
  title: Fix AP-mode APP_CONFIGURING republish, add tick-name/boundary tests, silence
    test_wifi noise
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 3835d544ad1cab7ecb908a2f4435dc58eff9a3fb
- id: WO-368.3
  slug: wo3-build-scripts-docs
  title: Give esp32dev_ota distinct BOARD_ID, harden boot-log/size scripts, clarify
    perf-guide docs
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 2909f751340681cd1e05d9d15e3ee935ef219299
- id: WO-368.4
  slug: wo4-playwright-flake
  title: Fix display.spec.ts brightness slider hydration flake under parallel workers
  complexity: mechanical
  status: COMPLETED
  attempts: 1
  commit_sha: 645e019cfb9b912fe2df47e652464b03d9ce8a6a
---

# PR-368 — fix(ota,app,ci,tests): close all audit non-blocking items and tech debt from esp32dev hardening

## 1. PR Charter: Scope, Goals, & Non-Goals

Close **every** non-blocking audit finding and remaining tech-debt item identified across `PR-355`, `PR-360`, `PR-358`, `PR-364`, `PR-361`, `PR-363`, and `PR-362` (plus the `display.spec.ts:120` Playwright flake and `BOARD_ID` parity for `esp32dev_ota`).

### Goals
1. **OTA & Stubs (`lib/OTADownloadEngine/`, `modules/OTAUpdateManager/`, `test/stubs/platform/esp_partition.h`):**
   - `OTADownloadEngine.cpp`: add a clean internal helper `abortAndScrubInactiveSlot()` (scrubbing first 4 KB sector of the inactive OTA partition, matching `OTAUpdateManager::abortAndScrubInactiveSlot_()`) and call it on all 7 pull-OTA `Update.abort()` failure paths (`L656`, `697`, `714`, `747`, `758`, `770`, `777`). Add native unit test assertion in `test_ota_download_engine`.
   - `OTAUpdateManager.cpp`: investigate `NormalBootUploadRejectHandler::handleRequest()` so the `409` JSON body (`code: "ota_boot_required"`) is flushed cleanly before closing the socket (avoiding avoidable `curl rc=56` empty body where LWIP allows; document clearly if kernel TCP RST on immediate-body unread bytes is unavoidable after flush).
   - `test/stubs/platform/esp_partition.h`: replace anonymous `typedef struct { ... } esp_partition_t;` (with default member initializers) with `struct esp_partition_t { ... };` to eliminate `-Wnon-c-typedef-for-linkage`.
2. **Application & Tests (`modules/Application/`, `test/test_unit/test_application/`, `test/test_hardware/test_wifi/`):**
   - `Application.cpp:442-454`: when `_wifiManager.getAPMode()` is true, compare against `"192.168.4.1"` instead of `WiFi.localIP()` (`0.0.0.0`), eliminating the root cause of AP-mode `APP_CONFIGURING` re-publishing every 500 ms! Add native unit test verifying AP-mode `APP_CONFIGURING` is NOT re-published identically every 500 ms.
   - `test_application.cpp`: add assertions for `TimeManager::getTickName()` and `OTAUpdateManager::getTickName()`, plus boundary tests for `elapsedMs == 2 * budgetMs` (no spike bypass) and `budgetMs > UINT32_MAX / 2u` (no uint32 overflow).
   - `test/test_hardware/test_wifi/test_main.cpp`: ensure `test_wifi_manager_reset_config()` does not trigger `ESP_ERR_WIFI_NOT_INIT` noise (call `wifiMgr->begin()` or guard cleanly).
3. **Build, `deploy_release.py` Parity & Tooling (`platformio.ini`, `scripts/read_boot_log.py`, `scripts/check_firmware_size.py`, `scripts/tests/`, `docs/developer/`):**
   - `platformio.ini`: introduce `[esp32dev_common]` (mirroring `[esp32s3nano_common]`, omitting `-DBOARD_ID`), so `[env:esp32dev]` / `[env:esp32dev_ha]` keep `-DBOARD_ID=\"esp32dev\"` and **`[env:esp32dev_ota]` uses `-DBOARD_ID=\"esp32dev_ota\"`**, passing `scripts/deploy_release.py validate_board_ids(["esp32dev_ota"], dry_run=False)` cleanly! Update `docs/developer/ota-update-system.md` to remove the now-obsolete parity-abort caveat.
   - `scripts/read_boot_log.py`: match Linux `/dev/ttyUSB*` CP210x/CH340 bridges as `classic` inside `detect_reset_mode()`, plus unit tests in `scripts/tests/test_read_boot_log.py`.
   - `scripts/check_firmware_size.py`: reject malformed `0x10K` hex+suffix, open files with `utf-8-sig`, and support basic `${env.key}` PlatformIO interpolation, plus unit tests in `scripts/tests/test_check_firmware_size.py`.
   - `docs/developer/performance-guide.md:274`: clarify `CORE_DEBUG_LEVEL=3` (Arduino `log_*`) vs `CONFIG_LOG_MAXIMUM_LEVEL=3` (ESP-IDF `ESP_LOGI`/`ESP_LOGW`).
4. **Playwright Flake Fix (`test/web/tests/display.spec.ts`):**
   - Fix the intermittent brightness slider flake at `display.spec.ts:120` under 7-worker parallelism (wait for initial mock hydration `#display-brightness` value `'200'` before attaching/filling `'128'`). Verify stability with repeated Playwright runs.

### Non-Goals
- Do NOT modify `hardware/esp32dev/partitions.csv`.
- Do NOT push to GitHub or modify external `cblabs-org/esp32-app-foundation-releases`.
- Do NOT modify `OTAUpdateManager` default `"stable"` channel (we stay on `beta` series `v1.0.1-beta.12` for now; `stable` comes later).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Native/host tests:** Run `pio_test` (`native`) with `test_unit/`-qualified filters for `test_application`, `test_ota_download_engine`, `test_otaUpdateManager`, `test_u8g2Display`, `test_webServer`, `test_wifiManager`.
- **Verification floor:** `check_newlib_printf.py`, `python3.13 -m pytest scripts/tests/`, `doc_lint.py`, `check_doc_cpp_samples.py`, `run_web_tests.py` (confirm `display.spec.ts` passes reliably!).
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

All four Work Orders have strictly disjoint `allowed_files` and zero cross-WO dependencies, enabling a single parallel execution wave (Wave 1) using `workspace="branch"` followed by cherry-picking verified commits onto `feat/pr-368-zero-debt-polish`.

| WO ID | Slug | Complexity | Scope (Single-Writer `allowed_files`) |
| :--- | :--- | :--- | :--- |
| `WO-368.1` | `wo1-ota-and-stubs` | `standard` | `lib/OTADownloadEngine/OTADownloadEngine.cpp`, `modules/OTAUpdateManager/OTAUpdateManager.cpp`, `test/stubs/platform/esp_partition.h`, `test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`, `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` |
| `WO-368.2` | `wo2-app-and-tests` | `standard` | `modules/Application/Application.cpp`, `test/test_unit/test_application/test_application.cpp`, `test/test_hardware/test_wifi/test_main.cpp` |
| `WO-368.3` | `wo3-build-scripts-docs` | `standard` | `platformio.ini`, `scripts/read_boot_log.py`, `scripts/check_firmware_size.py`, `scripts/tests/test_read_boot_log.py`, `scripts/tests/test_check_firmware_size.py`, `scripts/tests/test_deploy_release.py`, `docs/developer/performance-guide.md`, `docs/developer/ota-update-system.md` |
| `WO-368.4` | `wo4-playwright-flake` | `mechanical` | `test/web/tests/display.spec.ts` |

### Key Implementation Notes Discovered During Pre-Plan Inspection
1. **`docs/developer/performance-guide.md`**: The `CORE_DEBUG_LEVEL` row is on line **508** (not line 274). WO-368.3 updates line 508 accurately.
2. **`scripts/tests/test_check_firmware_size.py`**: Currently asserts `("0x10K", 16 * 1024)` and `("0X2m", 2 * 1024 * 1024)` as *valid* (lines 55–56). WO-368.3 moves them to `test_parse_partition_size_invalid` alongside fixing `_SIZE_RE`.
3. **`scripts/tests/test_deploy_release.py`**: `test_repo_platformio_board_ids_match_env_names` checks `("esp32dev", "esp32s3nano", "esp32s3nano_ble_ota", "crowpanel-128-rotary")`; WO-368.3 adds `"esp32dev_ota"` so parity is enforced continuously.
4. **`test/stubs/platform/esp_ota_ops.h`**: `updatePartition` defaults to `size = 0`; WO-368.1 tests must set `_mockOtaOpsState().updatePartition.size = 0x180000u` (matching `test_otaUpdateManager.cpp`) to exercise the 4 KB scrub check.
5. **PA-owned MCP verification**: Because Tier 3 `pa-engineer` workers lack `pio_*` MCP access and must not invoke raw `pio` CLI (`04-mcp-tooling.md`), the PA runs `pio_test` (`native`, all 6 unit suites with non-zero counts), `pio_build` (`esp32dev_ota`, `esp32s3nano_ble_ota`), `pio_test(esp32dev, test_hardware/test_wifi, compileOnly: true)`, `python3.13 -m pytest scripts/tests/`, and `python3 scripts/run_web_tests.py` after integrating Wave 1.
6. **Dirty tree / `.memory/` safety**: Pre-existing dirty `.memory/`, `PROGRAM.md`, `pr-362/PROJECT.md`, and `pr-363-*/wo*` must never be stashed, discarded, or included in PR commits.

## 4. Outcome & Session Log

- `2026-12-20`: `pa-critic` reviewed decomposition (`NEEDS_REVISION`: corrected `WO-368.2` AP-mode `WifiManager` 2 s Init timer FSM sequence and added `WO-368.3` `split(".", 1)` note). Plan approved and locked via `pa pr approve-plan PR-368` (4 WOs, 1 parallel wave).
- `2026-12-20`: Wave 1 executed in parallel across all 4 disjoint WOs (`WO-368.1`..`WO-368.4`).
  - `WO-368.1`: `be13c76fdb17e38023bd6aebca18c9fe28bcc55a` (`receipt_id: null` — pre-existing dirty `PROGRAM.md` / `pr-362` / `pr-363-*` / `.memory/` left untouched).
  - `WO-368.2`: `3835d544ad1cab7ecb908a2f4435dc58eff9a3fb` (`receipt_id: null`; added `app.disableWifi()` in `RepeatedIdenticalCallsSuppressLogWhileEventStillPublishes` after fixing AP-mode IP check). Surfaced follow-up note: `WifiManager::resetConfig()` (`modules/WifiManager/WifiManager.cpp:252-253`, outside `allowed_modules`) calls `esp_wifi_restore()` after `WiFi.disconnect(true, true)`.
  - `WO-368.3`: `2909f751340681cd1e05d9d15e3ee935ef219299` (`receipt_id: null`).
  - `WO-368.4`: `645e019cfb9b912fe2df47e652464b03d9ce8a6a` (`receipt_id: null`).
- `2026-12-20`: PA Verification results (all PASS):
  - Native GoogleTest (via `pio_test`): `test_application` **76/76**, `test_ota_download_engine` **20/20**, `test_otaUpdateManager` **68/68**, `test_u8g2Display` **222/222**, `test_webServer` **37/37**, `test_wifiManager` **57/57** (**480/480 total**).
  - Firmware builds (via `pio_build`): `esp32dev_ota` OK (`RAM: 66280 B`, `Flash: 1463971 B`, app slot `1464368 / 1572864 B` = `93.1%`, `106.0 KB free`); `esp32s3nano_ble_ota` OK (`RAM: 72100 B`, `Flash: 1817903 B`, app slot `1818304 / 4194304 B` = `43.4%`, `2320.3 KB free`).
  - Hardware test compile check (via `pio_test`, `compileOnly: true`): `esp32dev:test_hardware/test_wifi` compiled cleanly (`997751 B`).
  - Verification floor: `check_newlib_printf.py` OK (`0 violations`), `python3.13 -m pytest scripts/tests/` **307 passed**, `doc_lint.py` exit `0`, `check_doc_cpp_samples.py` `50 contracts / 42 samples PASSED, 0 FAILED`, `validate_board_ids(['esp32dev_ota'], dry_run=False)` OK, `run_web_tests.py` **111 passed, 0 failed** (`display.spec.ts --repeat-each=10` **130/130**).
  - `-Wnon-c-typedef-for-linkage` absent from `test_ota_download_engine` build log.
