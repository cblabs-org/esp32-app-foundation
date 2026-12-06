# modules/OTAUpdateManager

## Invariants & contracts

### [docseed-02df2cda] The ESP32 has no MMU (Memory Management Unit). There is no hardware protection against use-after-free. A dangling pointer silently corrupts memory until the device crashes hours or days later.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-06347f69] Portal renders the available version cleanly without UI or escaping defects.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-06f6beb3] `manifest.json` + `manifest.json.sig` fetched over HTTPS and RSA-verified.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-098520d8] Returns **HTTP `200`**, serial logs `_preRebootHook`, `AUDIT_SYNC`, 500 ms flush, and restart.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-0c01df2c] After reconnect, `GET /api/system` reports **`ota_running_partition == "app0"`** and **`firmware_version == "<Version A>"`**.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-112a26a6] **Pass Criteria:** Second check returns `updateAvailable: false` (proves `_lastCheckedChannel` persisted cleanly on success and does not re-flash in an infinite loop).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-11ad984c] Upload it via `POST /api/ota/upload` into `app1`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1236a7b4] **Streaming Hash**: Chunks are processed through `IOTAVerifier::update()` as they are received from the network, maintaining an $O(1)$ RAM footprint during multi-megabyte downloads.
`invariant · kind: semantic · anchors: include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-12e8e874] Wi-Fi STA, BLE advertising, and persisted config are intact.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-17405001] **Gate 3** validates `esp_app_desc_t.version == <Version B>` from the first 288 bytes.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1a6c9a29] `OTAUpdateManager::setPreRebootHook()` (`OTAUpdateManager.hpp` — one-shot lifecycle hook)
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-1a6d7ad2] [OTA Update System](developer/ota-update-system.md) — A/B partitions, auto-rollback, `IOTAVerifier`, firmware blessing.
`invariant · kind: semantic · anchors: include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/archive/microkernel-architecture-design.md · evidence: doc:docs/archive/microkernel-architecture-design.md`

### [docseed-1ae86647] **Pass Criteria:** Contains persisted `ota` audit events across reboots (`manual_upload_failed`, `manual_upload_complete`, `pipeline_start`, `rollback`, etc.).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1bcbdc7f] [Embedded Safety](embedded-safety.md) — Thread safety and memory rules
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-1e0d2faa] Steady-state `tick()` paths (`Application.cpp:369-490`, `WifiManager.cpp:375-470`, `TimeManager.cpp:252-286`, `OTAUpdateManager.cpp:298-334`, `MCPServer.cpp:90-108`) rely on fixed char buffers, `Periodic` timers, and atomics. `WebServerManager::tick()` (`WebServer.cpp:610-634`) polls `_wifiManager->isReady()` once to start `httpd` on `loopTask` instead of the `2,304 B` `esp_event` task stack (s...
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/WifiManager/WifiManager.hpp, modules/TimeManager/TimeManager.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/MCPServer/MCPServer.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-23269f88] Status returns `state: "idle"`, `updateAvailable: true`, `availableVersion: "<Version B>"`, `availableChannel: "beta"`, `availableSize > 0`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2585741e] **Pass Criteria:** Device boots `app1`, resets before blessing, bootloader marks `app1` aborted (`ESP_OTA_IMG_ABORTED`), and automatically reverts to **`app0`** (`Version A`) without bricking.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-26dd4dbe] **Engine → Sub-object**: The framework execution engine operates on the **interface** (e.g., `IDisplayBoard*`). It only needs polymorphic behaviour (`render()`, `tick()`).
`contract · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-28b7a2d9] **`BOARD_ID` Parity & Length Enforced (`esp32s3nano_ble_ota`):**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-290e2682] Call `ota_check_now` via MCP and confirm it returns structured update availability JSON without triggering a flash or overflowing the Serial/HTTP buffer.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2b5101a5] **Pre-flash check:** Before downloading a firmware image, `OTAUpdateManager::performUpdateTask()` compares the manifest channel's `securityVersion` against `getStoredSecurityVersion()` and aborts if `channel->securityVersion < stored`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-2c8a5962] **Pass Criteria:** Both return **HTTP `403`**; device stays on `app1` (`Version B`).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2e2dc8e4] Asset `size`, streaming `SHA-256`, and RSA-2048 signature all pass; `Update.end(true)` commits `app1`; clean reboot.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2ef0983d] Build and sign a throwaway test firmware that calls `esp_restart()` in `setup()` before `markAppValid()` runs.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3270b53c] **Device does NOT start downloading or flashing.**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-32746a8d] **Post-boot check:** On boot, `OTAUpdateManager::markAppValid()` calls `checkSecurityVersion()`, which compares the compiled `SECURITY_VERSION` against the stored NVS value:
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-3502094f] [Config System](config-system.md) — Distributed configuration persistence
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-363c3021] Restore connectivity and run `POST /api/ota/check`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3aef0fd4] Download, Gate 3, SHA-256, and RSA-2048 verify cleanly; writes into `app0`; reboots.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-41b3db21] **Incorrect:** `reading_ready`, `weather`, `update`
`contract · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

### [docseed-42ff1b79] **Pass Criteria:** Returns **HTTP `400`** (allowlist is strictly `stable`, `beta`, `rc`, `dev`).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-4637ef68] `POST /api/ota {"action":"setUpdatesEnabled","updatesEnabled":false}` → `POST /api/ota {"action":"install"}` fails cleanly with `"Firmware updates disabled"`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-4b97db16] `preparing = true` is published once an update is confirmed: in `performUpdateTask()` after manifest/anti-rollback checks succeed and before opening the firmware TLS stream, and in `handleSignedUpload()` after key and `0xE9` header checks succeed and before calling `Update.begin()`. Early rejections (invalid magic, missing key, no update available) do not emit `OTA_PREPARING`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-53a44384] Restore `ble.otaMode` back to `"pause"` (`otaTeardownThresholdBytes: 81920`) via `/api/config/restore` and delete `/tmp/cfg*.json`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-56b1b72b] **Code-path trace (`🟠 TRACED`):** `src/main.cpp`, `sample-app/src/main.cpp`, and `template-app/src/main.cpp` register all core/optional modules (`OTAUpdateManager`, `TimeManager`, `HomeAssistantModule`, `MCPServer`, `ButtonModule`, `EncoderModule`, `BLEManager`, `DisplayModule`) directly via `app.registerModule(...)` without duplicate HTTP servers, persistence layers, WiFi managers, or `pcnt...
`invariant · kind: semantic · anchors: src/main.cpp, sample-app/src/main.cpp, template-app/src/main.cpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/TimeManager/TimeManager.hpp, modules/HomeAssistant/HomeAssistant.hpp, modules/MCPServer/MCPServer.hpp, modules/ButtonModule/ButtonModule.hpp, modules/EncoderModule/EncoderModule.hpp, modules/BLEManager/BLEManager.hpp, modules/Application/Application.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-57a826a6] **String Value:** Lowercase dot-separated format, starting with the module namespace (e.g., `"wifi.connected"`).
`invariant · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

### [docseed-5f3ecb49] `downloadRawFile_()` in [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](../../modules/OTAUpdateManager/OTAUpdateManager.cpp) strictly validates TLS against `OTA_CA_BUNDLE` → `esp_crt_bundle` (`useDefaultCertBundle()`), with **no `setInsecure()` fallback**.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-612531d3] **Could this component be dropped into a completely different project unchanged?** → It's a Library.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-6381d3df] **Correct:** `sensor.reading_ready`, `weather.updated`, `alarm.triggered`
`contract · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

### [docseed-64a8466b] Run `POST /api/ota {"action":"install"}` → installs target channel build and reboots into the alternate partition.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-6997147b] If you ran Track 2 with temporary pre-releases, prune any throwaway bench releases/tags you do not want public.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-69df1d7b] [Event Bus](event-bus.md) — Publish-subscribe communication
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-7157676c] **Dynamic upload limit (`IWebContributor`):** `OTAUpdateManager` overrides `getApiPrefix()` (`"/api/ota"`, capped at `getMaxPostBody()` = `4096` bytes for JSON control calls) and `getUploadPath()` (`"/api/ota/upload"`). `WebServerManager` exempts `getUploadPath()` from the small JSON cap and enforces `getMaxUploadSize()` (`0` = server dynamic partition-aware limit `min(ESP.getFreeSketchSpace()...
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-76ea817b] **Final verification** — After all fields arrive, `finaliseSignedUpload()` calls `verify()` with the collected signature bytes. If verification fails, `Update.abort()` is called and HTTP `403` is returned.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-78d37f8b] [Creating a Module](creating-a-module.md) — Step-by-step module tutorial
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-7a6807c3] The `OTAUpdateManager` currently still holds an `Application` reference. This is a known technical debt item slated for a future refactor, making it the sole remaining violation of this pattern in the core framework.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/Application/Application.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-7a9c2cfe] **Binary magic validation** — The first byte must be `0xE9` (ESP32 binary header magic). Invalid headers are rejected immediately with a `400` response.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-7b351717] TLS handshake succeeds via `OTA_CA_BUNDLE` or `esp_crt_bundle` (PSRAM handles mbedTLS/LWIP allocations — `dram_min` stays comfortably positive, zero OOM or TWDT resets during the stream).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7c8452e8] **Constant Names:** UPPERCASE snake case.
`invariant · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

### [docseed-85783800] `GET /api/ble/status` confirms BLE returned to `Active` and advertising.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-87450daf] Temporarily disrupt network/asset availability so `POST /api/ota {"action":"install"}` fails.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-8f272c85] **Non-Destructive Anti-Rollback Check (`securityVersion`):**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-9030d751] **`SECURITY_VERSION` (`🟡 MECHANICAL`):** Remains `1` across root, `sample-app`, and `template-app` (`platformio.ini:35`, `OTAUpdateManager.cpp:1109-1121`).
`invariant · kind: semantic · anchors: platformio.ini:35, sample-app, template-app, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-932311ca] **Pass Criteria:** `updateAvailable` is still `true` (proving `_lastCheckedChannel` was **not** prematurely updated on failure, so retries are not locked out).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-9385451c] **No Self-Signed Local HTTPS for Pull-OTA:**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-a40ef46d] Device is running `Version A` on `app0`, channel `"beta"`, `ble.otaMode == "pause"`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-acec60fd] **Constructor Injection:** For mandatory dependencies required for the object to be in a valid state.
`contract · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-ae010d34] Libraries must never `#include` application module headers. If a library needs application context, it has graduated to being a Module.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-ae6ad9af] After reboot, run `POST /api/ota/check` again.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-b30e838f] Switch to the target channel (`POST /api/ota {"action":"setChannel","channel":"rc"}`).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-b606609e] Once Track 2 is green, close `#103` and `#104`, and run Track 3 on Echenon (`ex3-waveshare-nano`) to validate the real consumer binary and active-ride `setDeferralCheck` hook.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-bffab01b] **Does this component need to know about the EventBus or application state?** → It's a Module.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-c15de068] `IPrecondition`, `ISanitizer`, `IOTAVerifier`
`contract · kind: semantic · anchors: include/interfaces/IPrecondition.hpp, include/interfaces/ISanitizer.hpp, include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-c7a81305] Serial logs confirm `performOtaFullTeardown_()` executes **before** the firmware HTTPS handshake, reclaiming **~45–50 KB internal DRAM**.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-cacc16ac] `preparing = false` is published if the OTA cycle aborts or fails before reboot so subsystems can resume normal operation.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-cfd48b4f] Pass `--passphrase-env OTA_SIGN_PASS` to `deploy_release.py` so OpenSSL receives `-passin env:OTA_SIGN_PASS` without leaving secrets on disk or CLI arguments. Either run via `key-manager` (`ota-signing-passphrase` → `OTA_SIGN_PASS`) or export `OTA_SIGN_PASS` once in a local shell session.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d1a238ac] [Architecture Overview](architecture-overview.md) — 3-tier model and lifecycle
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-d4c4be89] **Caller → Sub-object**: Return the **concrete type**. The caller needs the full, specific API to configure the object (e.g., `board.setTheme()`).
`contract · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-d62484b1] Serial confirms `markAppValid()` succeeded.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d7f291c5] **Streaming hash** — Each firmware chunk is fed to `update()` for SHA-256 accumulation while simultaneously being written to the flash partition via `Update.write()`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-de3da51b] **Clean Builds Between Versions (Gate 3):**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-de6f56d2] Inspect the published `manifest.json` and confirm `channels.beta.version`, `securityVersion: 1`, asset `"board": "esp32s3nano_ble_ota"`, `size`, `sha256`, and HTTPS URLs are populated, with `manifest.json.sig` beside it.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e274ffad] **Monotonic `SECURITY_VERSION` in NVS:**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e277e5bf] `handleSignedUpload()` in [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](../../modules/OTAUpdateManager/OTAUpdateManager.cpp) identifies multipart fields by `.bin` and `.sig` extension from `Content-Disposition`; either field order works.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e8ae8288] **Passphrase Caching (`--passphrase-env` / `key-manager`):**
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-ebf02cc9] [Performance Guide](performance-guide.md) — RAM budgeting and profiling
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-eca8a9bd] **OTA TLS & signature integrity:** `OTAUpdateManager.cpp:628,820` uses `client->useDefaultCertBundle()` (no `setInsecure()`) combined with fail-closed `MbedTLSSignatureVerifier` (`RSA-2048` + SHA-256) on manifests (`OTAUpdateManager.cpp:946-966`), remote firmware downloads (`659-668`), and multipart manual uploads (`1229-1252,1340-1366`). `DataManager.cpp:184` configures `useDefaultCertBundle()...
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/DataManager/DataManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-f061d5ec] Optional on a staging manifest: sign a manifest with `"securityVersion": 0` while device runs `SECURITY_VERSION=1`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-f7b79443] `begin()`: Injects the PEM-encoded public key and initializes the digest context.
`invariant · kind: semantic · anchors: include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-f9e73bac] The idle policy must **never** be implemented as a transient overlay, or it could suppress legitimate application alerts.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/ConfigManager/ConfigManager.hpp, modules/WifiManager/WifiManager.hpp · source_doc: docs/developer/coding-patterns.md · evidence: doc:docs/developer/coding-patterns.md`

### [docseed-f9ed1de0] `POST /api/ota/check` rejects pre-download with serial log `SECURITY ABORT: Manifest securityVersion 0 < stored 1`.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-fb66b7d4] `verify()`: Finalizes digest and verifies RSA/ECDSA signature against the detached manifest signature.
`invariant · kind: semantic · anchors: include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-fbc4fc36] Post-reboot: `ota_running_partition == "app0"`, `firmware_version == "<Version C>"`, and **`GET /api/ble/status` shows BLE is `Active` & advertising again**.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-fbdc1783] Ensure no stale local bench tags (such as unpushed test tags) linger on feature commits; real release tags (`v1.0.0-beta.X`) must sit on merged `main` commits.
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-fd844a9c] **Mutual-Exclusion Gate**: `DisplayServiceHelper` checks `OTAUpdateManager::getState() != Idle` and returns HTTP 503 if an OTA update is active. For direct-upload OTA this is a hard guarantee (same httpd task); for scheduled background OTA the gate prevents overlap with manifest/download phases, making concurrent PSRAM access extremely unlikely.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-fff35923] Pull-OTA endpoints **must** present a publicly trusted certificate (GitHub Releases / `raw.githubusercontent.com`, or a Cloudflare Tunnel / Let's Encrypt reverse proxy).
`invariant · kind: semantic · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Ruled out, failure signatures and gotchas

### [docseed-4a294dc0] **Clean retry reset** — At `index == 0` of a new upload, `handleSignedUpload()` resets `_uploadAborted`, `_uploadLastReportedBytes`, and any prior `OTAState::Error` / stale `Update` session before checking `_uploadAborted`, ensuring a rejected upload does not permanently block subsequent retries.
`failure-signature · kind: procedural · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d1db3cd4] With `FullTeardown` active, force an OTA failure *after* `OTA_PREPARING` (e.g., temporarily block upstream internet/DNS or point a staging manifest asset URL to a 404).
`failure-signature · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d6965720] **Signature field collection** — The `.sig` bytes from the multipart upload are buffered into a 512-byte buffer (`_uploadSigLen` is cleared to `0` on completion and on error/abort).
`failure-signature · kind: procedural · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-b799ed29] **EventBus payload lifetime:** `Application.hpp:522-536` and `Application.cpp:339-340,468-469,758-773` publish persistent member payloads (`_systemHeapPayload`, `_preconditionPayloads[]`, `_configuringPayload`, `_deviceIPBuf`, `_helpTextBuf`); `OTAUpdateManager.cpp:746` publishes member `_progressEvent`; `DataManager.hpp:337` & `DataManager.cpp:752,763` publish member `_publishPayload`.
`gotcha · kind: semantic · anchors: modules/Application/Application.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp, modules/DataManager/DataManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-f5249205] **Example (`OTAUpdateManager`, `ota.progress`):** Uses an 8-slot `_progressRing` for throttled non-terminal updates (`>= 2%` delta or `>= 250 ms` elapsed, plus initial `0%` and status transitions) and a separate 2-slot `_terminalProgressRing` reserved exclusively for `complete == true` events.
`gotcha · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`

## Procedures / Recipes

### [docseed-3c2e473e] 3B — Step 2: Explicit Install Over Live HTTPS (`app0` → `app1`): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3e8b64cc] 2A — Confirmation Gate Enforcement: `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"rollback"}'`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-46cbcff4] **OTA TLS comment & RSA-2048 terminology alignment** — Removed stale `setInsecure()` prose in `lib/OTACerts/OTACerts.h:20-24` and `modules/OTAUpdateManager/OTAUpdateManager.cpp:626-628` (reducing `check_set_insecure_usage` to `0` hits / `PASS`) and updated legacy `ECDSA` references to `RSA-2048` across `modules/OTAUpdateManager/OTAUpdateManager.cpp:34,914,1351,1356,1365`, `modules/OTAUpdateMa...
`recipe · kind: procedural · anchors: lib/OTACerts/OTACerts.h:20-24, modules/OTAUpdateManager/OTAUpdateManager.cpp:626-628 · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-4de1d8a4] `deploy_release.py` mechanically runs `validate_board_ids()` in pre-flight to abort if any target board exceeds 23 characters or if its PlatformIO `-DBOARD_ID` differs from the manifest `"board"` key.
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-5bd354df] 4A — Enable `FullTeardown` via Config Backup/Restore: `curl -s http://$DEVICE_IP/api/config/backup > /tmp/cfg.json`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c347da0f] `update()`: Incrementally accumulates SHA-256 hash over incoming network chunks with $O(1)$ memory usage.
`recipe · kind: procedural · anchors: include/interfaces/IOTAVerifier.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-ce28e859] 4B — Happy Path Pull-OTA (`app1` → `app0`, Version B → Version C): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d097dbaa] 3A — Step 1: Non-Flashing Update Check: `curl -i -X POST http://$DEVICE_IP/api/ota/check`
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e30c5a1e] **Audit Trail Persistence:** (`curl -s http://$DEVICE_IP/api/system/audit | jq .`)
`recipe · kind: procedural · anchors: include/publicKey.hpp, scripts/generate_keys.sh, scripts/deploy_release.py, modules/OTAUpdateManager/OTAUpdateManager.cpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
