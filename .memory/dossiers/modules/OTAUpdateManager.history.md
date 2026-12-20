# modules/OTAUpdateManager (History)

## Invariants & contracts

### [docseed-06f6beb3] `manifest.json` + `manifest.json.sig` fetched over HTTPS and RSA-verified.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-098520d8] Returns **HTTP `200`**, serial logs `_preRebootHook`, `AUDIT_SYNC`, 500 ms flush, and restart.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-23269f88] Status returns `state: "idle"`, `updateAvailable: true`, `availableVersion: "<Version B>"`, `availableChannel: "beta"`, `availableSize > 0`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2e2dc8e4] Asset `size`, streaming `SHA-256`, and RSA-2048 signature all pass; `Update.end(true)` commits `app1`; clean reboot.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3270b53c] **Device does NOT start downloading or flashing.**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3aef0fd4] Download, Gate 3, SHA-256, and RSA-2048 verify cleanly; writes into `app0`; reboots.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-4b97db16] `preparing = true` is published once an update is confirmed: in `performUpdateTask()` after manifest/anti-rollback checks succeed and before opening the firmware TLS stream, and in `handleSignedUpload()` after key and `0xE9` header checks succeed and before calling `Update.begin()`. Early rejections (invalid magic, missing key, no update available) do not emit `OTA_PREPARING`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-53a44384] Restore `ble.otaMode` back to `"pause"` (`otaTeardownThresholdBytes: 81920`) via `/api/config/restore` and delete `/tmp/cfg*.json`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7b351717] TLS handshake succeeds via `OTA_CA_BUNDLE` or `esp_crt_bundle` (PSRAM handles mbedTLS/LWIP allocations — `dram_min` stays comfortably positive, zero OOM or TWDT resets during the stream).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-a40ef46d] Device is running `Version A` on `app0`, channel `"beta"`, `ble.otaMode == "pause"`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c7a81305] Serial logs confirm `performOtaFullTeardown_()` executes **before** the firmware HTTPS handshake, reclaiming **~45–50 KB internal DRAM**.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-cacc16ac] `preparing = false` is published if the OTA cycle aborts or fails before reboot so subsystems can resume normal operation.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-cc15d53a] On boot, `OTAUpdateManager::markAppValid()` calls `checkSecurityVersion()`, which compares the compiled `SECURITY_VERSION` against the value stored in NVS under the `"ota_security"` namespace, key `"sec_ver"`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d62484b1] Serial confirms `markAppValid()` succeeded.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e277e5bf] `handleSignedUpload()` in [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](../../modules/OTAUpdateManager/OTAUpdateManager.cpp) identifies multipart fields by `.bin` and `.sig` extension from `Content-Disposition`; either field order works.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-ef30af9d] **OTA Worker Task Uses Internal DRAM**: `OTAUpdateManager` creates its persistent background worker task with `MALLOC_CAP_INTERNAL` (`OTA_TASK_STACK_BYTES = 16384`).
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-fd844a9c] **Mutual-Exclusion Gate**: `DisplayServiceHelper` checks `OTAUpdateManager::getState() != Idle` and returns HTTP 503 if an OTA update is active. For direct-upload OTA this is a hard guarantee (same httpd task); for scheduled background OTA the gate prevents overlap with manifest/download phases, making concurrent PSRAM access extremely unlikely.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

## Ruled out, failure signatures and gotchas

### [docseed-246d549c] **Cross-reboot error reporting (`OtaBootResult`):** Any maintenance-boot failure (`Failed`), 45 s Wi-Fi STA timeout (`WifiTimeout`), or 120 s upload window expiry (`UploadTimeout`) persists `OtaBootResult` in `RTC_NOINIT_ATTR` and reboots into `BootMode::Normal`. `OTAUpdateManager::begin()` calls `OtaBootState::consumeResult()`, transitions to `OTAState::Error`, and surfaces `_lastOtaError` in...
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, lib/OtaBootState/OtaBootState.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-cc536f74] **Failure / Timeout Recovery:** Any upload rejection, 30 s mid-upload stall, or 120 s idle window expiry calls `failMaintenanceBoot_()`, persisting `OtaBootResult` (`Failed` or `UploadTimeout`) and `AUDIT_SYNC` before rebooting back to `BootMode::Normal`, where `OTAUpdateManager::begin()` exposes the error in `lastError` / `OTAState::Error`.
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-d1db3cd4] With `FullTeardown` active, force an OTA failure *after* `OTA_PREPARING` (e.g., temporarily block upstream internet/DNS or point a staging manifest asset URL to a 404).
`failure-signature · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c64682a4] **Strict Synchronous Lifetime:** Payloads passed via the EventBus (`void* payload`) are **only valid for the duration of the synchronous callback execution**. Once `publish()` returns, the memory occupied by the payload may be reclaimed or overwritten (especially if it was allocated on the publisher's stack). If a subscriber needs to use the payload data after the callback returns (e.g. deferri...
`gotcha · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

## Procedures / Recipes

### [docseed-3c2e473e] 3B — Step 2: Explicit Install Over Live HTTPS (`app0` → `app1`): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-5bd354df] 4A — Enable `FullTeardown` via Config Backup/Restore: `curl -s http://$DEVICE_IP/api/config/backup > /tmp/cfg.json`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d097dbaa] 3A — Step 1: Non-Flashing Update Check: `curl -i -X POST http://$DEVICE_IP/api/ota/check`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
