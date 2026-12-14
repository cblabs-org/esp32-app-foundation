# lib/OtaBootState

## Invariants & contracts

### [docseed-0fc5450b] `POST /api/ota {"action":"prepareUpload"}` (preserves active browser session token across reboot via `OtaBootState`).
`invariant · kind: semantic · anchors: lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-2ff57472] If an update is confirmed and not vetoed by `_deferralCheck`, `performUpdateTask()` calls `OtaBootState::armPullUpdate(channel, version)` and `esp_restart()` into `BootMode::OtaMaintenance`. (Similarly, `POST /api/ota {"action":"install"}` with a cached `AvailableUpdateInfo` arms `OtaBootState::armPullUpdate()` immediately, replies `HTTP 202 {"status":"rebooting_for_ota"}`, and restarts.)
`invariant · kind: semantic · anchors: lib/OtaBootState/OtaBootState.hpp, include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-302b4e08] Reclaiming memory mid-uptime still leaves a fragmented heap around long-lived `httpd`/`lwIP` allocations.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState, modules/BLEManager/BLEStack.cpp, include/interfaces/IOtaMaintenanceModule.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-3925ca2e] It keeps `Normal-Boot OTA` concurrency hazards alive whenever DRAM is above threshold.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState, modules/BLEManager/BLEStack.cpp, include/interfaces/IOtaMaintenanceModule.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-519693c0] Any abort after teardown required a recovery reboot anyway.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState, modules/BLEManager/BLEStack.cpp, include/interfaces/IOtaMaintenanceModule.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-63ed1b59] `lib/OtaBootState/` provides a zero-module-dependency `RTC_NOINIT_ATTR` mailbox (`OtaBootRequest` + `OtaBootResult`) with magic words (`0x4F544142` `"OTAB"` / `0x4F544152` `"OTAR"`), `schemaVersion = 1`, and IEEE CRC-32 validation (zero flash/NVS wear).
`contract · kind: semantic · anchors: lib/OtaBootState · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-643f6146] It requires cross-task teardown synchronization across four FreeRTOS tasks and exposes NimBLE host/controller race windows (`#340`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState, modules/BLEManager/BLEStack.cpp, include/interfaces/IOtaMaintenanceModule.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-7184f968] It doubles the OTA code paths, meaning PSRAM development boards would rarely exercise the maintenance-boot handoff relied upon by constrained non-PSRAM boards.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState, modules/BLEManager/BLEStack.cpp, include/interfaces/IOtaMaintenanceModule.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-83d77b03] **Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`) Replaces Runtime `FullTeardown` (`#341`):** Firmware updates never execute alongside an active BLE stack or long-uptime fragmented heap. Both GitHub Pull-OTA and Manual Signed Upload reboot into `BootMode::OtaMaintenance` via `OtaBootState` (`RTC_NOINIT_ATTR`). Inside Arduino's `initArduino()` *before* `setup()`, `extern "C" bool ble...
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-84ac8558] `POST /api/ota {"action":"prepareUpload"}` checks `_deferralCheck` (HTTP `409` if deferred), arms `OtaBootState::armUploadWindow()` with the active `AuthManager` session token (if any), responds `HTTP 202 {"status":"rebooting_for_upload","timeoutSec":120}`, and calls `esp_restart()`.
`invariant · kind: semantic · anchors: lib/OtaBootState/OtaBootState.hpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-bdc032ec] **Pre-`setup()` one-shot mailbox (`OtaBootState`):** `OtaBootState::latchEarly()` validates `esp_reset_reason() == ESP_RST_SW`, magic words, schema version, and IEEE CRC-32, copies `OtaBootRequest` into BSS RAM, and immediately zeroes `RTC_NOINIT_ATTR` so any crash, brownout, or watchdog reset automatically returns to `BootMode::Normal`.
`contract · kind: semantic · anchors: lib/OtaBootState/OtaBootState.hpp, include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-c2c541ba] `tick()` auto-checks (`autoCheck` / `checkOnBoot` / `checkHour`) and uncached `checkGithub` / `install` API triggers run manifest-check-only on `ota_worker` and arm `OtaBootState::armPullUpdate()` + `esp_restart()` only when an update is confirmed and not vetoed by `_deferralCheck`. Cached `install` arms immediately (`HTTP 202 {"status":"rebooting_for_ota"}`) and restarts.
`invariant · kind: semantic · anchors: lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-e7479437] **Confirm Install:** The portal renders `#ota-available-panel` with version, release notes link (when configured), channel, security version, size, and **Confirm Install**, which dispatches `POST /api/ota` (`{"action": "install"}`). In `BootMode::Normal`, this arms `OtaBootState::armPullUpdate()`, returns `HTTP 202 {"status": "rebooting_for_ota"}`, and restarts into `BootMode::OtaMaintenance` t...
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Ruled out, failure signatures and gotchas

### [docseed-6b749fb8] `GET /api/ota` and `POST /api/ota {"action":"status"}` report `otaMaintenanceMode: false`, `state: "error"`, and a descriptive `lastError` consumed from `OtaBootState`.
`failure-signature · kind: procedural · anchors: lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-bc6fbeda] **Impossible-to-bootloop invariant:** `OtaBootState::latchEarly()` validates `esp_reset_reason() == ESP_RST_SW`, magic, schema version, CRC-32, and `OtaBootIntent` (`PullUpdate` or `UploadWindow`), copies the payload into BSS `OtaBootState::LatchedState`, and **unconditionally zeroes `OtaBootRequest` in `RTC_NOINIT_ATTR` immediately**. Any panic, watchdog reset, brownout, or power loss thereaft...
`failure-signature · kind: procedural · anchors: lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`
