---
schema_version: 1
wo_id: WO-341.6
pr_id: PR-341
title: Restart peripheral advertising after DeviceForgotten preemption and yield CPU
  1 in test_ble_ota loop()
complexity: standard
status: COMPLETED
allowed_files:
- modules/BLEManager/BLEManager.cpp
- test/test_unit/test_bleManager/test_bleManagerCentral.cpp
- test/test_hardware/test_ble_ota/test_ble_ota.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/OTAUpdateManager/
- modules/DataManager/
- modules/Application/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: 0c4adb195c0ec9a08ade1eae16bda428e6f5b68079f96130f143cbfbba756975
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_9dd206392d85
  commit_sha: 62876b3a2095c3419371cc7a09030f718d2dfa4d
  files_modified:
  - modules/BLEManager/BLEManager.cpp
  - test/test_hardware/test_ble_ota/test_ble_ota.cpp
  - test/test_unit/test_bleManager/test_bleManagerCentral.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/: ============================= 226 passed in 1.66s =============================='
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.6 — Restart peripheral advertising after DeviceForgotten preemption and yield CPU 1 in test_ble_ota loop()

## 1. Role & Objective

You are executing `WO-341.6` (depends on `WO-341.5`) on branch `pr-341-ota-maintenance-boot/wo6-forget-adv-and-hw-test-fix` for `PR-341`. Your objective is to:
1. Restart peripheral advertising in `BLEManager::dispatchQueueEvents()` under `case BLEQueueMessage::Type::DeviceForgotten:` when active and below connection cap, recovering from ESP-IDF 5.5 NimBLE's `ble_gap_unpair()` -> `ble_gap_preempt()` -> `ble_gap_adv_stop_no_lock()` preemption (`BLE_HS_EPREEMPTED`).
2. Add two unit tests in `test/test_unit/test_bleManager/test_bleManagerCentral.cpp` verifying advertising restarts on `DeviceForgotten` when `State::Active` and stays stopped when `State::Paused`.
3. Add `delay(10);` inside `void loop()` in `test/test_hardware/test_ble_ota/test_ble_ota.cpp` so CPU 1 yields to `IDLE1` after `UNITY_END()` and does not trigger `task_wdt: IDLE1 (CPU 1)`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `modules/BLEManager/BLEManager.cpp`, `test/test_unit/test_bleManager/test_bleManagerCentral.cpp`, and `test/test_hardware/test_ble_ota/test_ble_ota.cpp`, plus `## Completion Report` below the heading in this `WORKORDER.md` (do NOT touch Part I or YAML frontmatter `status`/`completion`/`spec_hash`).
- **Newlib-Nano & Coding Safety:** Zero `%zu` / `%llu` / `PRI*64`, zero `std::function`.
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** NEVER invoke raw `pio`, `platformio`, or `esptool` commands — use `pio-antigravity_pio` (`pio_test`, `pio_build`) if enabled, or hand off to PA.

## 3. Technical Specification & Checklist

### 3.1 `modules/BLEManager/BLEManager.cpp` (`BLEManager::dispatchQueueEvents()`, `case BLEQueueMessage::Type::DeviceForgotten:`)
1. After `_configDirty = true;` (before notifying provider / publishing `BLEEvents::DEVICE_FORGOTTEN`), restart peripheral advertising if stopped and eligible (matching `case BLEQueueMessage::Type::PeerDisconnected:`):
   ```cpp
   // ESP-IDF 5.5 NimBLE ble_gap_unpair() invokes ble_gap_preempt() ->
   // ble_gap_adv_stop_no_lock() and does not resume peripheral advertising
   // on BLE_HS_EPREEMPTED. Restart advertising when active and below cap.
   if (_state == State::Active &&
       BLEAdvertisingDecision::shouldAdvertise(_activeConnections.size(),
                                               _config.maxPeripheralConnections,
                                               false,
                                               _config.enabled)) {
       if (!_stack.isAdvertising()) {
           _stack.startAdvertising(_advPackResult, _config.peripheralPreferredConnParams);
       }
   }
   ```

### 3.2 `test/test_unit/test_bleManager/test_bleManagerCentral.cpp`
1. Append two unit tests at the end of `test_bleManagerCentral.cpp`:
   - `TEST(BLEManagerCentralTest, DeviceForgottenRestartsAdvertisingWhenActive)`: register `WO9DummyClientProvider`, call `mgr.setAppStateForTesting(AppState::Running)` and `mgr.setStateForTesting(BLEManager::State::Active)`, verify `EXPECT_FALSE(mgr.isAdvertising())`, post `BLEQueueMessage::Type::DeviceForgotten` with `providerId = "wo9_cli"`, call `mgr.tick(0)`, verify `EXPECT_TRUE(mgr.isAdvertising())`.
   - `TEST(BLEManagerCentralTest, DeviceForgottenDoesNotRestartAdvertisingWhenPaused)`: same setup with `mgr.setStateForTesting(BLEManager::State::Paused)`, post `DeviceForgotten`, call `mgr.tick(0)`, verify `EXPECT_FALSE(mgr.isAdvertising())`.

### 3.3 `test/test_hardware/test_ble_ota/test_ble_ota.cpp`
1. Update `void loop()` (lines ~556-557) from empty to:
   ```cpp
   void loop() {
       delay(10);
   }
   ```

## 4. Verification Before `pa_wo_verify`

1. Run `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && pytest scripts/tests/`.
2. Run `pio_test` (`native`, filter `test_unit/test_bleManager`) and `pio_build` (`esp32s3nano_ble_ota`), plus `pio_test` (`esp32s3nano_ble_ota`, filter `test_hardware/test_ble_ota`, `compileOnly: true`) via `pio-antigravity_pio` (or hand off to PA if MCP tools are not enabled in worker session).
3. Run `pa_wo_verify` (`wo_id: "WO-341.6"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->

### Implementation Summary (`pa-engineer`, pending PA PlatformIO & `pa_wo_verify`)
- `modules/BLEManager/BLEManager.cpp` (`BLEManager::dispatchQueueEvents()`, `case BLEQueueMessage::Type::DeviceForgotten:`): after `_configDirty = true;`, added peripheral advertising restart when `_state == State::Active`, `BLEAdvertisingDecision::shouldAdvertise(_activeConnections.size(), _config.maxPeripheralConnections, false, _config.enabled)` is true, and `!_stack.isAdvertising()`.
- `test/test_unit/test_bleManager/test_bleManagerCentral.cpp`: added `DeviceForgottenRestartsAdvertisingWhenActive` and `DeviceForgottenDoesNotRestartAdvertisingWhenPaused`.
- `test/test_hardware/test_ble_ota/test_ble_ota.cpp`: added `delay(10);` inside `void loop()`.

### Verification
- `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && pytest scripts/tests/`: **PASS** (`check_newlib_printf: OK (0 violations)`, include lint passed, `226 passed in 1.63s`).
- `pio-antigravity_pio` (`pio_test`, `pio_build`) and `pa-daemon_pa` (`pa_wo_verify`) are not enabled in this worker session; handed off to PA for `pio_test` (`native` / `test_unit/test_bleManager` and `esp32s3nano_ble_ota` / `test_hardware/test_ble_ota` `compileOnly: true`), `pio_build` (`esp32s3nano_ble_ota`), and `pa_wo_verify` (`WO-341.6`).
