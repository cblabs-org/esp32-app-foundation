---
schema_version: 1
wo_id: WO-341.5
pr_id: PR-341
title: Audit Round 1 polish fixes (ota.js idle maintenance guard, install 403 availability
  preservation, ADR wording)
complexity: standard
status: COMPLETED
allowed_files:
- modules/OTAUpdateManager/web/ota.js
- include/portal_assets/ota_js.hpp
- test/web/tests/ota.spec.ts
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
- docs/developer/adr/adr-ota-maintenance-boot.md
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/
- modules/DataManager/
- modules/Application/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  && python3 scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 820a55bde026813e511ae6ebaa154f2cdb9a5fc7f70983fbd1f6f2aace57eb1c
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_ad61ffffd19e
  commit_sha: f10f9d7d65bf405faaa0f86287da92f82cb4a636
  files_modified:
  - docs/developer/adr/adr-ota-maintenance-boot.md
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/web/ota.js
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  - test/web/tests/ota.spec.ts
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
    && python3 scripts/run_web_tests.py: [web-tests] All web tests passed (105 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.5 — Audit Round 1 polish fixes

## 1. Role & Objective

You are executing `WO-341.5` (depends on `WO-341.4`) on branch `pr-341-ota-maintenance-boot/wo5-audit-polish` for `PR-341`. Your objective is to resolve all 3 non-blocking findings recorded in `AUDIT-round-1.md`:
1. **`modules/OTAUpdateManager/web/ota.js` + `include/portal_assets/ota_js.hpp` + `test/web/tests/ota.spec.ts` (`NON-BLOCKING-1`):**
   - In `pollOtaStatus()`, guard the `state === 'idle'` completion path so polling does not stop prematurely when `rebootingForOta && response.otaMaintenanceMode === true`.
   - Regenerate `include/portal_assets/ota_js.hpp` via `python3 scripts/portalBuilder.py` and add a Playwright regression test in `test/web/tests/ota.spec.ts`.
2. **`modules/OTAUpdateManager/OTAUpdateManager.cpp` + `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` (`NON-BLOCKING-2`):**
   - In `POST /api/ota` (`action == "install"`), check `_updatesEnabled.load()` BEFORE clearing `_availableUpdate.updateAvailable` so a `403` disabled rejection preserves cached update availability.
   - Add a unit test in `test_otaUpdateManager.cpp` verifying `POST /api/ota {"action":"install"}` returning `403` preserves cached `_availableUpdate.updateAvailable`.
3. **`docs/developer/adr/adr-ota-maintenance-boot.md` (`NON-BLOCKING-3`):**
   - Correct line 69 in `## Consequences` so it accurately cites removal of runtime `BLEManager::performOtaFullTeardown_()`, `WorkerCommand::Type::Shutdown`, and OTA-triggered `esp_bt_mem_release(ESP_BT_MODE_BTDM)` calls (instead of `BLEStack::deinit()`, `BLEStack::disconnectAllCentralClients()`, and `WorkerCommand::Type::Teardown`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above plus `## Completion Report` below the heading in this `WORKORDER.md` (do NOT touch Part I or YAML frontmatter `status`/`completion`/`spec_hash`).
- **Portal JS Asset Regeneration:** After editing `modules/OTAUpdateManager/web/ota.js`, run `python3 scripts/portalBuilder.py` so `include/portal_assets/ota_js.hpp` stays byte-for-byte synced with `ota.js`.
- **Newlib-Nano & Coding Safety:** Zero `%zu` / `%llu` / `PRI*64`, zero `std::function`.
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** NEVER run raw `pio`, `platformio`, or `esptool` commands.

## 3. Technical Specification & Checklist

### 3.1 `ota.js` Maintenance Idle Guard (`modules/OTAUpdateManager/web/ota.js:L507-L528`, `include/portal_assets/ota_js.hpp`, `test/web/tests/ota.spec.ts`)
1. In `pollOtaStatus()` (`modules/OTAUpdateManager/web/ota.js`), inside `if (state === 'idle')`:
   - Before calling `stopStatusPolling()`, check `if (rebootingForOta && response.otaMaintenanceMode === true)`: keep polling (do NOT call `stopStatusPolling()`, do NOT clear `checkInFlight` / `rebootingForOta`), hide `#ota-progress-wrapper`, set `#ota-check-status` cleanly (e.g. `'Starting OTA maintenance update...'`), and `return;` so polling continues until maintenance PullUpdate transitions through `checking`/`downloading` or reboots back to `BootMode::Normal` (`otaMaintenanceMode: false`).
2. Run `python3 scripts/portalBuilder.py` to regenerate `include/portal_assets/ota_js.hpp`.
3. Add a Playwright regression test in `test/web/tests/ota.spec.ts` verifying that when `rebootingForOta` is active (e.g. after triggering Pull-OTA install) and `GET /api/ota` / `POST /api/ota status` returns `state: 'idle', otaMaintenanceMode: true` on an initial poll before returning `state: 'idle', otaMaintenanceMode: false` on a subsequent poll, the UI keeps polling rather than stopping prematurely on the maintenance-idle response.

### 3.2 `OTAUpdateManager` `install` 403 Availability Preservation (`modules/OTAUpdateManager/OTAUpdateManager.cpp:L2656-L2680`, `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`)
1. In `OTAUpdateManager::registerRoutes()` `POST /api/ota` (`action == "install"`):
   - Check `this->_updatesEnabled.load()` BEFORE mutating `this->_availableUpdate.updateAvailable = false;` (for example, check `if (cachedAvailable && !this->_updatesEnabled.load())` or guard `this->_availableUpdate.updateAvailable = false;` behind `if (this->_updatesEnabled.load())` inside `_stateMutex`) so a `403` `"Firmware updates disabled"` rejection leaves `_availableUpdate.updateAvailable` untouched (`true`).
2. Add a GoogleTest in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` that seeds cached `_availableUpdate` (`updateAvailable = true`, version/channel set), disables updates (`setUpdatesEnabled(false)` or config `updatesEnabled = false`), invokes `POST /api/ota {"action":"install"}`, and asserts HTTP `403`, zero `esp_restart()`, and that `GET /api/ota` (or `getAvailableUpdate()`) still reports `updateAvailable == true`.

### 3.3 ADR Wording Correction (`docs/developer/adr/adr-ota-maintenance-boot.md:L69`)
1. Update line 69 under `## Consequences` so it accurately reflects what was removed vs retained:
   - Specifically cite removal of runtime `BLEManager::performOtaFullTeardown_()`, `WorkerCommand::Type::Shutdown`, OTA-triggered `NimBLEDevice::deinit()` / `esp_bt_mem_release(ESP_BT_MODE_BTDM)` calls, `BLEOtaMode` (`Pause` / `FullTeardown`), `otaTeardownThresholdBytes`, `ApplicationEvents::OTA_PREPARING`, and `DataManager` OTA pause/client-teardown logic (noting `BLEStack::deinit()` remains defined solely for `~BLEStack()`).

## 4. Verification Before `pa_wo_verify`

1. Run `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`.
2. Run `pio_test` (`native`) and `pio_build` (`esp32s3nano_ble_ota`) via `pio-antigravity_pio` (or hand off to PA if MCP tools are not enabled in worker session).
3. Run `pa_wo_verify` (`wo_id: "WO-341.5"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->

### Implementation Summary (Engineer Worker)
- **`modules/OTAUpdateManager/web/ota.js` + `include/portal_assets/ota_js.hpp` + `test/web/tests/ota.spec.ts` (`NON-BLOCKING-1`):**
  - Guarded `pollOtaStatus()` inside `if (state === 'idle')` when `rebootingForOta && response.otaMaintenanceMode === true` so `#ota-progress-wrapper` stays hidden, `#ota-check-status` displays `'Starting OTA maintenance update...'`, and status polling continues without clearing `checkInFlight` / `rebootingForOta` until maintenance OTA transitions or reboots back to `BootMode::Normal`.
  - Regenerated `include/portal_assets/ota_js.hpp` via `python3 scripts/portalBuilder.py` (gitignored generated asset).
  - Added Playwright regression test `pull-OTA confirm install keeps polling when maintenance boot initially reports state idle` in `test/web/tests/ota.spec.ts`.
- **`modules/OTAUpdateManager/OTAUpdateManager.cpp` + `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` (`NON-BLOCKING-2`):**
  - In `OTAUpdateManager::registerRoutes()` (`POST /api/ota`, `action == "install"`), moved the `!this->_updatesEnabled.load()` `403` guard inside `_stateMutex` before setting `cachedAvailable = true` and clearing `this->_availableUpdate.updateAvailable = false;` so rejected installs preserve cached update availability.
  - Added GoogleTest `NormalBoot_CachedInstallRejected403_PreservesAvailableUpdate` in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`.
- **`docs/developer/adr/adr-ota-maintenance-boot.md` (`NON-BLOCKING-3`):**
  - Corrected line 69 under `## Consequences` to cite removal of runtime `BLEManager::performOtaFullTeardown_()`, `WorkerCommand::Type::Shutdown`, OTA-triggered `NimBLEDevice::deinit()` / `esp_bt_mem_release(ESP_BT_MODE_BTDM)` calls, `BLEOtaMode` (`Pause` / `FullTeardown`), `otaTeardownThresholdBytes`, `ApplicationEvents::OTA_PREPARING`, and `DataManager` OTA pause/client-teardown logic, noting `BLEStack::deinit()` remains defined solely for `~BLEStack()`.

### Verification Results
- `python3 scripts/portalBuilder.py`: exit 0 (`include/portal_assets/ota_js.hpp` regenerated)
- `python3 scripts/check_newlib_printf.py`: exit 0 (0 violations)
- `python3 scripts/lint_includes.py`: exit 0 (no architectural boundary violations or circular dependencies)
- `pytest scripts/tests/`: exit 0 (226 passed)
- `python3 scripts/doc_lint.py`: exit 0
- `python3 scripts/check_doc_cpp_samples.py`: exit 0 (50 contracts passed, 42 samples passed, 0 failed)
- `python3 scripts/run_web_tests.py`: exit 0 (105 passed)
- Pending PA handoff (MCP tools `pio-antigravity_pio` and `pa-daemon_pa` not enabled in subagent environment): `pio_test` (`native`), `pio_build` (`esp32s3nano_ble_ota`), and `pa_wo_verify` (`WO-341.5`).
