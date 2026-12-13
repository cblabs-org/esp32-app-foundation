---
schema_version: 1
wo_id: WO-341.3
pr_id: PR-341
title: OTAUpdateManager maintenance boot driver, 409 Normal-boot upload gate, and
  Web Portal ota.js automation
complexity: architect
status: COMPLETED
allowed_files:
- modules/Application/Application.hpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- modules/OTAUpdateManager/web/ota.js
- include/portal_assets/ota_js.hpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
- test/web/tests/ota.spec.ts
- test/web/server.js
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/
- modules/DataManager/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/ && python3 scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 1bdeff75c68879e11156aeeba03d6525cef9fc74eca54a3938bb768c2d393c34
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_fa33f4a7346e
  commit_sha: 4388e8ca7745c8263dfedaa73227befa21b0a7d0
  files_modified:
  - modules/Application/Application.hpp
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/OTAUpdateManager/web/ota.js
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  - test/web/server.js
  - test/web/tests/ota.spec.ts
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/ && python3 scripts/run_web_tests.py: [web-tests] All
    web tests passed (104 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.3 — OTAUpdateManager maintenance boot driver, 409 Normal-boot upload gate, and Web Portal ota.js automation

## 1. Role & Objective

You are executing `WO-341.3` on branch `feat/pr-341-ota-maintenance-boot` for `PR-341`. Following `WO-341.2` (which removed all `OTA_PREPARING` listeners), your objective is to implement the unified Dedicated OTA Maintenance Boot driver in `OTAUpdateManager`, remove `ApplicationEvents::OTA_PREPARING`, update `modules/OTAUpdateManager/web/ota.js` + `include/portal_assets/ota_js.hpp`, and update both native C++ and Playwright web tests.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above plus Part II (`status`, `completion`, `## Completion Report`) of this `WORKORDER.md`.
- **Single Universal OTA Flashing Path:** Normal boot (`BootMode::Normal`) MUST NEVER erase or write OTA flash partitions (`performUpdate()` and `POST /api/ota/upload` must NOT call `Update.begin()` or `OTADownloadEngine::downloadAndFlash()` in `BootMode::Normal`).
- **Portal JS Asset Regeneration:** After editing `modules/OTAUpdateManager/web/ota.js`, run `python3 scripts/portalBuilder.py` so `include/portal_assets/ota_js.hpp` stays byte-for-byte synced with `ota.js`.
- **Newlib-Nano:** Strictly zero `%zu`, `%llu`, or `PRI*64` (`%u` + `static_cast<unsigned>(...)`).
- **GRAVE-05:** Never store `std::function` members.
- **No Unaudited Web Test Skips:** `python3 scripts/run_web_tests.py` runs `node --test ble_lifecycle.test.js` + Playwright suite and must pass cleanly.

## 3. Technical Specification & Checklist

### 3.1 Remove `ApplicationEvents::OTA_PREPARING` (`modules/Application/Application.hpp`)
1. Remove `OTA_PREPARING`, `OtaPreparingPayload`, and its `#else` `OTA_PREPARING_requires_WITH_OTA` / `OtaPreparingPayload_requires_WITH_OTA` sentinels from `modules/Application/Application.hpp` (lines ~123-143). Keep `OTA_PROGRESS` and `OtaProgressPayload`.

### 3.2 `OTAUpdateManager` Lifecycle Split (`modules/OTAUpdateManager/OTAUpdateManager.hpp` & `.cpp`)
1. **Remove `publishPreparing_()` and `OTA_PREPARING` infrastructure:**
   - Remove `struct OTAPreparingEvent` from `modules/OTAUpdateManager/OTAUpdateManager.hpp:134`, `OTA_PREPARING_RING_SIZE`, `_preparingRing`, `_preparingRingHead`, `_otaPreparingActive`, `publishPreparing_()`, the two `static_assert`s on `ApplicationEvents::OtaPreparingPayload` (`OTAUpdateManager.cpp:89-92`), and any settle `delay(...)` added for runtime teardown.
2. **Consume Cross-Reboot Outcome in `OTAUpdateManager::begin()` (Normal Boot):**
   - Include `"OtaBootState.hpp"` and store/query `OtaBootState::latchEarly()`.
   - In `BootMode::Normal`: call `OtaBootState::consumeResult(...)`. If a non-`None` failure result (`Failed`, `WifiTimeout`, `UploadTimeout`) is returned, store its message in a member char buffer `_lastBootErrorMsg[80]` (stable storage for `_lastOtaError.store(...)`), set `_state.store(OTAState::Error)`, and log it.
   - In `BootMode::OtaMaintenance`: record maintenance mode entry via `AUDIT_SYNC` (if `WITH_AUDIT`) and initialize `_maintBootEnteredMs = millis()`.
3. **`markAppValid()` Safety Invariant:**
   - In `OTAUpdateManager::markAppValid()`: if `OtaBootState::latchEarly().isOtaMaintenance()`, log and **return immediately without calling `esp_ota_mark_app_valid_cancel_rollback()` or `_configManager->getManifest().snapshotActiveToGolden()`**. Firmware blessing only ever occurs in `BootMode::Normal`.
4. **Normal-Boot Pull-OTA Handoff (`performUpdate()`, auto-check in `tick()`, MCP `ota_trigger_update`, REST `install`/`checkGithub`):**
   - `checkForUpdate()` remains read-only (~2 KB manifest + sig) in `BootMode::Normal`.
   - Look closely at `OTAUpdateManager::tick()` (`checkOnBoot` / daily `checkHour`), `performUpdate()`, MCP `ota_trigger_update`, and REST `install` / `checkGithub`:
     - In `BootMode::Normal`, NEVER call `OTADownloadEngine` / `Update.begin()` or erase flash!
     - When `performUpdateTask()` runs in `BootMode::Normal` (for `tick()` auto-check, uncached `checkGithub`, `install`, or MCP trigger): execute **manifest-check-only** (Steps 1–4: fetch & verify manifest, check channel/version & `_deferralCheck`). If NO update is available or vetoed by `_deferralCheck`, return cleanly to `OTAState::Idle` (**zero reboot**). If a newer valid update IS confirmed and `!_deferralCheck`, arm `OtaBootState::armPullUpdate(channelBuf, resolved.channelVersion)`, wait ~150 ms on ESP_PLATFORM if needed, and call `esp_restart()`!
     - If REST `POST /api/ota` `{"action":"install"}` is called when `_availableUpdate.updateAvailable` is already cached `true` (after `POST /api/ota/check`), arm `OtaBootState::armPullUpdate(...)` directly, send HTTP `202` `{"status":"rebooting_for_ota"}`, flush ~150 ms on ESP_PLATFORM, and call `esp_restart()`.
5. **New `POST /api/ota` `{"action": "prepareUpload"}` & Normal-Boot `409` Guard on `/api/ota/upload`:**
   - Add `{"action": "prepareUpload"}`:
     - Check if busy (`_uploadInProgress.load()` or `_state != Idle && _state != Error`) or if `_deferralCheck` vetoes (`409`).
     - If already in `BootMode::OtaMaintenance` (`UploadWindow`), refresh `_maintBootEnteredMs = millis()` and return HTTP `200` `{"status":"ready","otaMaintenanceMode":true}`.
     - Otherwise, copy active session token via `_authManager->copySessionToken(sessionTok)` (storing narrow `AuthManager* _authManager = nullptr;` wired from `&app.getAuthManager()` inside `begin(app)` per ADR-39), call `OtaBootState::armUploadWindow(sessionTok, hasToken)`, reply HTTP `202` `{"status":"rebooting_for_upload","timeoutSec":120}`, flush briefly on `ESP_PLATFORM` (~150 ms), and call `esp_restart()`.
   - **Normal-Boot `409` Guard Ordering:** At the **very top** of BOTH `handleSignedUpload()` (before resetting `_uploadAborted` at `index == 0`) and `finaliseSignedUpload()` (before checking `_uploadConflict` / `_uploadAborted` / `_uploadBinSize`), check `!OtaBootState::latchEarly().isOtaMaintenance()`:
     - In `handleSignedUpload()`: drain incoming chunk safely (`return ESP_OK;`) without modifying `_state` or calling `Update.begin()`.
     - In `finaliseSignedUpload()`: immediately send `HTTP 409` JSON `{"status":"error","code":"ota_boot_required","msg":"Call POST /api/ota {\"action\":\"prepareUpload\"} first"}` and `return ESP_OK;`.
6. **Maintenance-Boot Execution (`BootMode::OtaMaintenance`):**
   - Default timeouts:
     - `static constexpr uint32_t OTA_MAINT_WIFI_TIMEOUT_MS = 45000;` (45 s Wi-Fi STA association deadline in `PullUpdate` boot)
     - `static constexpr uint32_t OTA_MAINT_UPLOAD_WINDOW_MS = 120000;` (120 s idle deadline in `UploadWindow` boot; refreshed by incoming upload chunks while upload is active)
   - **`PullUpdate` intent in `tick()` & `performUpdate()`:**
     - Wait until `WiFi.status() == WL_CONNECTED` (or `currentMillis - _maintBootEnteredMs >= OTA_MAINT_WIFI_TIMEOUT_MS`).
     - On 45 s Wi-Fi timeout: write `OtaBootState::writeResult(OtaBootOutcome::WifiTimeout, -1, "OTA boot: Wi-Fi connection timed out")`, `AUDIT_SYNC` (if enabled), delay ~150 ms on ESP_PLATFORM, and call `esp_restart()` (reboots cleanly back into `BootMode::Normal`).
     - Once Wi-Fi is connected, launch `performUpdate()` (ignore `_silentCheck` in `OtaMaintenance`!). If `performUpdate()` fails to launch OR **ANY** early-return / failure / no-update path in `performUpdateTask()` runs in `OtaMaintenance` (including URL missing, updates disabled, manifest failure, no update needed, deferral, alloc failure, signature failure, `downloadAndFlash` failure), ALWAYS write `OtaBootState::writeResult(OtaBootOutcome::Failed, ..., errMsg)`, `AUDIT_SYNC`, delay ~150 ms, and call `esp_restart()` back to `BootMode::Normal` so the device is NEVER stranded in maintenance boot!
   - **`UploadWindow` intent in `tick()` & `handleSignedUpload()` / `finaliseSignedUpload()`:**
     - Track `_maintBootEnteredMs` (reset on `UploadWindow` start and while `_uploadInProgress` is receiving chunks).
     - If idle (`!_uploadInProgress`) for `>= OTA_MAINT_UPLOAD_WINDOW_MS` (120 s): write `OtaBootState::writeResult(OtaBootOutcome::UploadTimeout, 0, "OTA upload window expired without upload")`, `AUDIT_SYNC`, delay ~150 ms, and call `esp_restart()` -> `BootMode::Normal`.
     - When `handleSignedUpload()` starts firmware chunk (`index == 0`) in `BootMode::OtaMaintenance`, snapshot `ConfigManifest::snapshotActiveToPrevious()` + `save()` before `Update.begin()` (preserved on success too).
     - When `finaliseSignedUpload()` fails verification or upload fails/stalls (30 s chunk stall): send appropriate HTTP error response, wait briefly for TCP TX flush (~200 ms), write `OtaBootState::writeResult(OtaBootOutcome::Failed, ..., errMsg)`, `AUDIT_SYNC`, and call `esp_restart()` -> `BootMode::Normal`.
     - When `finaliseSignedUpload()` succeeds: existing flow (`Update.end(true)`, `AUDIT_SYNC`, HTTP 200, 500 ms flush, `esp_restart()` into new partition in `BootMode::Normal`).
7. **`GET /api/ota` (`serializeStatus()`):**
   - Add JSON fields:
     - `"otaMaintenanceMode": <bool>`
     - `"otaBootIntent": "none" | "pull" | "upload"`
     - `"uploadWindowRemainingSec": <uint32_t>` (when in `UploadWindow` maintenance boot; `0` otherwise)

### 3.3 Web Portal UI & Assets (`modules/OTAUpdateManager/web/ota.js`, `include/portal_assets/ota_js.hpp`)
1. Update `modules/OTAUpdateManager/web/ota.js` manual upload click handler (`#btn-ota-upload`):
   - Call `POST /api/ota` with `{"action": "prepareUpload"}` (via `window.apiFetch` so auth/JWT headers are attached cleanly).
   - If device is not yet in `otaMaintenanceMode` (`202` `"rebooting_for_upload"` or `200` already in maintenance):
     - Show progress status `"Restarting into OTA maintenance mode..."`.
     - Poll `GET /api/ota` every `1000 ms` (up to e.g. `30 s`, tolerating transient connection refused/network errors while ESP32 reboots) until `otaMaintenanceMode === true` (and `otaBootIntent === 'upload'`).
   - Once ready (or immediately if already in maintenance mode), submit the `FormData` `.sig` + `.bin` upload via `POST /api/ota/upload` XHR with `0% -> 100%` progress and completion/error handling! Notice that on upload failure inside `UploadWindow`, the device reboots back to `BootMode::Normal` and surfaces the error on `GET /api/ota`, so `ota.js` should display the HTTP error cleanly and allow UI status refresh without assuming `UploadWindow` remains active after failure.
   - Also surface `lastError` clearly from `GET /api/ota` (which now reflects cross-reboot `OtaBootResult` failures cleanly).
2. Run `python3 scripts/portalBuilder.py` to regenerate `include/portal_assets/ota_js.hpp`.

### 3.4 Unit & Web Tests (`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`, `test/web/server.js`, `test/web/tests/ota.spec.ts`)
1. Update `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:
   - Add `OtaBootState::resetForTesting()` + `stub_reset_esp_restart_count()` cleanup in fixture `SetUp()`/`TearDown()`.
   - Update ALL ~10 existing `handleSignedUpload()` / `finaliseSignedUpload()` unit tests to explicitly arm `OtaBootState::armUploadWindow()` + `stub_set_reset_reason(ESP_RST_SW)` + `OtaBootState::latchEarly()` before uploading (and update `PerformUpdate_AfterBegin_TransitionsToChecking` around L90 to match Normal-boot manifest-check behavior).
   - Replace tests checking `ApplicationEvents::OTA_PREPARING` with tests covering the new boot-mode flow.
   - Add GoogleTests for:
     - Normal boot `POST /api/ota/upload` (`handleSignedUpload` + `finaliseSignedUpload`) returns `HTTP 409` (`ota_boot_required`) without calling `Update.begin()`.
     - `prepareUpload` action arms `OtaBootRequest(UploadWindow)` (carrying session token if active) and triggers `esp_restart()` (`stub_esp_restart_count()`).
     - Pull-OTA trigger in Normal boot checks deferral and triggers reboot only if update available (`performUpdate` manifest check + REST cached `install` 202 -> `esp_restart()`).
     - Maintenance boot (`ESP_RST_SW` + `armUploadWindow()` / `armPullUpdate()`): `markAppValid()` is suppressed (neither blesses nor calls `snapshotActiveToGolden()`), `GET /api/ota` reports `otaMaintenanceMode: true` and `uploadWindowRemainingSec`, signed upload executes in maintenance boot, 45 s Wi-Fi timeout writes `WifiTimeout` `OtaBootResult` + reboots, 120 s upload timeout writes `UploadTimeout` `OtaBootResult` + reboots, and `PullUpdate` errors write `Failed` `OtaBootResult` + reboot.
     - Normal boot `begin()` consumes `OtaBootResult` into `OTAState::Error` and `getLastOtaError()`.
2. Update `test/web/server.js` (mock `/api/ota` `prepareUpload` action and `otaMaintenanceMode` state) and `test/web/tests/ota.spec.ts` to cover the new `prepareUpload` -> poll -> `/api/ota/upload` flow.

## 4. Verification Before `pa_wo_verify`

1. Run `pio_test` (`environment: "native"`, filters: `test_unit/test_otaUpdateManager`, `test_unit/test_otaBootState`, `test_unit/test_application`, `test_unit/test_bleManager`, `test_unit/test_dataManager`) and confirm all pass.
2. Run `pio_build` (`environment: "esp32s3nano_ble_ota"`) via MCP tool to verify compilation succeeds cleanly.
3. Run `pa_wo_verify` (`wo_id: "WO-341.3"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->

Implemented `WO-341.3` within the Strict Boundary Box (`pio-antigravity_pio` and `pa-daemon_pa` MCP tools are not enabled in this subagent session; YAML frontmatter left at `status: PENDING` / `completion: null` for PA verification and `pa_wo_verify`):

- **Removed `OTA_PREPARING` (`modules/Application/Application.hpp`, `modules/OTAUpdateManager/OTAUpdateManager.{hpp,cpp}`):** Removed `ApplicationEvents::OTA_PREPARING`, `OtaPreparingPayload`, `#else` sentinels, `OTAPreparingEvent`, `OTA_PREPARING_RING_SIZE`, `_preparingRing`, `_otaPreparingActive`, `publishPreparing_()`, and the `delay(150)` teardown settle.
- **OTA Maintenance Boot Lifecycle (`modules/OTAUpdateManager/OTAUpdateManager.{hpp,cpp}`):**
  - `begin()` wires `_authManager`, latches `OtaBootState::latchEarly()`, audits maintenance entry (`PullUpdate`/`UploadWindow`), and in `BootMode::Normal` consumes `OtaBootState::consumeResult()` into `_lastBootErrorMsg`, `_lastOtaError`, and `OTAState::Error`.
  - `markAppValid()` returns immediately in `BootMode::OtaMaintenance` without blessing firmware or snapshotting Golden config.
  - `performUpdateTask()` runs manifest-check-only in `BootMode::Normal` (arming `OtaBootState::armPullUpdate()` + `esp_restart()` only when an update is confirmed and not deferred); in `BootMode::OtaMaintenance`, ignores `_silentCheck`, downloads/verifies/flashes, and routes all failure/no-update/deferral paths through `failMaintenanceBoot_()` (`OtaBootState::writeResult()` + `AUDIT_SYNC` + `esp_restart()`).
  - `tick()` enforces `OTA_MAINT_WIFI_TIMEOUT_MS` (45 s `WifiTimeout`) for `PullUpdate`, `OTA_MAINT_UPLOAD_WINDOW_MS` (120 s `UploadTimeout`) for idle `UploadWindow`, and `OtaBootOutcome::Failed` + `esp_restart()` on 30 s upload chunk stall in maintenance boot.
  - REST `/api/ota`: cached `install` in Normal boot arms `PullUpdate` and returns `202 {"status":"rebooting_for_ota"}` + `esp_restart()`; new `prepareUpload` action checks busy/`_deferralCheck` (`409`), returns `200` if already in `UploadWindow`, or arms `UploadWindow` with `AuthManager::copySessionToken()` and returns `202 {"status":"rebooting_for_upload","timeoutSec":120}` + `esp_restart()`; `GET /api/ota` and `POST /api/ota status` expose `otaMaintenanceMode`, `otaBootIntent`, and `uploadWindowRemainingSec` (plus `lastError` on `GET /api/ota`).
  - `/api/ota/upload` (`handleSignedUpload()` + `finaliseSignedUpload()`): fails closed with `HTTP 409` (`code: "ota_boot_required"`) at the top in `BootMode::Normal`, snapshots `ConfigManifest` `Active -> Previous` at `index == 0` before `Update.begin()`, and persists `OtaBootOutcome::Failed` + `esp_restart()` on upload failures in maintenance boot.
- **Web Portal & Assets (`modules/OTAUpdateManager/web/ota.js`, `include/portal_assets/ota_js.hpp`):** Updated `#btn-ota-upload` to call `POST /api/ota {"action":"prepareUpload"}`, poll `GET /api/ota` every 1000 ms (tolerating transient reboot errors up to 30 s) until `otaMaintenanceMode === true && otaBootIntent === 'upload'`, and then submit the `POST /api/ota/upload` XHR; regenerated `include/portal_assets/ota_js.hpp` via `python3 scripts/portalBuilder.py`.
- **Unit & Web Tests (`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`, `test/web/server.js`, `test/web/tests/ota.spec.ts`):** Updated upload tests for `UploadWindow`, replaced `OTA_PREPARING` tests with Normal-boot `409` gate, `prepareUpload` session continuity/deferral, Pull-OTA handoff, `markAppValid()` suppression, 45 s Wi-Fi / 120 s upload timeouts, and `OtaBootResult` consumption tests; updated web mock server and Playwright tests.
- **Checks run after final edit:**
  - `python3 scripts/check_newlib_printf.py`: exit 0 (`0 violations`)
  - `python3 scripts/lint_includes.py`: exit 0
  - `pytest scripts/tests/`: exit 0 (`226 passed`)
  - `python3 scripts/run_web_tests.py`: exit 0 (`104 passed`, including `node --test ble_lifecycle.test.js` + Playwright suite)
  - Pending PA execution: `pio_test` (`native`), `pio_build` (`esp32s3nano_ble_ota`), and `pa_wo_verify` (`WO-341.3`).
