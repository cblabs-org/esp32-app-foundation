---
schema_version: 1
wo_id: WO-341.2
pr_id: PR-341
title: Early BT DRAM release and removal of runtime BLE/DataManager OTA teardown
complexity: architect
status: COMPLETED
allowed_files:
- modules/BLEManager/BLETypes.hpp
- modules/BLEManager/BLEStack.hpp
- modules/BLEManager/BLEStack.cpp
- modules/BLEManager/BLEManager.hpp
- modules/BLEManager/BLEManager.cpp
- modules/BLEManager/BLESerialization.cpp
- modules/BLEManager/library.json
- modules/DataManager/DataManager.hpp
- modules/DataManager/DataManager.cpp
- modules/DataManager/library.json
- test/test_unit/test_bleManager/test_bleManager.cpp
- test/test_unit/test_dataManager/test_main.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/OTAUpdateManager/
- modules/Application/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: 821199f9a3f3229e7d50de12f51a2169d7504f64c0bd49ca1fd8b4dc1313c4b6
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_2ff3e52fa4b0
  commit_sha: d79b5d2477d53be5107d4e24ba4cd291ae2cb842
  files_modified:
  - modules/BLEManager/BLEManager.cpp
  - modules/BLEManager/BLEManager.hpp
  - modules/BLEManager/BLESerialization.cpp
  - modules/BLEManager/BLEStack.cpp
  - modules/BLEManager/BLEStack.hpp
  - modules/BLEManager/BLETypes.hpp
  - modules/BLEManager/library.json
  - modules/DataManager/DataManager.cpp
  - modules/DataManager/DataManager.hpp
  - modules/DataManager/library.json
  - test/test_unit/test_bleManager/test_bleManager.cpp
  - test/test_unit/test_dataManager/test_main.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/: ============================= 226 passed in 1.86s =============================='
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.2 — Early BT DRAM release and removal of runtime BLE/DataManager OTA teardown

## 1. Role & Objective

You are executing `WO-341.2` on branch `feat/pr-341-ota-maintenance-boot` for `PR-341`. Following `WO-341.1`, your objective is to:
1. Wire `extern "C" bool bleInUse(void)` in `BLEStack.cpp` to `OtaBootState::latchEarly().isOtaMaintenance()` so BT controller DRAM is released pre-`setup()` during `BootMode::OtaMaintenance` and never touched at runtime.
2. Delete all runtime BLE OTA teardown machinery (`BLEOtaMode`, runtime `BLEStack::deinit()` / `NimBLEDevice::deinit()` / `esp_bt_mem_release()` OTA calls, and `BLEManager` / `DataManager` `OTA_PREPARING` subscriptions) and add `"OtaBootState": "*"` to `BLEManager/library.json` and `DataManager/library.json` if required by PlatformIO LDF.
3. Implement `#340` normal-runtime central-client hygiene (not yet on `main`): `setConnectTimeout(5000)`, `setConnectRetries(0)`, `_abortCentralOps` + `_activeCentralConnHandle`, thread-safe `abortActiveCentralOps()` for `forget()` / `pause()`, plus initialized guards in `BLEStack::getOwnAddress()` / `BLESerialization.cpp`.
4. Update `test/test_unit/test_bleManager/test_bleManager.cpp` and `test/test_unit/test_dataManager/test_main.cpp`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above plus Part II (`status`, `completion`, `## Completion Report`) of this `WORKORDER.md`.
- **Do NOT touch `modules/Application/` or `modules/OTAUpdateManager/`:** `WO-341.3` removes `OTA_PREPARING` from `Application.hpp` and `OTAUpdateManager`. Notice in `BLEManager.cpp`'s `#ifdef UNIT_TEST` mock `Application` class, keep it minimal and compatible.
- **Newlib-Nano:** Strictly zero `%zu`, `%llu`, or `PRI*64`.
- **GRAVE-05:** Never store `std::function` members.
- **Backwards Config Compatibility:** `BLEManager::applyConfig()` MUST silently ignore legacy `"otaMode"` and `"otaTeardownThresholdBytes"` keys in existing `/mod/ble.json` files (do not fail parsing or error on them), and remove those keys from `serializeConfig()`.
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** Use `pio_test` (`native`) and `pio_build` via MCP tools — never raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 `BLEStack` (`modules/BLEManager/BLEStack.hpp` & `.cpp`)
1. Include `"OtaBootState.hpp"` in `BLEStack.cpp` and update `bleInUse()`:
   ```cpp
   extern "C" bool bleInUse(void) {
       return !OtaBootState::latchEarly().isOtaMaintenance();
   }
   ```
2. Retain `BLEStack::init()` fail-closed guard (`if (btMemReleased(BT_MODE_BLE)) return false;`), and keep `BLEStack::getOwnAddress()` returning `false` if `!_initialized.load(...)`.
3. Implement normal-runtime central-client connect timeout hygiene (`#340` fix — not yet on `main`):
   - Add `std::atomic<bool> _abortCentralOps{false};` and `std::atomic<uint16_t> _activeCentralConnHandle{0xFFFF};` in `BLEStack.hpp` (plus `void abortActiveCentralOps();` and `void clearCentralAbort();` and native stubs).
   - In `executeCentralConnect()`: add `pClient->setConnectTimeout(5000); pClient->setConnectRetries(0);`, track `_activeCentralConnHandle` around connect/subscribe/secureConnection, and check `_abortCentralOps` before/during connect and `secureConnection()`.
   - Implement `abortActiveCentralOps()` using thread-safe NimBLE C GAP APIs (`ble_gap_conn_cancel()`, `ble_gap_disc_cancel()`, `ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM)`), invoked by `pause()` / `forget()` so `ble_worker` never stalls 90 s on an unreachable central peer during normal runtime (`resume()` calls `clearCentralAbort()`).
   - Check `BLEStack::deinit()`: no runtime OTA teardown calls exist anywhere (only `~BLEStack()` calls `deinit()` if ever destroyed). As defensive hygiene inside `BLEStack::deinit()`, detach server callbacks (`_server->advertiseOnDisconnect(false); _server->setCallbacks(nullptr, false);`) *before* `NimBLEDevice::deinit(true)` and clear `s_serverCallbacks`, `s_clients`, `s_hostQueue` *after* `NimBLEDevice::deinit(true)` returns.

### 3.2 `BLETypes` & `BLESerialization` (`modules/BLEManager/BLETypes.hpp`, `BLESerialization.cpp`)
1. Remove `enum class BLEOtaMode : uint8_t` from `BLETypes.hpp`.
2. In `BLESerialization.cpp`, guard `NimBLEDevice::getAddress()` / own-address queries cleanly via `mgr.getStack().isInitialized()` (or `!mgr.isOtaBtMemReleased()` replaced with `mgr.getStack().isInitialized()`), returning `00:00:00:00:00:00` when stack is not initialized (`Idle` / `Disabled` in `OtaMaintenance` boot).

### 3.3 `BLEManager` (`modules/BLEManager/BLEManager.hpp` & `.cpp`)
1. Remove from `BLEConfig` & `BLEManager`: `otaMode`, `otaTeardownThresholdBytes`, `setOtaMode()`, `setOtaTeardownThresholdBytes()`, `isOtaBtMemReleased()`, `wasOtaRecoveryRebootTriggered()`, `_otaTeardownRequested` / `_otaBtMemReleased` / `_otaPaused`, `performOtaFullTeardown_()`, `triggerOtaRecoveryReboot_()`, and `handleOtaPreparing*` / `handleOtaProgress*` (`_pendingOtaPreparing` / `_pendingOtaEvent`). Note: on `main`, `performOtaFullTeardown_()` currently runs synchronously from `BLEManager::tick()` (no `WorkerCommand::Type::Teardown` exists on `main`) — delete it completely.
2. Remove `ApplicationEvents::OTA_PREPARING` and `ApplicationEvents::OTA_PROGRESS` event subscriptions (`_onOtaPreparing`, `_onOtaProgress`) from `BLEManager::begin()` and `BLEManager.hpp`.
3. In `BLEManager::begin(Application& app)`:
   - If `OtaBootState::latchEarly().isOtaMaintenance()`:
     - Set `_state = State::Disabled;`, log `ESP_LOGI(TAG, "OTA Maintenance Boot: BLE disabled (BT controller memory released)");`, do NOT spawn `ble_worker`, do NOT register DIS or subscribe to OTA events, store `_app = &app; _eventBus = &app.getEventBus(); _locked = true; return;`.
4. Ensure `BLEManager::tick()` does not transition from `Disabled -> Idle -> Starting` when `OtaBootState::latchEarly().isOtaMaintenance()` is true (State stays `Disabled`, and `registerPreconditions` already reports `Unavailable` when `State::Disabled`).
5. In `BLEManager::pause("ota")` (used if paused manually in normal runtime) and `BLEManager::forget()`, keep non-blocking cancellation (`_stack.abortActiveCentralOps()` where appropriate) while `BLEManager::resume()` restores `_state` cleanly (`_stack` remains initialized throughout normal boot).
6. In `applyConfig()` / `serializeConfig()`: silently ignore legacy `"otaMode"` / `"otaTeardownThresholdBytes"` on load; omit them on serialize.

### 3.4 `DataManager` (`modules/DataManager/DataManager.hpp` & `.cpp`)
1. Include `"OtaBootState.hpp"` in `modules/DataManager/DataManager.cpp` ONLY to skip `DataManager::begin()` during `OtaMaintenance` boot (`if (OtaBootState::latchEarly().isOtaMaintenance()) { ESP_LOGI(TAG, "OTA Maintenance Boot: DataManager skipped"); return; }`), and remove all runtime OTA pause machinery (`_onOtaPreparing`, `_otaPaused`, `isOtaPaused()`, `releaseIdleClients_()`, and `EventBus` subscriptions to `ApplicationEvents::OTA_PREPARING`), keeping `processNext()` / `drainJobs()` clean.

### 3.5 Unit Tests (`test/test_unit/test_bleManager/test_bleManager.cpp` & `test/test_unit/test_dataManager/test_main.cpp`)
1. Update `test_bleManager.cpp` (and clean `BLEManager.cpp`'s `#ifdef UNIT_TEST` mock `ApplicationEvents` if unused):
   - Remove obsolete tests that depended on runtime OTA pause/teardown: `TEST(BLEManagerTest, OtaProgressHandlingFallback)`, `TEST(BLEManagerTest, OtaFailureDoesNotResumeAdminPause)` (around L319-383, which call `handleOtaProgressForTesting()`), and all `BLEManagerOtaTest` tests asserting `BLEOtaMode::FullTeardown`, `isOtaBtMemReleased()`, `wasOtaRecoveryRebootTriggered()`, `handleOtaPreparingForTesting()`, or `handleOtaProgressForTesting()`.
   - Add tests verifying:
     - `BLEManager::begin()` in `BootMode::OtaMaintenance` (`OtaBootState::armUploadWindow()` + `ESP_RST_SW` + `OtaBootState::latchEarly()`) leaves `BLEManager` in `State::Disabled` across `tick()` and does not initialize `BLEStack` or spawn `ble_worker`.
     - Legacy `"otaMode": "full_teardown"` and `"otaTeardownThresholdBytes": 0` in `applyConfig()` JSON are safely ignored and not re-emitted in `serializeConfig()`.
2. Update `test_dataManager/test_main.cpp`:
   - Replace obsolete `OTA_PREPARING` pause/resume tests with tests verifying `DataManager::begin()` cleanly skips startup in `BootMode::OtaMaintenance` (and cleans up `OtaBootState::resetForTesting()` in `TearDown()`).

## 4. Verification Before `pa_wo_verify`

1. Run `pio_test` (`environment: "native"`, test filters: `test_unit/test_bleManager`, `test_unit/test_dataManager`, `test_unit/test_otaBootState`, `test_unit/test_application`) and confirm all pass.
2. Run `pio_build` (`environment: "esp32s3nano_ble"`) via MCP tool to confirm real NimBLE / ESP32-S3 BLE compilation succeeds cleanly.
3. Run `pa_wo_verify` (`wo_id: "WO-341.2"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->

### Implementation Summary (pa-engineer, pending PA PlatformIO & receipt verification)
- **`BLEStack` (`modules/BLEManager/BLEStack.hpp`, `modules/BLEManager/BLEStack.cpp`):**
  - Included `"OtaBootState.hpp"` and wired `extern "C" bool bleInUse(void)` to `!OtaBootState::latchEarly().isOtaMaintenance()`.
  - Converted `_initialized` to `std::atomic<bool>`, kept `btMemReleased(BT_MODE_BLE)` and `!_initialized.load(...)` guards in `init()` and `getOwnAddress()` (including native stubs).
  - Implemented `#340` Central-client connect hygiene: `_abortCentralOps`, `_activeCentralConnHandle`, `abortActiveCentralOps()` (using `ble_gap_conn_cancel()`, `ble_gap_disc_cancel()`, `ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM)`), `clearCentralAbort()`, `setConnectTimeout(5000)`, `setConnectRetries(0)`, and `_abortCentralOps` checks in `executeCentralConnect()`.
  - Hardened `BLEStack::deinit()` to detach server callbacks (`advertiseOnDisconnect(false)`, `setCallbacks(nullptr, false)`) before `NimBLEDevice::deinit(true)` and clear `s_serverCallbacks`, `s_clients`, and `s_hostQueue` afterwards.
- **`BLETypes`, `BLESerialization`, & `BLEManager` (`modules/BLEManager/BLETypes.hpp`, `BLESerialization.cpp`, `BLEManager.hpp`, `BLEManager.cpp`, `library.json`):**
  - Removed `BLEOtaMode`, `otaMode`, `otaTeardownThresholdBytes`, `setOtaMode()`, `setOtaTeardownThresholdBytes()`, `isOtaBtMemReleased()`, `wasOtaRecoveryRebootTriggered()`, `performOtaFullTeardown_()`, `triggerOtaRecoveryReboot_()`, `WorkerCommand::Type::Shutdown`, and `OTA_PREPARING`/`OTA_PROGRESS` subscriptions and handlers.
  - Added `BLEManager::getStack()` and guarded `NimBLEDevice::getAddress()` in `BLESerialization.cpp` with `mgr.getStack().isInitialized()`.
  - Updated `BLEManager::begin()` and `BLEManager::tick()` to keep BLE in `State::Disabled` without spawning `ble_worker`, registering DIS, or initializing `BLEStack` when `OtaBootState::latchEarly().isOtaMaintenance()` is true.
  - Wired `pause()` and `forget()` to `_stack.abortActiveCentralOps()` (and `resume()` / non-paused `Forget` completion on `ble_worker` to `clearCentralAbort()`).
  - Silently ignored legacy `"otaMode"` and `"otaTeardownThresholdBytes"` keys in `applyConfig()` and omitted them from `serializeConfig()`.
  - Added `"OtaBootState": "*"` to `modules/BLEManager/library.json`.
- **`DataManager` (`modules/DataManager/DataManager.hpp`, `DataManager.cpp`, `library.json`):**
  - Added `"OtaBootState": "*"` to `modules/DataManager/library.json`, included `"OtaBootState.hpp"` in `DataManager.cpp`, and guarded `DataManager::begin()` to skip initialization in `BootMode::OtaMaintenance`.
  - Removed `_onOtaPreparing`, `_otaPaused`, `isOtaPaused()`, `setOtaPausedForTesting()`, `releaseIdleClients_()`, and `ApplicationEvents::OTA_PREPARING` subscriptions.
- **Unit Tests (`test/test_unit/test_bleManager/test_bleManager.cpp`, `test/test_unit/test_dataManager/test_main.cpp`):**
  - Removed obsolete `BLEOtaMode::FullTeardown` and `OTA_PREPARING` tests and added tests for `OtaMaintenance` boot skipping/disabling (`BLEManager::begin()`, `tick()`, `DataManager::begin()`) and legacy config key ignoring.
- **Checks Executed:** `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && pytest scripts/tests/` passed (`check_newlib_printf: OK`, `lint_includes: OK`, `226 passed` in `pytest`). `pio_test`, `pio_build`, and `pa_wo_verify` were not available in this subagent session and remain for the Principal Architect to execute.
