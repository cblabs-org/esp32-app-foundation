# ADR: Unified Dedicated OTA Maintenance Boot (`#341`)

## Status

Accepted

## Context

Over-the-air (OTA) firmware updates on ESP32 and ESP32-S3 targets previously ran inside the full application runtime alongside NimBLE (`BLEManager`), background data workers (`DataManager`), and consumer modules. That architecture failed along three coupled axes:

1. **Runtime NimBLE teardown fragility (`#339`, `#340`, `#342`):** Reclaiming Bluetooth memory at runtime (`BLEOtaMode::FullTeardown` via `BLEStack::deinit()` / `NimBLEDevice::deinit()` / `esp_bt_mem_release()`) required hot-unplugging NimBLE across four concurrent execution contexts (`loopTask`, `ble_worker`, the Core 0 NimBLE host task, and `ota_worker` / `httpd`). Even with bounded connect timeouts and cancellation, tearing down an active BLE host at runtime caused deadlocks, memory-pool asserts, and characteristic/callback use-after-free hazards.
2. **Internal DRAM fragmentation on non-PSRAM boards:** After days or weeks of uptime, freeing scattered BLE/TLS allocations around live `httpd`, `lwIP`, and JSON heap blocks left internal DRAM fragmented. A contiguous 16 KB `ota_worker` stack or ~40–50 KB TLS handshake buffer could still fail allocation even when total free heap looked adequate.
3. **SPI XIP flash cache constraints:** Calling `esp_ota_write` disables the SPI flash/PSRAM XIP cache. All flash-writing task stacks (`ota_worker`, `httpd`, `Audit`, `loopTask`), ISRs, and NimBLE controller DMA must reside in internal DRAM simultaneously when BLE and OTA coexist in the same boot.
4. **Split code paths:** Supporting both `BLEOtaMode::Pause` and `BLEOtaMode::FullTeardown` (or conditional low-DRAM reboots) doubled OTA test surface and meant PSRAM development boards rarely exercised the DRAM-recovery path used on constrained non-PSRAM field boards.

## Decision

Every firmware update — both **GitHub Pull-OTA** and **Manual Signed Upload**, across both PSRAM and non-PSRAM boards — executes in a **single universal Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`)**. Normal runtime (`BootMode::Normal`) **never** erases or writes OTA flash partitions.

### 1. Boot Modes & Pre-`setup()` One-Shot Mailbox (`OtaBootState`)

- `include/types/BootMode.hpp` defines `enum class BootMode : uint8_t { Normal = 0, OtaMaintenance = 1 }`.
- `lib/OtaBootState/` provides a zero-module-dependency `RTC_NOINIT_ATTR` mailbox (`OtaBootRequest` + `OtaBootResult`) with magic words (`0x4F544142` `"OTAB"` / `0x4F544152` `"OTAR"`), `schemaVersion = 1`, and IEEE CRC-32 validation (zero flash/NVS wear).
- **Impossible-to-bootloop invariant:** `OtaBootState::latchEarly()` validates `esp_reset_reason() == ESP_RST_SW`, magic, schema version, CRC-32, and `OtaBootIntent` (`PullUpdate` or `UploadWindow`), copies the payload into BSS `OtaBootState::LatchedState`, and **unconditionally zeroes `OtaBootRequest` in `RTC_NOINIT_ATTR` immediately**. Any panic, watchdog reset, brownout, or power loss thereafter automatically boots into `BootMode::Normal`.
- **Early BT controller DRAM release:** In `modules/BLEManager/BLEStack.cpp`, `extern "C" bool bleInUse(void)` returns `!OtaBootState::latchEarly().isOtaMaintenance()`. Because Arduino's `initArduino()` calls `bleInUse()` before initializing the sketch heap, returning `false` releases the ~35–40 KB BT controller ROM data/BSS directly into the virgin boot heap pre-`setup()` without any runtime `esp_bt_mem_release()` call. Together with skipping NimBLE host/worker allocations, maintenance boot gains ~70–75 KB of contiguous internal DRAM.

### 2. Compile-Time Allowlist Filtering (`IOtaMaintenanceModule`)

- `include/interfaces/IOtaMaintenanceModule.hpp` (exported via `include/AppFoundation.h`) defines an empty non-virtual tag struct `struct IOtaMaintenanceModule {};` satisfying all three rules of [adr-interface-placement.md](adr-interface-placement.md).
- `Application::registerModule<T>()` filters registrations in `BootMode::OtaMaintenance` using `std::is_base_of_v<IOtaMaintenanceModule, T>` (plus `IBootReporter` and `IStatusReporter`), skipping consumer modules, consumer preconditions, web tabs/routes, MCP tools, and `IDataSource` workers automatically without requiring consumer `main.cpp` rewrites.
- Excluded optional framework subsystems (`BLEManager`, `DataManager`, `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, `DisplayServiceHelper` screenshot worker) short-circuit initialization cleanly when `OtaBootState::latchEarly().isOtaMaintenance()` or `app.isOtaMaintenanceBoot()` is true.
- `ConfigManifest::snapshotActiveToPrevious()` preserves all on-disk module slots read from `/config_manifest.json` even though consumer `IConfigurable`s are not loaded in RAM.
- `AuthManager::begin()` restores an active portal session's 16-byte `_sessionToken` across a `prepareUpload` reboot (`OtaBootIntent::UploadWindow`) and immediately scrubs the latched token via `OtaBootState::clearLatchedSessionToken()`.

### 3. Unified OTA Lifecycle & Normal-Boot Gate (`OTAUpdateManager`, `ota.js`)

- **Normal Boot (`BootMode::Normal`):**
  - `checkForUpdate()` remains read-only (~2–4 KB signed manifest check).
  - `tick()` auto-checks (`autoCheck` / `checkOnBoot` / `checkHour`) and uncached `checkGithub` / `install` API triggers run manifest-check-only on `ota_worker` and arm `OtaBootState::armPullUpdate()` + `esp_restart()` only when an update is confirmed and not vetoed by `_deferralCheck`. Cached `install` arms immediately (`HTTP 202 {"status":"rebooting_for_ota"}`) and restarts.
  - `POST /api/ota {"action":"prepareUpload"}` checks `_deferralCheck` (HTTP `409` if deferred), arms `OtaBootState::armUploadWindow()` with the active `AuthManager` session token (if any), responds `HTTP 202 {"status":"rebooting_for_upload","timeoutSec":120}`, and calls `esp_restart()`.
  - Direct `POST /api/ota/upload` in `BootMode::Normal` fails closed with `HTTP 409 Conflict` (`{"status":"error","code":"ota_boot_required","msg":"Call POST /api/ota {\"action\":\"prepareUpload\"} first"}`) before touching `Update.begin()`.
  - `OTAUpdateManager::begin()` consumes any pending `OtaBootResult` via `OtaBootState::consumeResult()` into `OTAState::Error` and `_lastOtaError`.
- **Maintenance Boot (`BootMode::OtaMaintenance`):**
  - `OTAUpdateManager::markAppValid()` is a no-op so an unverified firmware image or `Golden` config manifest is never blessed by a maintenance boot.
  - `GET /api/ota` and `POST /api/ota {"action":"status"}` expose `otaMaintenanceMode`, `otaBootIntent` (`"none"`, `"pull"`, `"upload"`), and `uploadWindowRemainingSec`.
  - `PullUpdate` waits up to **45 s** (`OTA_MAINT_WIFI_TIMEOUT_MS = 45000`) for Wi-Fi STA, then downloads, verifies (`Gate 1/2/3`, RSA-2048, SHA-256, `SECURITY_VERSION`), flashes, and reboots into `BootMode::Normal` on the new partition.
  - `UploadWindow` keeps the signed upload window open for **120 s** (`OTA_MAINT_UPLOAD_WINDOW_MS = 120000`) of idle time (plus the existing 30 s mid-upload chunk-stall guard).
  - Any failure, verification rejection, or timeout in maintenance boot calls `failMaintenanceBoot_()`, writing `OtaBootResult` (`Failed`, `WifiTimeout`, or `UploadTimeout`), flushing `AUDIT_SYNC`, and restarting into `BootMode::Normal`.
  - `ota.js` automates `prepareUpload` → polling `GET /api/ota` (`otaMaintenanceMode: true`) → XHR multipart `POST /api/ota/upload` from a single **Upload Firmware** click.
- **Normal-runtime central client hygiene retained from PR `#342`:** `BLEStack` enforces bounded `NimBLEClient` connection attempts (`setConnectTimeout(5000)`, `setConnectRetries(0)`) and lock-free `abortActiveCentralOps()` during `BLEManager::forget()` / `pause()`.

## Alternatives Considered

### Alternative 1: Runtime `BLEOtaMode::FullTeardown` (`#230`)

Hot-unplugging NimBLE and calling `esp_bt_mem_release(ESP_BT_MODE_BTDM)` at runtime was rejected because:
- It requires cross-task teardown synchronization across four FreeRTOS tasks and exposes NimBLE host/controller race windows (`#340`).
- Reclaiming memory mid-uptime still leaves a fragmented heap around long-lived `httpd`/`lwIP` allocations.
- Any abort after teardown required a recovery reboot anyway.

### Alternative 2: Conditional Low-DRAM Reboot

Rebooting into maintenance mode only when `dram_free` drops below a threshold was rejected because:
- It keeps `Normal-Boot OTA` concurrency hazards alive whenever DRAM is above threshold.
- It doubles the OTA code paths, meaning PSRAM development boards would rarely exercise the maintenance-boot handoff relied upon by constrained non-PSRAM boards.

## Consequences

- **Removed runtime teardown complexity:** Deletes runtime `BLEManager::performOtaFullTeardown_()`, `WorkerCommand::Type::Shutdown`, OTA-triggered `NimBLEDevice::deinit()` / `esp_bt_mem_release(ESP_BT_MODE_BTDM)` calls, `BLEOtaMode` (`Pause` / `FullTeardown`), `otaTeardownThresholdBytes`, `ApplicationEvents::OTA_PREPARING`, and `DataManager` OTA pause/client-teardown logic (`BLEStack::deinit()` remains defined solely for `~BLEStack()`). Legacy `"otaMode"` and `"otaTeardownThresholdBytes"` keys in `/config/mod/ble.json` are silently ignored for backwards-compatible config loading.
- **Brief reboot handoff before flashing:** Both Pull-OTA and Manual Signed Upload incur one fast soft reboot (~2–3 s) into `BootMode::OtaMaintenance` before flashing, and one reboot into `BootMode::Normal` after flashing (or failure/timeout).
- **Predictable memory & security invariants:** Every flash write runs with a virgin boot heap, zero BLE tasks, full `AuthManager` / `KeyManager` / RSA-2048 / SHA-256 / `SECURITY_VERSION` enforcement, and A/B blessing deferred strictly to `BootMode::Normal`.

## Module Allowlist (`BootMode::OtaMaintenance`)

| Subsystem / Module | Status in `OtaMaintenance` | Mechanism & Rationale |
| :--- | :--- | :--- |
| `LogPipeline` + `Redactor` | **Included** | Core boot step in `Application::begin()`; secret redaction remains active. |
| `EventBus` | **Included** | Delivers Wi-Fi → Auth/Portal events and `ota.progress` → Display updates. |
| `LittleFS` + `ConfigManager` | **Included** (`IOtaMaintenanceModule`) | Mounts `/config` & `/littlefs`; `ConfigManifest` preserves all on-disk slots across `snapshotActiveToPrevious()`. |
| `DeviceCrypto` + `KeyManager` + `AuthManager` | **Included** (`IOtaMaintenanceModule`) | Decrypts credentials and enforces JWT / PAT / restored portal session auth. |
| `WifiManager` | **Included** (`IOtaMaintenanceModule`) | Connects STA or raises Setup/Fallback AP so portal uploads always remain reachable. |
| `OTAUpdateManager` | **Included** (`IOtaMaintenanceModule`) | Runs `PullUpdate` / `UploadWindow`, cryptographic verification, and flash writes; `markAppValid()` is suppressed. |
| `WebServerManager` | **Included** (`IOtaMaintenanceModule`) | Serves core system/auth routes, Portal UI, and `/api/ota*`. |
| `PreconditionWebContributor` | **Included** (`IOtaMaintenanceModule`) | Exposes `/api/preconditions` alongside `WifiPreconditionContributor` and `RedactorPreconditionContributor`. |
| `TimeManager` (`WITH_TIME`) | **Included** (`IOtaMaintenanceModule`) | Lightweight lwIP SNTP for X.509 certificate validity when RTC is unsynced. |
| `AuditModule` (`WITH_AUDIT`) | **Included** (`IOtaMaintenanceModule`) | Flushes `AUDIT_SYNC` records before reboots. |
| `LVGLDisplayModule` / `U8G2GLDisplayModule` *(renamed/replaced `U8G2DisplayModule` in `PR-381`)* | **Included (UI Only)** (`IOtaMaintenanceModule`) | Displays boot/OTA progress (`DisplayServiceHelper` skips `DeepStackExecutor` screenshot worker). |
| `BLEManager` (`WITH_BLE`) | **Excluded** | `bleInUse()` returns `false` pre-`setup()`; `BLEManager::begin()` sets `State::Disabled` and returns. |
| `DataManager` + `IDataSource`s | **Excluded** | `Application::begin()` and `DataManager::begin()` skip worker task & TLS client allocation; `DataSourceWebContributor` excluded. |
| `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule` | **Excluded** | Not tagged with `IOtaMaintenanceModule`; `begin()` guards prevent background tasks or hardware input callbacks during flash writes. |
| Consumer App Modules & `AppTabContributor` | **Excluded** | Filtered automatically by `Application::registerModule<T>()`; consumer preconditions and tabs cannot block or touch unstarted modules. |
