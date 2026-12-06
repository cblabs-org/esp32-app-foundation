---
schema_version: 1
charter:
  pr_id: PR-338
  programme_id: prog-ota-stabilisation
  slug: pr-338-ble-ota-hardware-tests
  title: 'test(ble,ota): hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown
    suite'
  branch: feat/pr-338-ble-ota-hardware-tests
  base_branch: feat/pr-337-ota-test-clock-determinism
  depends_on:
  - PR-337
  allowed_modules:
  - platformio.ini
  - test/test_hardware/test_ble_ota/
  - test/test_hardware/test_ota/
  - modules/OTAUpdateManager/
  - modules/BLEManager/
  - modules/DataManager/
  - modules/WebServer/
  - modules/Application/Application.cpp
  - lib/OTADownloadEngine/
  - lib/OTAManifest/
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: 0c174632aca60f9d5a14475f60acfb849091660611d5da3824c666a1090b471a
status: GRADUATED
approved_at: '2026-11-29T21:58:53.446751Z'
github_pr: null
work_orders:
- id: WO-338.1
  slug: wo1-esp32s3nano-ble-ota-env
  title: Add esp32s3nano_ble_ota PlatformIO environment
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: df91c717d030462d510f31f14667b4a920265bce
- id: WO-338.2
  slug: wo2-hardware-ble-ota-suite
  title: Add hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown Unity
    suite
  complexity: standard
  status: COMPLETED
  attempts: 2
  commit_sha: 91bc31d3f43dfe2551a82322fced8f79156d5fa0
---

# PR-338 — test(ble,ota): hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown suite

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Explicitly validate OTA stability, EventBus ring buffers (`#227`), PSRAM/DRAM headroom (`#320`, `#321`), and OTA module preparation/teardown (`#230`) on live ESP32-S3 hardware (`/dev/cu.usbmodem101`) **while the NimBLE BLE stack is installed, initialized, active, and actively advertising**:
1. **`platformio.ini` (`[env:esp32s3nano_ble_ota]`):**
   - Add `[env:esp32s3nano_ble_ota]` extending `env:esp32s3nano_ble` with `-D WITH_OTA` (plus `OTAUpdateManager` in `lib_deps` if required by `lib_compat_mode = strict` / `lib_ldf_mode = deep`).
   - Preserve `[env:esp32s3nano_ble]` and `[platformio] default_envs` unchanged.
2. **New Hardware Unity Suite (`test/test_hardware/test_ble_ota/test_ble_ota.cpp`):**
   - Include CB Labs Apache-2.0 header, Newlib-nano `%u` + `static_cast<unsigned>(...)` formatting, and a test-only RSA-2048 public key PEM + precomputed signature (zero private keys/secrets; must pass `gitleaks`).
   - Boot real `Application` + `BLEManager` (+ `OTAUpdateManager` under `#ifdef WITH_OTA`) and force operational BLE in `Configuring` by applying `{"enabled": true, "advertiseInConfiguring": true}` (so NimBLE host task, GATT/DIS server, and advertising become `BLEManager::State::Active` even without NVS Wi-Fi STA credentials on bench):
     1. `test_ble_stack_operational_and_advertising`: Asserts Kconfig flags (`CONFIG_BT_ENABLED`, `CONFIG_BT_NIMBLE_ENABLED`, `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL`, `CONFIG_ESP_COEX_SW_COEXIST_ENABLE`, `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`), brings `BLEManager` to `State::Active` with `isAdvertising() == true`, checks `esp_app_get_description()->version == BUILD_VERSION`, and logs operational DRAM (`free`, `largest_block`, `min_free`) and PSRAM free.
     2. `test_ble_active_ota_crypto_manifest_and_littlefs_safety`: While `BLEManager` is `Active` and advertising, exercises hardware `MbedTLSSignatureVerifier` RSA-2048/SHA-256 verification (valid, tampered payload, flipped signature bit), heap-allocated `std::unique_ptr<OTAManifest>` v2 parsing (`stable`, `rc`, `size`, `sha256`), and multiple LittleFS write/flush/read-back/remove cycles on real SPI flash, asserting zero faults and `BLEManager` remains `Active` & advertising.
     3. `test_ble_ota_pause_resume_and_progress_burst` (`#ifdef WITH_OTA`): Verifies `OTAUpdateManager` contracts (`isValidChannel`, `checkSecurityVersion`, `setDeferralCheck`, `setDefaultAutoCheck`, `setDefaultCheckOnBoot`), sets `BLEOtaMode::Pause`, publishes `OTA_PREPARING(true)` + a 16-event `OTA_PROGRESS(complete=false)` burst via real FreeRTOS `EventBus`, pumps `app.tick()` + `delay(20)`, asserts `BLEManager::State::Paused`, `isAdvertising() == false`, `getDroppedEventsCount() == 0`, and `app.getDataManager().isOtaPaused() == true`; then publishes `OTA_PREPARING(false)` + `OTA_PROGRESS(complete=true, success=false)`, pumps `app.tick()`, asserts `State::Active`, `isAdvertising() == true`, and `isOtaPaused() == false`; finally verifies admin-pause protection (`pause("admin")` -> OTA failure event -> stays `Paused` -> `resume()` restores `Active`).
     4. `test_ble_ota_full_teardown_reclaims_dram` (run LAST in `setup()` under `#ifdef WITH_OTA`; on `!WITH_OTA` builds run cleanly or verify pause/resume so `esp32s3nano_ble` also passes): Measures `freeDramBefore` / `largestBlockBefore` while `BLEManager` is `Active` & advertising, sets `BLEOtaMode::FullTeardown` with `threshold = 0`, publishes `OTA_PREPARING(true)` and pumps `app.tick()`, asserts `State::Disabled` and `isAdvertising() == false`, measures `freeDramAfter` / `largestBlockAfter`, prints exact reclaimed bytes, asserts `freeDramAfter > freeDramBefore + 20480` (> 20 KB reclaimed), calls `bleManager.resume()` asserting safe `State::Disabled` no-op, and runs post-teardown mbedTLS RSA-2048 + LittleFS write/read/remove checks. Never emits `OTA_PREPARING(false)` afterwards so `UNITY_END()` completes without rebooting.
3. **Hardware Bug Fixes (Only If Revealed):**
   - If compiling or running `esp32s3nano_ble_ota` uncovers a genuine `ESP_PLATFORM` + `WITH_BLE` + `WITH_OTA` defect inside `allowed_modules`, fix it cleanly and add native unit coverage.

### Non-Goals
- Do NOT modify `[env:esp32s3nano_ble]`, `[platformio] default_envs`, `hardware/_common/sdkconfig.ble.defaults`, PR `#292` exclusion-zone files (`modules/U8G2Display/`), or `README.md`.
- Do NOT push branches or tags to remote remotes.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build, Size & Hardware Verification Matrix (`pio-antigravity_pio` MCP tools only):**
  1. `pio_build` and `pio_size_report` on BOTH `esp32s3nano_ble` and `esp32s3nano_ble_ota`, plus `esp_app_desc_t.version == BUILD_VERSION` check on `.pio/build/esp32s3nano_ble_ota/firmware.bin`.
  2. Hardware Unity runs on `/dev/cu.usbmodem101`:
     - `esp32s3nano_ble`: `test_hardware/test_ota` (6/6) and `test_hardware/test_ble_ota`
     - `esp32s3nano_ble_ota`: `test_hardware/test_ota` (7/7) and `test_hardware/test_ble_ota` (4/4)
  3. Full live `esp32s3nano_ble_ota` application firmware flash (`pio_flash`) + 35s serial boot & heartbeat capture (`pio_serial_monitor`) on `/dev/cu.usbmodem101` recording `free_heap` / `dram` / `dram_min` with both BLE and OTA compiled into the firmware.
  4. Native regression check (`pio_test(environment="native", ...)` on affected suites) + full verification floor (`check_newlib_printf.py`, `pytest scripts/tests/`, `doc_lint.py`, `check_doc_cpp_samples.py`, `run_web_tests.py`) + `gitleaks` check on `test/test_hardware/test_ble_ota`.
- **Versioning Rule (`03-versioning.md`):** If any production C++ file under `modules/` or `lib/` is modified, create a local-only beta tag (`python3 scripts/next_version.py --channel beta --tag`, NO `--push`) before flashing. Otherwise `v1.0.0-beta.5` already covers the firmware sources (`test/`-only + new `[env:esp32s3nano_ble_ota]`).

## 3. Implementation Plan & Work Order Breakdown

PR-338 is decomposed into two sequential Work Orders within the locked Part I Charter (`allowed_modules`), with room for a follow-up fix WO only if live hardware builds/tests uncover a genuine `ESP_PLATFORM` + `WITH_BLE` + `WITH_OTA` defect:

1. **`WO-338.1` (`wo1-esp32s3nano-ble-ota-env`, complexity: `standard`):**
   - Add `[env:esp32s3nano_ble_ota]` to `platformio.ini` extending `env:esp32s3nano_ble` with `-D WITH_OTA` and `OTAUpdateManager` in `lib_deps`, leaving `[env:esp32s3nano_ble]` and `[platformio] default_envs` unchanged.
   - Verify `pio_build` and `pio_size_report` on both `esp32s3nano_ble` and `esp32s3nano_ble_ota`, plus `esp_app_desc_t.version == BUILD_VERSION` on `.pio/build/esp32s3nano_ble_ota/firmware.bin`.
2. **`WO-338.2` (`wo2-hardware-ble-ota-suite`, complexity: `standard`):**
   - Create `test/test_hardware/test_ble_ota/test_ble_ota.cpp` with CB Labs Apache-2.0 header, Newlib-nano `%u` + `static_cast<unsigned>(...)` formatting, `#include "sdkconfig.h"`, test-only RSA-2048 public key + precomputed signature (zero secrets), and live `Application` + `BLEManager` + `OTAUpdateManager` hardware tests covering Kconfig + operational advertising (`test_ble_stack_operational_and_advertising`), active BLE mbedTLS/OTAManifest/LittleFS SPI flash XIP safety (`test_ble_active_ota_crypto_manifest_and_littlefs_safety`), `BLEOtaMode::Pause`/resume + 16-event progress burst + `DataManager::isOtaPaused()` + admin-pause protection (`test_ble_ota_pause_resume_and_progress_burst`), and `BLEOtaMode::FullTeardown` DRAM reclamation (`test_ble_ota_full_teardown_reclaims_dram`, run last, plus non-OTA pause/resume fallback for `esp32s3nano_ble`).
   - Run the full hardware test matrix on `/dev/cu.usbmodem101` (`test_hardware/test_ota` and `test_hardware/test_ble_ota` on both `esp32s3nano_ble` and `esp32s3nano_ble_ota`), `gitleaks`, and the verification floor.

## 4. Outcome & Session Log

<!-- pa:graduation-summary start -->
### Graduation Summary (`PR-338` / `pr-338-ble-ota-hardware-tests` — `GRADUATED`)

- **Completed Date:** 2026-11-29
- **Graduation Mode:** `builtin`
- **Latest Audit:** Round 1 — `APPROVED` (`2561178192e1`)

| WO-ID | Status | Attempts | Commit SHA |
|---|---|---|---|
| WO-338.1 | COMPLETED | 1 | `df91c717d030` |
| WO-338.2 | COMPLETED | 2 | `91bc31d3f43d` |
<!-- pa:graduation-summary end -->
