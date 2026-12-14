# modules/BLEManager (History)

## Invariants & contracts

### [docseed-0049ca43] Operational state enums ([AppState.hpp](../../include/AppState.hpp))
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

### [docseed-1d64f49a] **Pass Criteria:** `BLEManager` receives `OTA_PREPARING(false)` while in `TornDown` state and initiates a clean recovery reboot instead of hanging with BLE permanently dead; after reboot, `GET /api/ble/status` reports `Active`.
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-6b860d7d] Once `esp_bt_mem_release(ESP_BT_MODE_BTDM)` releases Bluetooth controller DRAM (~69 KB), ESP-IDF cannot re-initialize the controller without a chip reset. `BLEManager` blocks subsequent `Idle → Starting` transitions in `tick()` and triggers `esp_restart()` on OTA abort so the device never gets stuck without Bluetooth or crashes trying to re-init NimBLE.
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-d0e5aa84] **OTA headroom**: Reference RFC #230 for temporary module unloading during OTA.
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/bluetooth.md · evidence: doc:docs/developer/bluetooth.md`

### [docseed-d6b66bc2] **`BLEManager` coordination (`BLEOtaMode::Pause` vs `BLEOtaMode::FullTeardown`):**
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-d791f8af] `BLEManager` receives `OTA_PREPARING` (and `OTA_PROGRESS` as fallback) via atomic flags consumed in `BLEManager::tick()`. Behaviour is configured in `BLEConfig` (`/mod/ble.json`) or via `setOtaMode()` / `setOtaTeardownThresholdBytes()`:
`invariant · kind: semantic · anchors: modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-e9db11b8] Operational state enums ([AppState.hpp](../../include/types/AppState.hpp))
`invariant · kind: semantic · anchors: include/types/AppState.hpp, modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`
