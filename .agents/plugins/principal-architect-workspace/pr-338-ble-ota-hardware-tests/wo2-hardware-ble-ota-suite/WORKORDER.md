---
schema_version: 1
wo_id: WO-338.2
pr_id: PR-338
title: Add hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown Unity
  suite
complexity: standard
status: PENDING
allowed_files:
- test/test_hardware/test_ble_ota/test_ble_ota.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- hardware/_common/sdkconfig.ble.defaults
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 9d806028d07b30d0cdde915ef415b94bb242241ee74e207c9990c8aff2aadcb1
completion: null
---

# WO-338.2 — Add hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown Unity suite

## 1. Role & Objective

You are executing `WO-338.2` on branch `feat/pr-338-ble-ota-hardware-tests` for `PR-338` (`prog-ota-stabilisation`). Your objective is to create the live ESP32-S3 hardware Unity test suite `test/test_hardware/test_ble_ota/test_ble_ota.cpp` validating BLE+OTA coexistence, EventBus ring buffers (`#227`), PSRAM/DRAM headroom (`#320`, `#321`), SPI flash XIP safety (mbedTLS + LittleFS while NimBLE is active), and OTA BLE preparation (`Pause` vs `FullTeardown`, `#230`) on `/dev/cu.usbmodem101`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Create/modify ONLY `test/test_hardware/test_ble_ota/test_ble_ota.cpp`, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER modify `modules/`, `lib/`, `platformio.ini`, `README.md`, `docs/design_specification.md`, or any file outside `allowed_files`. (If you discover a genuine `ESP_PLATFORM` + `WITH_BLE` + `WITH_OTA` production bug in `modules/` or `lib/`, escalate cleanly to PA rather than editing outside `allowed_files`.)
- **Rule R4 (No Branch/Remote/PR Git Commands):** NEVER run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh` commands.
- **MCP Tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tools (`pio_test`) rather than raw `pio` / `platformio` / `esptool` CLI commands.
- **Newlib-Nano Format Contract:** NEVER use `%zu`, `%llu`, `%ll*`, `%j*`, `%t*`, or `PRI*64` format specifiers; use `%u` + `static_cast<unsigned>(...)`.
- **Secrets Hygiene:** Use only the test-only RSA-2048 PUBLIC key PEM + precomputed signature (matching `test/test_hardware/test_ota/test_ota.cpp`); zero private keys or secrets (`gitleaks` must report 0 findings).

## 3. Technical Specification & Checklist

Create `test/test_hardware/test_ble_ota/test_ble_ota.cpp`:

1. **Header & Includes:**
   - CB Labs Apache-2.0 file header.
   - Include `"sdkconfig.h"` BEFORE checking `CONFIG_*` macros.
   - Include `<Arduino.h>`, `<unity.h>`, `<LittleFS.h>`, `<ArduinoJson.h>`, `<esp_app_desc.h>`, `<esp_heap_caps.h>`, `"AppFoundation.h"`, `"BLEManager/BLEManager.hpp"`, `"MbedTLSSignatureVerifier.hpp"`, `"OTAManifest.hpp"`, and under `#ifdef WITH_OTA`, `"OTAUpdateManager.hpp"`.
2. **Test Fixtures & Boot Setup:**
   - Declare `static Application app;`, `static BLEManager bleManager;`, and under `#ifdef WITH_OTA`, `static OTAUpdateManager otaManager;` at file scope (BSS, avoiding `setup()` stack overflow).
   - Provide a helper `pumpAppTicks(uint32_t ticks, uint32_t delayMs = 20)` calling `app.tick(); delay(delayMs);`, and a helper `waitForBleActive(uint32_t maxTicks = 100)` pumping until `bleManager.getState() == BLEManager::State::Active && bleManager.isAdvertising()`.
   - In `setup()`:
     - `delay(2000);` (USB CDC / serial monitor settle).
     - `app.setAppName("ESP32 BLE OTA Test");`
     - `#ifdef WITH_OTA` `app.registerModule(&otaManager);` `#endif`
     - `app.registerModule(&bleManager);`
     - `FrameworkConfig config;` (`config.otaManifestUrl = "https://example.com/manifest.json";`).
     - Call `g_appBeginOk = app.begin(config);` (which mounts LittleFS `/littlefs` and `/config`, starts `EventBus`, `ConfigManager`, `DataManager`, `WifiManager`, `WebServerManager`, and enters `AppState::Configuring` on unprovisioned bench). Also defensively ensure LittleFS is mounted (`if (LittleFS.totalBytes() == 0) { LittleFS.begin(true, "/littlefs", 10, "storage"); }`).
     - Call `bleManager.begin(app);` and `#ifdef WITH_OTA` `otaManager.begin(app);` `#endif`.
     - Apply `{"enabled": true, "advertiseInConfiguring": true}` in RAM via `JsonDocument` + `bleManager.applyConfig(cfgDoc.as<JsonObject>())` (do NOT persist to LittleFS/NVS so bench configuration stays clean).
3. **Unity Test Cases:**
   - **`test_ble_stack_operational_and_advertising`:**
     - Assert `g_appBeginOk == true` and `LittleFS.totalBytes() > 0`.
     - Assert Kconfig flags (`CONFIG_BT_ENABLED == 1`, `CONFIG_BT_NIMBLE_ENABLED == 1`, `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL == 1`, `CONFIG_ESP_COEX_SW_COEXIST_ENABLE == 1`, `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP == 1`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC == 1`).
     - Call `waitForBleActive()` and assert `bleManager.getState() == BLEManager::State::Active` and `bleManager.isAdvertising() == true`.
     - Verify `esp_app_get_description()->version == BUILD_VERSION` (under `#ifdef BUILD_VERSION`).
     - Log operational DRAM (`free`, `largest_block`, `min_free`) and PSRAM `free` using `%u` + `static_cast<unsigned>(...)`.
   - **`test_ble_active_ota_crypto_manifest_and_littlefs_safety`:**
     - Assert `bleManager.getState() == BLEManager::State::Active` and `bleManager.isAdvertising() == true`.
     - Exercise `MbedTLSSignatureVerifier` (valid signature -> `true`, tampered payload -> `false`, flipped signature bit -> `false`).
     - Exercise heap-allocated `std::unique_ptr<OTAManifest>(new (std::nothrow) OTAManifest{})` v2 parsing (`stable`, `rc`, `size`, `sha256`, `findChannel`, `findAssetForBoard`).
     - Exercise 3 LittleFS write/flush/read-back/remove cycles on real SPI flash (`/ble_ota_hw_test.bin`) while NimBLE is active & advertising, verifying exact round-trip contents and clean removal.
     - Pump `pumpAppTicks(5)` and assert `bleManager.getState() == BLEManager::State::Active` and `bleManager.isAdvertising() == true`.
   - **`test_ble_ota_pause_resume_and_progress_burst` (`#ifdef WITH_OTA`):**
     - Verify `OTAUpdateManager` contracts: `OTAUpdateManager::isValidChannel("stable")`, `isValidChannel("rc")`, `!isValidChannel("invalid")`, `otaManager.checkSecurityVersion()`, `otaManager.setDeferralCheck(...)` (clear back to `nullptr` afterwards), `otaManager.setDefaultAutoCheck(...)`, `otaManager.setDefaultCheckOnBoot(...)`, `otaManager.applyDefaults()`.
     - Note EventBus async payload lifetime rule on target: store `ApplicationEvents::OtaPreparingPayload` and `ApplicationEvents::OtaProgressPayload` in static/persistent ring buffers (size >= 16 for the 16-event progress burst) so pointers remain valid across `esp_event` async delivery!
     - Set `bleManager.setOtaMode(BLEOtaMode::Pause);`.
     - Publish `ApplicationEvents::OTA_PREPARING` (`preparing = true`) + 16-event `ApplicationEvents::OTA_PROGRESS` (`complete = false`) burst via `app.getEventBus().publish(...)`, pump `pumpAppTicks(15, 20)`.
     - Assert `bleManager.getState() == BLEManager::State::Paused`, `bleManager.isAdvertising() == false`, `bleManager.getDroppedEventsCount() == 0`, and `app.getDataManager().isOtaPaused() == true`.
     - Publish `ApplicationEvents::OTA_PREPARING` (`preparing = false`) + `ApplicationEvents::OTA_PROGRESS` (`complete = true, success = false`), pump `pumpAppTicks(15, 20)`.
     - Assert `bleManager.getState() == BLEManager::State::Active`, `bleManager.isAdvertising() == true`, and `app.getDataManager().isOtaPaused() == false`.
     - Verify admin-pause protection: call `bleManager.pause("admin")`, assert `State::Paused` & `!isAdvertising()`, publish `OTA_PROGRESS` (`complete = true, success = false`), pump `pumpAppTicks(10, 20)`, assert `bleManager.getState() == BLEManager::State::Paused`, then call `bleManager.resume()`, pump `pumpAppTicks(10, 20)`, and assert `State::Active` & `isAdvertising() == true`.
   - **`test_ble_ota_full_teardown_reclaims_dram` (`#ifdef WITH_OTA`, MUST run LAST in `setup()`):**
     - Assert `bleManager.getState() == BLEManager::State::Active` and `bleManager.isAdvertising() == true`.
     - Measure `freeDramBefore` (`heap_caps_get_free_size(MALLOC_CAP_INTERNAL)`) and `largestBlockBefore` (`heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)`).
     - Set `bleManager.setOtaMode(BLEOtaMode::FullTeardown);` and `bleManager.setOtaTeardownThresholdBytes(0);`.
     - Publish `ApplicationEvents::OTA_PREPARING` (`preparing = true`) using static/ring payload, pump `app.tick()` + `delay(20)` until `State::Disabled` (up to 30 ticks).
     - Assert `bleManager.getState() == BLEManager::State::Disabled`, `bleManager.isAdvertising() == false`, `bleManager.isOtaBtMemReleased() == true`.
     - Measure `freeDramAfter` and `largestBlockAfter` (and PSRAM free), print exact before/after/reclaimed bytes using `%u` + `static_cast<unsigned>(...)`.
     - Assert `freeDramAfter > freeDramBefore + 20480` (> 20 KB reclaimed).
     - Call `bleManager.resume()` and assert `bleManager.getState() == BLEManager::State::Disabled` (safe no-op, no reboot).
     - Run post-teardown `MbedTLSSignatureVerifier` RSA-2048 verification + LittleFS write/read/remove check.
     - Never emit `OTA_PREPARING(false)` or `OTA_PROGRESS(complete=true, success=false)` afterwards so `UNITY_END()` completes without triggering recovery reboot.
   - **Non-OTA fallback (`#ifndef WITH_OTA`):**
     - Include `test_ble_pause_resume_without_ota` verifying `bleManager.pause("admin")` -> `State::Paused` & `!isAdvertising()` -> `bleManager.resume()` -> `State::Active` & `isAdvertising()` so `esp32s3nano_ble` also exercises pause/resume and passes cleanly (`3/3`).

## 4. Verification & Acceptance Criteria

1. Run `pio_test` on `/dev/cu.usbmodem101`:
   - `esp32s3nano_ble`: `test_hardware/test_ble_ota` (3/3 passed) and `test_hardware/test_ota` (6/6 passed).
   - `esp32s3nano_ble_ota`: `test_hardware/test_ble_ota` (4/4 passed) and `test_hardware/test_ota` (7/7 passed).
2. Run `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py` — must exit 0.
3. Run `gitleaks detect --no-git -s test/test_hardware/test_ble_ota` (or `gitleaks protect`) — 0 leaks.
4. Record exact DRAM/PSRAM before/during/after `FullTeardown` measurements and test output in `## Completion Report`.
5. Update Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`, clean `.memory/` drift (`git checkout -- .memory && git clean -fd .memory`), and run `pa wo verify WO-338.2`.

---

## Completion Report
