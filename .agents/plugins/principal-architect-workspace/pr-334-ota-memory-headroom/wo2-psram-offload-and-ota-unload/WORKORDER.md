---
schema_version: 1
wo_id: WO-334.2
pr_id: PR-334
title: ESP32-S3 PSRAM TLS/lwIP offload (#321) and OTA_PREPARING unload/teardown coordinator
  (#230)
complexity: architect
status: PENDING
allowed_files:
- hardware/esp32s3nano/sdkconfig.defaults
- hardware/crowpanel-128-rotary/sdkconfig.defaults
- modules/Application/Application.hpp
- modules/Application/Application.cpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- modules/DataManager/DataManager.hpp
- modules/DataManager/DataManager.cpp
- modules/BLEManager/BLETypes.hpp
- modules/BLEManager/BLEManager.hpp
- modules/BLEManager/BLEManager.cpp
- test/stubs/platform/esp_heap_caps.h
- test/stubs/platform/esp_system.h
- test/stubs/platform/esp_bt.h
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/README.md
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: b40fef9e78b776c2290a30dd6088bf9791fa783fc62a270035bdc7bae9150328
completion: null
---

# WO-334.2 — ESP32-S3 PSRAM TLS/lwIP offload (#321) and OTA_PREPARING unload/teardown coordinator (#230)

## 1. Role & Objective

You are executing `WO-334.2` on branch `feat/pr-334-ota-memory-headroom` for `PR-334` (`prog-ota-stabilisation`). Your objective is to:
1. Enable ESP32-S3 PSRAM TLS & WiFi/lwIP dynamic buffer offloading (`#321`) while preserving internal DRAM stacks for SPI flash XIP-cache safety.
2. Implement the `#230` OTA memory-preparation coordinator (`ApplicationEvents::OTA_PREPARING`, `OTAUpdateManager` prepare/abort publishing, `DataManager` worker pause + TLS buffer release/resume, and `BLEManager` configurable `Pause` vs `FullTeardown` mode with `BLEStack::deinit()` + `esp_bt_mem_release(ESP_BT_MODE_BTDM)` and safe recovery reboot on OTA abort after BT controller release).

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `modules/BLEManager/README.md`, `docs/design_specification.md`, `README.md`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Unit Test Header Isolation:** `modules/BLEManager/BLEManager.cpp` does NOT `#include "Application.hpp"` under `#ifdef UNIT_TEST`. Any `ApplicationEvents::OTA_PREPARING` / `OtaPreparingPayload` added to `Application.hpp` MUST be mirrored in `BLEManager.cpp`'s `#ifdef UNIT_TEST` block!
- **SPI Flash Cache Safety:** Never move `httpd`, `ota_worker`, `DataManager`, `Audit`, or `loopTask` stacks into PSRAM, and keep `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` intact.
- **Newlib-Nano & GRAVE-05:** Strictly zero `%zu`/`%llu`/`PRI*64` and zero `std::function` members.
- **ArduinoJson v7 `char[N]` Rule:** Cast stack `char[N]` buffers with `static_cast<const char*>(...)` when assigning to `JsonDocument`/`JsonObject`.
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`) for all GoogleTests and builds. Never run raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 ESP32-S3 PSRAM TLS/lwIP Offload (`#321`)
1. In `hardware/esp32s3nano/sdkconfig.defaults` and `hardware/crowpanel-128-rotary/sdkconfig.defaults`, add:
   ```ini
   # Offload WiFi/lwIP buffers and mbedTLS dynamic allocations to PSRAM on ESP32-S3,
   # reclaiming internal DRAM while keeping NimBLE and flash-writing task stacks
   # strictly in internal DRAM for SPI XIP-cache safety (#321).
   CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y
   CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y
   ```
2. In `modules/Application/Application.cpp`:
   - In `Application::_reportHeap()`, log internal DRAM free (`MALLOC_CAP_INTERNAL`), largest contiguous internal DRAM block (`heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)`), and PSRAM free (`MALLOC_CAP_SPIRAM`) alongside total 8-bit heap so boot telemetry clearly surfaces DRAM/PSRAM headroom.

### 3.2 `ApplicationEvents::OTA_PREPARING` (`modules/Application/Application.hpp`)
1. Under `#ifdef WITH_OTA`, add:
   ```cpp
   /// @brief Published when a confirmed OTA download/upload cycle prepares or aborts.
   /// Payload: const OtaPreparingPayload*
   constexpr const char* OTA_PREPARING = "ota.preparing";

   struct OtaPreparingPayload {
       bool preparing; ///< true = OTA confirmed/starting (release heavy resources); false = aborted/failed (resume)
   };
   ```
2. Under the `#else` block in `ApplicationEvents`, add compile-time error sentinels `OTA_PREPARING_requires_WITH_OTA` and `OtaPreparingPayload_requires_WITH_OTA` matching `OTA_PROGRESS`.

### 3.3 `OTAUpdateManager` Prepare/Abort Lifecycle (`modules/OTAUpdateManager/OTAUpdateManager.hpp` & `.cpp`)
1. In `OTAUpdateManager.hpp`, declare layout-compatible `struct OTAPreparingEvent { bool preparing; };` and add ring buffer + tracking state:
   - `static constexpr size_t OTA_PREPARING_RING_SIZE = 4;`
   - `OTAPreparingEvent _preparingRing[OTA_PREPARING_RING_SIZE]{};`
   - `size_t _preparingRingHead = 0;`
   - `bool _otaPreparingActive = false;` (protected by `_stateMutex`)
   - `void publishPreparing_(bool preparing);`
2. In `OTAUpdateManager.cpp`:
   - Add `static_assert` verifying `sizeof(OTAPreparingEvent) == sizeof(ApplicationEvents::OtaPreparingPayload)` and `offsetof(OTAPreparingEvent, preparing) == offsetof(ApplicationEvents::OtaPreparingPayload, preparing)`.
   - Implement `publishPreparing_(bool preparing)`:
     - Under `_stateMutex`: if `preparing == _otaPreparingActive`, return (idempotent guard); set `_otaPreparingActive = preparing`, write `_preparingRing[_preparingRingHead].preparing = preparing`, advance `_preparingRingHead`, snapshot `bus = _eventBus` and `payloadPtr`.
     - Release `_stateMutex`, then publish `bus->publish(ApplicationEvents::OTA_PREPARING, payloadPtr)`.
   - In `performUpdateTask()`:
     - Call `publishPreparing_(true)` AFTER manifest verification, version/security checks, board asset resolution, and deferral veto check succeed (right when entering `OTAState::Downloading`, before Step 5/6/7 `FrameworkSecureClient` / TLS allocations).
     - On `ESP_PLATFORM`, call `delay(150)` (outside `_stateMutex` and outside TWDT) after `publishPreparing_(true)` so `EventBus` subscribers (`DataManager`, `BLEManager`) can release buffers before `FrameworkSecureClient` + TLS handshake allocate.
     - On EVERY failure exit after `publishPreparing_(true)` (verifier init failure, `FrameworkSecureClient` alloc failure, signature fetch failure, `downloadAndFlash` failure), call `publishPreparing_(false)`. Do NOT call `publishPreparing_(false)` on success (device reboots).
   - In `handleSignedUpload()` / `finaliseSignedUpload()` / `tick()` (30s upload timeout):
     - In `handleSignedUpload()` at `index == 0`, call `publishPreparing_(true)` once pre-flight checks (`otaPublicKey`, verifier init, `0xE9` magic byte) pass, right before `Update.begin(UPDATE_SIZE_UNKNOWN)`.
     - Call `publishPreparing_(false)` if `Update.begin()` fails, if `Update.write()` fails, if `finaliseSignedUpload()` aborts or fails (`binSize == 0`, missing sig, bad sig, `Update.end()` fail), or if `tick()` times out the stalled upload at 30s. Do NOT call `publishPreparing_(false)` on `finaliseSignedUpload()` success (device reboots).

### 3.4 `DataManager` Pause & Idle TLS Buffer Release (`modules/DataManager/DataManager.hpp` & `.cpp`)
1. In `DataManager.hpp` & `DataManager.cpp`:
   - Under `#ifdef WITH_OTA`: add `static void _onOtaPreparing(const char* topic, const void* payload, void* ctx);` and `bool _otaPreparingSubscribed = false;` (or unsubscribe from old `_eventBus` in `setEventBus()` and in `~DataManager()`).
   - Add `std::atomic<bool> _otaPaused{false};` and public `bool isOtaPaused() const { return _otaPaused.load(); }`, plus `bool hasSecureClientForTest() const` (or `setOtaPausedForTesting(bool)`).
   - In `setEventBus(EventBus* bus)`:
     - If `_eventBus` was already subscribed, unsubscribe `_onOtaPreparing` first.
     - Store `_eventBus = bus;` and if `_eventBus != nullptr`, subscribe `_eventBus->subscribe(ApplicationEvents::OTA_PREPARING, _onOtaPreparing, this);` (under `#ifdef WITH_OTA`).
     - Also unsubscribe in `~DataManager()` if `_eventBus != nullptr` (under `#ifdef WITH_OTA`).
   - In `_onOtaPreparing`:
     - Extract `const auto* p = static_cast<const ApplicationEvents::OtaPreparingPayload*>(payload);`
     - Set `_otaPaused.store(p->preparing);` and if `_workerTask` is non-null, call `xTaskNotifyGive(_workerTask)` so the worker task wakes immediately to release/resume!
   - Helper `releaseIdleClients_()` / `ensureClients_()` on `ESP_PLATFORM` (called ONLY from worker task context — `executeLoop()` / `drainJobs()` — so there is zero concurrent access with in-flight fetches!):
     - When `_otaPaused.load()` is `true`:
       - In `executeLoop()`: call `releaseIdleClients_()` (`if (_secureClient) { _secureClient->stop(); delete _secureClient; _secureClient = nullptr; } if (_plainClient) { _plainClient->stop(); }`) and return early without running any scheduled or priority fetch!
       - In `drainJobs()`: if `_otaPaused.load()` is `true`, return early without draining jobs during OTA.
     - When `_otaPaused.load()` is `false`:
       - Before executing a fetch in `executeLoop()` or a TLS job in `drainJobs()`, if `_secureClient == nullptr`, allocate `_secureClient = new (std::nothrow) FrameworkSecureClient(); if (_secureClient) _secureClient->useDefaultCertBundle();` (clean resume after OTA failure/abort!).

### 3.5 `BLEManager` Configurable OTA Memory-Liberation Mode (`Pause` vs `FullTeardown`)
1. In `modules/BLEManager/BLETypes.hpp`:
   - Add:
     ```cpp
     enum class BLEOtaMode : uint8_t {
         Pause = 0,     ///< Pause advertising/scanning and disconnect peers; keep NimBLE initialized
         FullTeardown   ///< Deinit NimBLE + release BT controller DRAM when internal DRAM < threshold
     };
     ```
2. In `modules/BLEManager/BLEManager.hpp` & `.cpp`:
   - In `BLEConfig`:
     - `BLEOtaMode otaMode = BLEOtaMode::Pause;`
     - `uint32_t otaTeardownThresholdBytes = 81920;` (80 KB configurable threshold; `0` means always teardown in `FullTeardown` mode)
   - Add public setters/accessors:
     - `void setOtaMode(BLEOtaMode mode);` (takes `lockState()`)
     - `void setOtaTeardownThresholdBytes(uint32_t bytes);` (takes `lockState()`)
     - `bool isOtaBtMemReleased() const { return _otaBtMemReleased; }`
     - `bool wasOtaRecoveryRebootTriggered() const { return _otaRecoveryRebootTriggered; }`
     - `void handleOtaPreparingForTesting(bool preparing);`
   - In `applyConfig()`, `serializeConfig()`, `resetConfig()`:
     - Persist `"otaMode"` (`"pause"` / `"full_teardown"`; accept `"Pause"`, `"pause"`, `"FullTeardown"`, `"full_teardown"`, `"fullTeardown"` on read) and `"otaTeardownThresholdBytes"`.
   - Mirror `ApplicationEvents::OTA_PREPARING` and `ApplicationEvents::OtaPreparingPayload` in `BLEManager.cpp`'s `#ifdef UNIT_TEST` block.
   - In `BLEManager::begin(Application& app)` under `#ifdef WITH_OTA`: subscribe to `ApplicationEvents::OTA_PREPARING` (`_onOtaPreparing`) in addition to `ApplicationEvents::OTA_PROGRESS`.
   - In `centralWorkerTask`: set an atomic `mgr->_workerRunning.store(false)` (or `_workerExited.store(true)`) right before `vTaskDelete(nullptr);` on `WorkerCommand::Type::Shutdown`.
   - In `BLEManager::tick()`:
     - Handle BOTH `_pendingOtaPreparing` (atomic `OTA_PREPARING` handoff) and `_pendingOtaEvent` (`OTA_PROGRESS` fallback/sync handoff):
       - On prepare/start (`preparing == true` or `!complete`):
         - Check `if (!_otaPaused && !_otaBtMemReleased)`:
           - Compute `size_t freeDram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);`
           - If `_config.otaMode == BLEOtaMode::FullTeardown && (_config.otaTeardownThresholdBytes == 0 || freeDram < _config.otaTeardownThresholdBytes)`:
             run `performOtaFullTeardown_()`:
             1. If `_state == State::Active`, call `pause("ota")`.
             2. On `ESP_PLATFORM`, if `_workerTask != nullptr`, send `WorkerCommand::Type::Shutdown`, wait briefly (up to ~500 ms polling `_workerExited.load()` with `delay(10)`) for worker exit, clear `_workerTask = nullptr`.
             3. Call `_stack.deinit();`
             4. Call `esp_bt_mem_release(ESP_BT_MODE_BTDM);` (include `<esp_bt.h>` — works on both hardware and native via `test/stubs/platform/esp_bt.h`!)
             5. Set `_otaBtMemReleased = true; _otaPaused = true; _state = State::Disabled;` and `publishState(_state, "ota_teardown");`.
           - Else if `_state == State::Active`:
             `_otaPaused = true; pause("ota");`.
       - On abort/failure (`preparing == false` or `(complete && !success)`):
         - If `_otaBtMemReleased`:
           - NEVER call `resume()` or `_stack.init()`!
           - Log error/warning (`"OTA aborted after permanent BT controller memory release — triggering safe recovery reboot"`), set `_otaRecoveryRebootTriggered = true`, and call `esp_restart()` (after `delay(100)` on `ESP_PLATFORM`).
         - Else if `_otaPaused`:
           - `_otaPaused = false; resume();`.
     - Guard Step 2 (`if (_state == State::Idle ...)`) and `BLEManager::resume()` with `!_otaBtMemReleased` so BLE never attempts to re-init after `esp_bt_mem_release`.

### 3.6 Native Test Stubs
- `test/stubs/platform/esp_heap_caps.h`: add `stub_set_free_internal_dram(size_t)` and `stub_reset_heap_caps()` (defaulting `MALLOC_CAP_INTERNAL` free size to `200000` when not overridden).
- `test/stubs/platform/esp_system.h`: track `esp_restart()` call count via `stub_esp_restart_count()` and `stub_reset_esp_restart_count()`.
- `test/stubs/platform/esp_bt.h`: create stub declaring `esp_bt_mode_t` (`ESP_BT_MODE_BTDM`), `esp_bt_mem_release(esp_bt_mode_t)`, `stub_bt_mem_release_count()`, and `stub_reset_bt_mem_release_count()`.

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` — must exit 0.
2. Run native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) for:
   - `test_otaUpdateManager`
   - `test_bleManager`
   - `test_dataManager`
   - `test_application`
   - `test_mcpServer`
   All must pass 100%.
3. Compile via `pio_build`: `esp32s3nano`, `esp32s3nano_ble`, `crowpanel-128-rotary`, `esp32dev`.
4. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, and run `pa wo verify WO-334.2`.

---

## Completion Report
<!-- Populated by Tier 3 Engineer upon completion -->
