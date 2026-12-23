# include/types

## Invariants & contracts

### [docseed-06347f69] Portal renders the available version cleanly without UI or escaping defects.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-079f8d4e] Maintenance boot logs `failMaintenanceBoot_()`, writes `OtaBootResult` (`Failed` or `WifiTimeout`) + `AUDIT_SYNC`, and calls `esp_restart()`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-0b3450b2] **Channel Ordering**: `DEV (0) < BETA (1) < RC (2) < STABLE (3)`. A stable release always supersedes any pre-release with matching major, minor, and patch values.
`invariant · kind: semantic · anchors: include/types/SemVer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-0cb97677] **Maintenance Boot (`BootMode::OtaMaintenance`):**
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-0f47b731] Any failure, verification rejection, or timeout in maintenance boot calls `failMaintenanceBoot_()`, writing `OtaBootResult` (`Failed`, `WifiTimeout`, or `UploadTimeout`), flushing `AUDIT_SYNC`, and restarting into `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-13a53265] `include/types/BootMode.hpp` defines `enum class BootMode : uint8_t { Normal = 0, OtaMaintenance = 1 }`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-17405001] **Gate 3** validates `esp_app_desc_t.version == <Version B>` from the first 288 bytes.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1ac137bf] `otaMaintenanceMode == true` and `otaBootIntent == "upload"`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-20fdd7b1] TLS handshake succeeds via `OTA_CA_BUNDLE` or `esp_crt_bundle` with maximum unfragmented DRAM headroom (`dram_min` stays comfortably positive, zero OOM or TWDT resets).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-225dddd4] **Version comparison** — compare the manifest channel version against the running firmware version (or allow implicit downgrade when `_channel != _lastCheckedChannel`). If no update, stop here (2 HTTP requests total) and return cleanly to `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-2a52701b] Requires `FrameworkConfig::otaPublicKey != nullptr` unless `OTA_ALLOW_UNSIGNED` is defined at build time (HTTP `400` fail-closed).
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-30be55f4] **Brief reboot handoff before flashing:** Both Pull-OTA and Manual Signed Upload incur one fast soft reboot (~2–3 s) into `BootMode::OtaMaintenance` before flashing, and one reboot into `BootMode::Normal` after flashing (or failure/timeout).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-33bc9dce] Device is running `Version A` on `app0`, channel `"beta"`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3679cbec] **Configure `FrameworkConfig`** in your `main.cpp`:
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-398a43d3] Device reboots into `BootMode::OtaMaintenance`, downloads and verifies Gate 3, SHA-256, and RSA-2048 cleanly, writes into `app0`, and reboots into `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-39f8ddb5] **Allocate HTTPS client** — `FrameworkSecureClient` on the heap (`std::unique_ptr<FrameworkSecureClient>`) configured with `useDefaultCertBundle()` (ESP-IDF root CA bundle).
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-42ed944d] **`BootMode::Normal` (default):** Full application boot; all framework and consumer modules register and start normally. Normal runtime never erases or writes OTA flash partitions.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

### [docseed-4d852a43] `POST /api/ota` returns **HTTP `202`** (`{"status":"rebooting_for_ota"}`) and restarts into `BootMode::OtaMaintenance`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-528c399c] Wait for the 120 s idle window to expire (or reboot cleanly) and confirm return to `BootMode::Normal` with BLE `Active`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-53fd0f3f] Device returns cleanly to `BootMode::Normal` on `app0` with **`GET /api/ble/status` reporting `Active`**.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-5745df4a] **Finalise and reboot** — persist `_lastCheckedChannel` if changed, wait 2 seconds for EventBus event propagation, execute `_preRebootHook` if set, flush `AUDIT_SYNC`, and call `esp_restart()` into `BootMode::Normal` on the newly flashed partition.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-59927b94] Serial confirms `markAppValid()` succeeded in `BootMode::Normal` (app blessed).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-59ceaa81] **Device does NOT reboot, download firmware, or touch flash.**
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-5ccf58ec] `FrameworkConfig.otaManifestUrl` points to your git-managed raw `manifest.json` URL (or compiled-in fallback URL)
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-693cf001] `FrameworkConfig.otaPublicKey` is set to your PEM-encoded RSA public key
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-6d1b019c] Device writes `OtaBootResult`, flushes `AUDIT_SYNC`, and reboots back to `BootMode::Normal` on `app0` (`Version A`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-6dfb6cac] **BLE init crashes with WDT reset or EM_BASE_REG_LUT dump**: Root cause is Arduino's `initArduino()` releasing BT controller memory when `bleInUse()` returns `false`. `BLEStack.cpp` provides `extern "C" bool bleInUse(void) { return !OtaBootState::latchEarly().isOtaMaintenance(); }` so BT controller memory is retained in `BootMode::Normal` and released **only** during `BootMode::OtaMaintenance`...
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/bluetooth.md · evidence: doc:docs/developer/bluetooth.md`

### [docseed-722c3bd3] Record baseline `dram_free_bytes` and `dram_max_alloc_bytes` in `BootMode::Normal` (with BLE active):
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7e1370b8] **Fail-Closed Security Invariant**: When an RSA public key is configured in `FrameworkConfig.otaPublicKey`:
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-82b6ae68] In `BootMode::Normal`, `POST /api/ota/upload` is rejected immediately before reading the multipart body by a pre-body `PsychicHandler`, returning `ESP_FAIL` to close the keep-alive socket (and `handleSignedUpload()` also returns `ESP_FAIL` directly).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-82bdec21] `dram_free_bytes` increases by **~70+ KB** compared to `BootMode::Normal` (BT controller ROM/BSS freed by `bleInUse() == false` plus NimBLE host/worker skipped), with zero NimBLE tasks running.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-85783800] `GET /api/ble/status` confirms BLE returned to `Active` and advertising.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-88fb0603] **Firmware binary download** — `FrameworkSecureClient::useDefaultCertBundle()`, the ESP-IDF root CA bundle.
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-8b6bddee] **`ctx.client`**: Pre-configured `WiFiClient*` using the ESP-IDF certificate bundle (`FrameworkSecureClient`) when `requiresTls() == true` (default), or standard `WiFiClient` when `false`. Consumers do NOT construct their own TLS clients or call `setInsecure()`.
`contract · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`

### [docseed-8eee4e49] **Comparison**: Relational operators (`<`, `>`, `<=`, `>=`, `==`, `!=`) are `constexpr` and compare `(major, minor, patch, channel, preNum)` lexicographically — no bit-packing or wrap-around.
`invariant · kind: semantic · anchors: include/types/SemVer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-957363b0] `types/` — Framework value types (FetchContext, AppState, etc.)
`invariant · kind: semantic · anchors: include/types · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`

### [docseed-9eb9efb5] Structural configurations ([FrameworkConfig.hpp](../../include/types/FrameworkConfig.hpp))
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

### [docseed-aa199429] `manifest.json` + `manifest.json.sig` fetched over HTTPS and RSA-verified inside `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-aa9e7884] **Load FrameworkConfig:** Store internal `FrameworkConfig` and configure publishing throttles.
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-b72d9513] **Verifier initialisation** — On the first firmware chunk, a `MbedTLSSignatureVerifier` is heap-allocated and initialized with the public key from `FrameworkConfig`.
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-c4600036] `PullUpdate` waits up to **45 s** (`OTA_MAINT_WIFI_TIMEOUT_MS = 45000`) for Wi-Fi STA, then downloads, verifies (`Gate 1/2/3`, RSA-2048, SHA-256, `SECURITY_VERSION`), flashes, and reboots into `BootMode::Normal` on the new partition.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-c518ef07] Serial confirms `markAppValid()` succeeded only after returning to `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c6c5e82a] Validating user credentials (defined via `FrameworkConfig` or stored in a secure partition)
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-d1ff705a] **Compiled-in URL** — set at build time in `FrameworkConfig.otaManifestUrl`, never overwritten, survives factory reset
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-da709407] **Upload lifecycle & fail-closed checks (in `BootMode::OtaMaintenance`):**
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-de6f56d2] Inspect the published `manifest.json` and confirm `channels.beta.version`, `securityVersion: 1`, asset `"board": "esp32s3nano_ble_ota"`, `size`, `sha256`, and HTTPS URLs are populated, with `manifest.json.sig` beside it.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-dfde6fe4] **`BootMode::OtaMaintenance` (one-shot OTA boot):** Entered only after an `ESP_RST_SW` reset armed with a valid CRC-32 `OtaBootRequest` (`PullUpdate` or `UploadWindow`), which `latchEarly()` immediately zeroes in `RTC_NOINIT_ATTR` so any crash or watchdog reset automatically returns to `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

### [docseed-e0c83100] **Anti-Rollback Separation**: `SECURITY_VERSION` is an independent monotonic `uint32_t` counter stored in `esp_app_desc_t` / NVS and is separate from SemVer.
`invariant · kind: semantic · anchors: include/types/SemVer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-eaff2c2c] **Fail-Closed Parsing**: `parseVersionTag(const char*, FirmwareVersion&)` and `parseChannel(const char*, Channel&)` return `bool`, never mutate their output parameter on failure, and reject overflow (`> UINT32_MAX`), unknown channels (e.g. `-alpha.1`), leading zeros, trailing dots, and malformed syntax. `currentFirmwareVersion()` validates injected `VERSION_*` macros at compile time with `stati...
`invariant · kind: semantic · anchors: include/types/SemVer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-ebff34e2] **Fail-closed key check** — Unless `OTA_ALLOW_UNSIGNED` is explicitly defined at build time, uploads are rejected with HTTP `400` when `FrameworkConfig::otaPublicKey == nullptr`. Similarly, the `ota_signature` precondition reports `Cause::NotConfigured` (`met = false`) when `otaPublicKey == nullptr` (or `Cause::FallbackEngaged` when `OTA_ALLOW_UNSIGNED` is defined), and `Cause::Met` (`met = t...
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-ef5e46b6] Status returns `state: "idle"`, `update_available: true`, `available_version: "<Version B>"`, `available_channel: "beta"`, `available_size > 0`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-f7f3e46b] Asset `size`, streaming `SHA-256`, and RSA-2048 signature all pass; `Update.end(true)` commits `app1`; clean reboot to `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-fbc4fc36] Post-reboot: `ota_running_partition == "app0"`, `firmware_version == "<Version C>"`, and **`GET /api/ble/status` shows BLE is `Active` & advertising again**.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Ruled out, failure signatures and gotchas

### [docseed-41b90633] Force a Pull-OTA failure after entering `BootMode::OtaMaintenance` (e.g., temporarily point a staging manifest asset URL to a 404 or bad signature, or temporarily disable the AP/upstream router during `PullUpdate` so the **45 s** `OTA_MAINT_WIFI_TIMEOUT_MS` expires).
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-4281b011] `GET /api/ota` and `POST /api/ota {"action":"status"}` report `otaMaintenanceMode: false`, `state: "error"`, `lastBootOutcome` (`"failed"` or `"wifi_timeout"`), `lastBootError`, and `lastError` (falling back to `lastBootError` whenever no transient `_lastOtaError` is set). Under Option A, these fields survive `checkOnBoot` and daily automatic checks until cleared by an explicit user action or s...
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7b0f766b] Direct `POST /api/ota/upload` in `BootMode::Normal` fails closed with `HTTP 409 Conflict` (`{"status":"error","code":"ota_boot_required","msg":"Call POST /api/ota {\"action\":\"prepareUpload\"} first"}`) before touching `Update.begin()`.
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/adr/adr-ota-maintenance-boot.md · evidence: doc:docs/developer/adr/adr-ota-maintenance-boot.md`

### [docseed-9eefc951] **Pass Criteria:** Device automatically writes `OtaBootResult(UploadTimeout)`, flushes `AUDIT_SYNC`, and reboots back to `BootMode::Normal` with BLE `Active` and `GET /api/ota` / `POST /api/ota {"action":"status"}` showing `lastBootOutcome: "upload_timeout"`, `lastBootError: "OTA upload window expired without upload"`, and `lastError` falling back to `lastBootError` across `checkOnBoot` and dai...
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d1eaa3d6] After reconnect in `BootMode::Normal`, `GET /api/ota` reports `otaMaintenanceMode: false`, `lastBootOutcome: "failed"`, `lastBootError: "Signature file required"`, and `lastError: "Signature file required"` (falling back to `lastBootError` whenever no transient `_lastOtaError` is set), and `GET /api/ble/status` confirms BLE returned to `Active` / advertising. All three error fields survive `che...
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Procedures / Recipes

### [docseed-6e9deab4] 3B — Step 2: Explicit Install via Maintenance Boot (`app0` → `app1`): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-b179bc55] 3A — Step 1: Non-Flashing Update Check (`BootMode::Normal`): `curl -i -X POST http://$DEVICE_IP/api/ota/check`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-ce28e859] 4B — Happy Path Pull-OTA (`app1` → `app0`, Version B → Version C): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e36a8976] Trigger `prepareUpload` and query status while in `BootMode::OtaMaintenance`: (`curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'`)
`recipe · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
