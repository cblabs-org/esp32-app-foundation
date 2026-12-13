---
schema_version: 1
wo_id: WO-341.1
pr_id: PR-341
title: Early RTC_NOINIT OtaBootState mailbox and Application maintenance boot allowlist
complexity: architect
status: COMPLETED
allowed_files:
- include/AppFoundation.h
- include/types/BootMode.hpp
- include/interfaces/IOtaMaintenanceModule.hpp
- lib/OtaBootState/library.json
- lib/OtaBootState/OtaBootState.hpp
- lib/OtaBootState/OtaBootState.cpp
- modules/Application/Application.hpp
- modules/Application/Application.cpp
- modules/WifiManager/WifiManager.hpp
- modules/AuthManager/AuthManager.hpp
- modules/AuthManager/AuthManager.cpp
- modules/AuthManager/library.json
- modules/ConfigManager/ConfigManager.hpp
- modules/KeyManager/KeyManager.hpp
- modules/WebServer/WebServer.hpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/library.json
- modules/TimeManager/TimeManager.hpp
- modules/AuditModule/AuditModule.hpp
- modules/LVGLDisplay/LVGLDisplay.hpp
- modules/U8G2Display/U8G2Display.hpp
- modules/Application/library.json
- modules/MCPServer/MCPServer.cpp
- modules/MCPServer/library.json
- modules/HomeAssistant/HomeAssistant.cpp
- modules/HomeAssistant/library.json
- modules/ButtonModule/ButtonModule.cpp
- modules/ButtonModule/library.json
- modules/EncoderModule/EncoderModule.cpp
- modules/EncoderModule/library.json
- lib/DisplayServiceHelper/DisplayServiceHelper.cpp
- lib/DisplayServiceHelper/library.json
- test/stubs/platform/esp_system.h
- test/test_unit/test_otaBootState/test_otaBootState.cpp
- test/test_unit/test_application/test_application.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/
- modules/DataManager/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: 68ed871224f550fa708da9d2b6042cfbf70aa6a8b21f6707b8e48eb189d0b4be
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_0e1c9fd237c9
  commit_sha: 1ae54714bdac9b0c9533e76b76632eb8b536d185
  files_modified:
  - include/AppFoundation.h
  - include/interfaces/IOtaMaintenanceModule.hpp
  - include/types/BootMode.hpp
  - lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  - lib/DisplayServiceHelper/library.json
  - lib/OtaBootState/OtaBootState.cpp
  - lib/OtaBootState/OtaBootState.hpp
  - lib/OtaBootState/library.json
  - modules/Application/Application.cpp
  - modules/Application/Application.hpp
  - modules/Application/library.json
  - modules/AuditModule/AuditModule.hpp
  - modules/AuthManager/AuthManager.cpp
  - modules/AuthManager/AuthManager.hpp
  - modules/AuthManager/library.json
  - modules/ButtonModule/ButtonModule.cpp
  - modules/ButtonModule/library.json
  - modules/ConfigManager/ConfigManager.hpp
  - modules/EncoderModule/EncoderModule.cpp
  - modules/EncoderModule/library.json
  - modules/HomeAssistant/HomeAssistant.cpp
  - modules/HomeAssistant/library.json
  - modules/KeyManager/KeyManager.hpp
  - modules/LVGLDisplay/LVGLDisplay.hpp
  - modules/MCPServer/MCPServer.cpp
  - modules/MCPServer/library.json
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/OTAUpdateManager/library.json
  - modules/TimeManager/TimeManager.hpp
  - modules/U8G2Display/U8G2Display.hpp
  - modules/WebServer/WebServer.hpp
  - modules/WifiManager/WifiManager.hpp
  - test/stubs/platform/esp_system.h
  - test/test_unit/test_application/test_application.cpp
  - test/test_unit/test_otaBootState/test_otaBootState.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/: ============================= 226 passed in 2.17s =============================='
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.1 — Early RTC_NOINIT OtaBootState mailbox and Application maintenance boot allowlist

## 1. Role & Objective

You are executing `WO-341.1` on branch `feat/pr-341-ota-maintenance-boot` for `PR-341`. Your objective is to build the kernel foundation for Dedicated OTA Maintenance Boot (`#341`):
1. Implement `lib/OtaBootState/` (`RTC_NOINIT_ATTR` mailbox with CRC-32, `ESP_RST_SW` check, and immediate one-shot disarm on latch).
2. Define `BootMode` (`include/types/BootMode.hpp`) and `IOtaMaintenanceModule` (`include/interfaces/IOtaMaintenanceModule.hpp`) and export them in `include/AppFoundation.h`.
3. Update `Application` (`modules/Application/`) to latch `BootMode` early, enforce the compile-time `IOtaMaintenanceModule` allowlist in `registerModule<T>()`, and skip `DataManager`, `DataSourceWebContributor`, and `AppTabContributor` in `BootMode::OtaMaintenance`.
4. Tag all allowlisted framework modules with `: public IOtaMaintenanceModule`, guard excluded optional modules (`MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`) + `DisplayServiceHelper` PNG screenshot worker on `OtaMaintenance`, and retain `ApplicationEvents::OTA_PREPARING` in `Application.hpp` until `WO-341.3` removes it (preserving single-WO build greenness while `WO-341.2` hasn't removed references yet).
5. Add comprehensive unit tests in `test/test_unit/test_otaBootState/` and `test/test_unit/test_application/`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify/create ONLY the files listed in `allowed_files` frontmatter above plus Part II (`status`, `completion`, `## Completion Report`) of this `WORKORDER.md`.
- **Do NOT touch `modules/BLEManager/`, `modules/DataManager/`, or `modules/OTAUpdateManager/OTAUpdateManager.cpp`:** Leave `ApplicationEvents::OTA_PREPARING` intact in `modules/Application/Application.hpp` for now so existing callers compile cleanly until `WO-341.2` and `WO-341.3`.
- **Do NOT modify `scripts/deploy_release.py`, `docs/`, or consumer apps.**
- **Newlib-Nano:** Strictly zero `%zu`, `%llu`, or `PRI*64` (use `%u` + `static_cast<unsigned>(...)`).
- **GRAVE-05:** Never store `std::function` members.
- **ADR Interface Placement:** `IOtaMaintenanceModule` and `BootMode` must have zero optional module dependencies (`WITH_*`, NimBLE, LVGL, U8G2, etc.).
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** Use `pio_test` (`test_otaBootState`, `test_application`, `test_otaUpdateManager`, `test_bleManager`, `test_dataManager`, `test_mcpServer`) and `pio_build` (`esp32s3nano`) via MCP tools — never raw `pio` CLI in `run_command`.

## 3. Technical Specification & Checklist

### 3.1 `include/types/BootMode.hpp`, `include/interfaces/IOtaMaintenanceModule.hpp`, `include/AppFoundation.h`
1. Create `include/types/BootMode.hpp`:
   - `enum class BootMode : uint8_t { Normal = 0, OtaMaintenance = 1 };`
2. Create `include/interfaces/IOtaMaintenanceModule.hpp`:
   - Pure empty tag base struct/class `struct IOtaMaintenanceModule { virtual ~IOtaMaintenanceModule() = default; };` (or non-virtual empty tag struct `struct IOtaMaintenanceModule {};` — prefer zero vptr overhead `struct IOtaMaintenanceModule {};` so classes with single or multiple inheritance don't add extra vtables, while `std::is_base_of_v<IOtaMaintenanceModule, T>` works at compile time!). Document Doxygen clearly.
3. Update `include/AppFoundation.h`:
   - Include `"types/BootMode.hpp"` and `"interfaces/IOtaMaintenanceModule.hpp"` alongside the core types and interfaces.

### 3.2 Native Platform Stubs (`test/stubs/platform/esp_system.h`)
1. Extend `test/stubs/platform/esp_system.h` to provide:
   - `typedef enum { ESP_RST_UNKNOWN = 0, ESP_RST_POWERON = 1, ESP_RST_EXT = 2, ESP_RST_SW = 3, ESP_RST_PANIC = 4, ESP_RST_INT_WDT = 5, ESP_RST_TASK_WDT = 6, ESP_RST_WDT = 7, ESP_RST_BROWNOUT = 9 } esp_reset_reason_t;`
   - Inline storage `stub_reset_reason_storage()`, `inline esp_reset_reason_t esp_reset_reason()`, `inline void stub_set_reset_reason(esp_reset_reason_t r)`.
   - `#ifndef RTC_NOINIT_ATTR` -> `#define RTC_NOINIT_ATTR` (empty macro on native host).

### 3.3 `lib/OtaBootState/` (`library.json`, `OtaBootState.hpp`, `OtaBootState.cpp`)
1. Create `lib/OtaBootState/library.json` matching `lib/ConfigManifest/library.json` (`"name": "OtaBootState"`, `"version": "0.1.0"`).
2. Design `OtaBootState` (`OtaBootState.hpp` / `OtaBootState.cpp`) to be completely free of module dependencies (safe to call from `BLEStack.cpp`'s `bleInUse()` pre-`setup()`, `Application`, `OTAUpdateManager`, `MCPServer`, `DisplayServiceHelper`, etc.):
   - `enum class OtaBootIntent : uint8_t { None = 0, PullUpdate = 1, UploadWindow = 2 };`
   - `enum class OtaBootOutcome : uint8_t { None = 0, Failed = 1, WifiTimeout = 2, UploadTimeout = 3 };`
   - Fixed POD structs placed in `RTC_NOINIT_ATTR` (global/namespace storage in `OtaBootState.cpp`):
     - `struct OtaBootRequest` (packed/deterministic layout: `uint32_t magic`, `uint8_t schemaVersion` (`1`), `uint8_t intent`, `uint8_t hasSessionToken`, `uint8_t sessionToken[16]`, `char channel[16]`, `char expectedVersion[32]`, `uint32_t crc32`). Magic = `0x4F544142u` (`"OTAB"`).
     - `struct OtaBootResult` (`uint32_t magic`, `uint8_t schemaVersion` (`1`), `uint8_t outcome`, `int16_t errorCode`, `char message[80]`, `uint32_t crc32`). Magic = `0x4F544152u` (`"OTAR"`).
   - Provide IEEE CRC-32 calculation over all struct bytes preceding `crc32` (standard polynomial `0xEDB88320u`, self-contained ~15 lines in `OtaBootState.cpp`).
   - `struct LatchedState`: `BootMode bootMode`, `OtaBootIntent intent`, `bool hasSessionToken`, `uint8_t sessionToken[16]`, `char channel[16]`, `char expectedVersion[32]`, convenience `bool isOtaMaintenance() const`.
   - `static const LatchedState& latchEarly();`:
     - Idempotent within a single boot using **function-local static storage** (`static LatchedState s_state{}; static bool s_latched = false;` inside `latchEarly()` so C++ static initialization order across translation units like `Application app;` at file scope never races!). Notice: in `resetForTesting()`, expose a helper/reference to the same function-local `s_state`/`s_latched` alongside zeroing the `RTC_NOINIT_ATTR` structs.
     - On first call: checks `esp_reset_reason() == ESP_RST_SW`, validates `magic == kRequestMagic`, `schemaVersion == 1`, `crc32`, and valid `intent` (`PullUpdate` or `UploadWindow`). If valid, populates `LatchedState` (`BootMode::OtaMaintenance`); otherwise sets `BootMode::Normal`.
     - **CRITICAL:** Unconditionally `memset`s the `RTC_NOINIT_ATTR` `OtaBootRequest` buffer to `0` on `latchEarly()` (after copying out `sessionToken`, `channel`, etc., and then clear `LatchedState::sessionToken` too once `AuthManager` consumes it if desired) so any panic, brownout, WDT, or power loss falls back to `BootMode::Normal` on next boot.
   - `static bool armPullUpdate(const char* channel, const char* expectedVersion);`: zeroes any stale `OtaBootResult`, populates `OtaBootRequest` with `PullUpdate` (`hasSessionToken = 0`), computes CRC-32, writes into `RTC_NOINIT_ATTR`.
   - `static bool armUploadWindow(const uint8_t* sessionToken = nullptr, bool hasSessionToken = false);`: zeroes any stale `OtaBootResult`, populates `OtaBootRequest` with `UploadWindow` (and copies 16-byte `sessionToken` if `hasSessionToken && sessionToken != nullptr`), computes CRC-32, writes into `RTC_NOINIT_ATTR`.
   - `static void clearRequest();`: zeroes `OtaBootRequest` in `RTC_NOINIT_ATTR`.
   - `static void writeResult(OtaBootOutcome outcome, int16_t errorCode, const char* message);`: populates `OtaBootResult` in `RTC_NOINIT_ATTR` with magic + CRC-32.
   - `static bool consumeResult(OtaBootOutcome& outcomeOut, int16_t& errorCodeOut, char* msgBuf, size_t msgBufSize);`: validates `esp_reset_reason() == ESP_RST_SW`, `magic`, `schemaVersion`, and `crc32`; copies out fields and unconditionally zeroes `OtaBootResult` in `RTC_NOINIT_ATTR` (returns `true` only if a valid non-`None` result was present).
   - Provide `static void resetForTesting();` (resets `s_latched` and zeroes RTC request/result structs) so native GoogleTests can simulate multiple boots cleanly in one process.

### 3.4 `Application` Boot Mode & Service Allowlist (`modules/Application/Application.hpp` & `.cpp`)
1. In `Application.hpp`:
   - Include `"types/BootMode.hpp"`, `"interfaces/IOtaMaintenanceModule.hpp"`, `"OtaBootState.hpp"`.
   - Add `BootMode _bootMode = BootMode::Normal;` member.
   - Add public accessors:
     - `BootMode getBootMode() const { return _bootMode; }`
     - `bool isOtaMaintenanceBoot() const { return _bootMode == BootMode::OtaMaintenance; }`
   - In `registerModule<T>(T* module)`:
     - Check `if (_bootMode == BootMode::OtaMaintenance)`: allow registration ONLY if `std::is_base_of_v<IOtaMaintenanceModule, T>` OR `std::is_base_of_v<IBootReporter, T>` OR `std::is_base_of_v<IStatusReporter, T>`. If excluded, log `ESP_LOGI("Application", "OTA Maintenance Boot: skipping non-allowlisted module");` (or similar clear log) and `return false;` (without error).
     - Note: When `app.registerModule(...)` is called BEFORE `app.begin(...)` in `main.cpp` (standard lifecycle!), `_bootMode` MUST ALREADY BE LATCHED at `Application` construction or before first `registerModule` call! **Ensure `_bootMode` is initialized via `OtaBootState::latchEarly().bootMode` in `Application`'s default constructor / member initializer** (and re-synced at the start of `Application::begin()` in case a test called `resetForTesting()` + `arm*()` before `app.begin()`). Wait — check test impact: in `Application::begin()` if `_bootMode` is re-latched and changed (e.g. unit test sets `armPullUpdate` then calls `app.begin()`), any modules registered before `begin()` would already be in vectors! So also ensure `OtaBootState::latchEarly()` is called in `Application`'s constructor AND if unit tests call `armPullUpdate` + `resetForTesting()` BEFORE instantiating `Application app;`, `app`'s constructor latches `OtaBootState` before `app.registerModule(...)`! Also in `Application::begin()`, re-sync `_bootMode = OtaBootState::latchEarly().bootMode;` and if `isOtaMaintenanceBoot()` skip `_dataManager.begin()`, `_dataSourceWebContributor`, and `_appTabContributor` cleanly.
   - Tag `Application::PreconditionWebContributor : public IWebContributor, public IOtaMaintenanceModule`. Leave `AppTabContributor` and `DataSourceWebContributor` NOT inheriting `IOtaMaintenanceModule`, and wrap their `registerModule(...)` calls in `Application::begin()` cleanly (checking `!isOtaMaintenanceBoot()`).
2. In `Application::begin()`:
   - Do NOT start `_dataManager.begin()` when `isOtaMaintenanceBoot()` is true.
   - Keep `LogPipeline`, `EventBus`, `LittleFS`, `DeviceCrypto`, `KeyManager`, `ConfigManager`, `AuthManager`, `WifiManager`, `WebServerManager`, `AuditModule`, `PreconditionEngine` (`_wifiPrecondition`, `_redactorPrecondition`), `_preconditionWebContributor`, and display status reporting running.
   - Keep `ApplicationEvents::OTA_PREPARING` intact in `Application.hpp` for now (`WO-341.3` removes it).

### 3.5 Module Allowlist Tagging, Session Continuity, LDF `library.json`, & Excluded-Module Early Guards
1. Inherit `: public IOtaMaintenanceModule` on allowlisted modules:
   - `WifiManager`, `AuthManager`, `ConfigManager`, `KeyManager`, `WebServerManager`, `OTAUpdateManager`, `TimeManager`, `AuditModule`, `LVGLDisplayModule`, `U8G2DisplayModule`.
2. **Auth Session Continuity Across `prepareUpload` Reboot (`modules/AuthManager/AuthManager.hpp` & `.cpp`):**
   - Add `bool copySessionToken(uint8_t out[16]) const;` (returns `true` if `_sessionToken` has at least one non-zero byte and copies 16 bytes into `out`; otherwise `false`).
   - Add `void restoreSessionToken(const uint8_t in[16]);` (copies 16 bytes into `_sessionToken` only if non-all-zero).
   - In `AuthManager::begin(...)`: after loading config, check `const auto& boot = OtaBootState::latchEarly(); if (boot.isOtaMaintenance() && boot.intent == OtaBootIntent::UploadWindow && boot.hasSessionToken) { restoreSessionToken(boot.sessionToken); }` so an already-authenticated portal session cookie remains valid across the `prepareUpload` reboot without forcing a re-login, while unauthenticated callers still fail closed (`401`).
3. **PlatformIO LDF Dependency Wiring:** Add `"OtaBootState": "*"` to `dependencies` in `library.json` (where `dependencies` is declared) for `Application`, `OTAUpdateManager`, `AuthManager`, `MCPServer`, `HomeAssistant`, `ButtonModule`, `EncoderModule`, and `DisplayServiceHelper` so `lib_ldf_mode = deep` (`strict`) on ESP32 and `chain+` on `native` always resolves `OtaBootState` cleanly.
4. Early-return guards in excluded optional modules when `OtaBootState::latchEarly().isOtaMaintenance()` is true:
   - `MCPServer::begin(...)` (`modules/MCPServer/MCPServer.cpp`): skip `_initialized`, tools, and routes.
   - `HomeAssistantModule::begin(Application& app)` (`modules/HomeAssistant/HomeAssistant.cpp`): early return if `app.isOtaMaintenanceBoot()` or `OtaBootState::latchEarly().isOtaMaintenance()`.
   - `ButtonModule::begin(Application& app)` (`modules/ButtonModule/ButtonModule.cpp`): early return on maintenance boot (no FreeRTOS queue / iot_button init).
   - `EncoderModule::begin(Application& app)` (`modules/EncoderModule/EncoderModule.cpp`): early return on maintenance boot (no PCNT init).
   - `DisplayServiceHelper` (`lib/DisplayServiceHelper/DisplayServiceHelper.cpp`): in capture path, skip starting `_executor.begin()` (`DeepStackExecutor` 16 KB worker) and return false if `OtaBootState::latchEarly().isOtaMaintenance()`.

### 3.6 Unit Tests (`test/test_unit/test_otaBootState/test_otaBootState.cpp` & `test/test_unit/test_application/test_application.cpp`)
1. Create `test/test_unit/test_otaBootState/test_otaBootState.cpp` testing:
   - Default `ESP_RST_POWERON` / uninitialized memory latches `BootMode::Normal`.
   - `armPullUpdate("beta", "v1.2.3")` + `ESP_RST_SW` latches `BootMode::OtaMaintenance`, `PullUpdate`, exact channel/version, and **clears request immediately** so a second simulated boot (new `resetForTesting()` without re-arming) returns `BootMode::Normal`.
   - `armUploadWindow(sessionToken, true)` + `ESP_RST_SW` latches `BootMode::OtaMaintenance`, `UploadWindow`, `hasSessionToken`, and exact 16-byte `sessionToken`, and is one-shot (also verify `AuthManager::restoreSessionToken` / `copySessionToken` round-trip or add test in `test_application.cpp`).
   - Non-`ESP_RST_SW` reset reason (e.g. `ESP_RST_PANIC` or `ESP_RST_POWERON`) rejects even a freshly armed request and zeroes it.
   - Corrupted CRC fails closed to `BootMode::Normal`.
   - `writeResult` + `consumeResult` round-trip under `ESP_RST_SW` and one-shot clearing (and rejection under `ESP_RST_POWERON` or corrupted CRC).
2. Add tests in `test/test_unit/test_application/test_application.cpp`:
   - **Important fixture note:** Standalone maintenance-boot tests in `test_application.cpp` must call `OtaBootState::resetForTesting()` + `stub_set_reset_reason(ESP_RST_SW)` + `OtaBootState::arm*()` **before** constructing a local `Application` object (do NOT reuse a `TEST_F` fixture member `Application app;` constructed prior to arming!), and restore `OtaBootState::resetForTesting()` after each test.
   - Verify in `BootMode::OtaMaintenance`, `registerModule()` admits `IOtaMaintenanceModule` instances and `IBootReporter`/`IStatusReporter`, and skips non-allowlisted `ITickable`/`IWebContributor`/`IMCPContributor`/`IDataSource`/`IPreconditionContributor` mock modules without touching them during `tick()`.
   - `DataManager`, `DataSourceWebContributor`, and `AppTabContributor` are not registered/activated in `BootMode::OtaMaintenance`.

## 4. Verification Before `pa_wo_verify`

1. Run `pio_test` (`environment: "native"`, test filters: `test_unit/test_otaBootState`, `test_unit/test_application`, `test_unit/test_bleManager`, `test_unit/test_otaUpdateManager`, `test_unit/test_dataManager`, `test_unit/test_mcpServer`) and confirm all pass.
2. Run `pio_build` (`environment: "esp32s3nano"`) via MCP tool to verify ESP-IDF/Arduino compilation succeeds.
3. Run `pa_wo_verify` (`wo_id: "WO-341.1"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->
Status: `COMPLETED` (verified by PA after `pa-engineer` implementation)

### Implemented Scope
All 35 `allowed_files` for `WO-341.1` have been implemented:
- `include/types/BootMode.hpp`, `include/interfaces/IOtaMaintenanceModule.hpp`, `include/AppFoundation.h`
- `test/stubs/platform/esp_system.h` (`esp_reset_reason_t`, `esp_reset_reason()`, `stub_set_reset_reason()`, `RTC_NOINIT_ATTR`)
- `lib/OtaBootState/` (`library.json`, `OtaBootState.hpp`, `OtaBootState.cpp` — `RTC_NOINIT_ATTR` mailbox, IEEE CRC-32, `ESP_RST_SW` check, immediate one-shot disarm, `OtaBootResult` persistence)
- `modules/Application/Application.hpp`, `modules/Application/Application.cpp`, `modules/Application/library.json` (early `BootMode` latch, `IOtaMaintenanceModule` / `IBootReporter` / `IStatusReporter` filtering in `registerModule<T>()`, skipping `DataManager`, `DataSourceWebContributor`, and `AppTabContributor` in `OtaMaintenance`, keeping `ApplicationEvents::OTA_PREPARING` intact)
- `modules/AuthManager/AuthManager.hpp`, `modules/AuthManager/AuthManager.cpp`, `modules/AuthManager/library.json` (`copySessionToken()`, `restoreSessionToken()`, session continuity in `begin()`)
- Allowlist `: public IOtaMaintenanceModule` added to `WifiManager`, `ConfigManager`, `KeyManager`, `WebServerManager`, `OTAUpdateManager`, `TimeManager`, `AuditModule`, `LVGLDisplayModule`, `U8G2DisplayModule`
- Early-return maintenance-boot guards added to `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, and `DisplayServiceHelper` + `"OtaBootState": "*"` in all 8 `library.json` files
- Unit tests added in `test/test_unit/test_otaBootState/test_otaBootState.cpp` and `test/test_unit/test_application/test_application.cpp`

### Verification Run
- `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && pytest scripts/tests/`: **PASSED** (0 printf violations, 0 include/boundary violations, 226 pytest passed).
- `pio_test` (`native`: `test_unit/test_otaBootState`, `test_unit/test_application`, `test_unit/test_bleManager`, `test_unit/test_otaUpdateManager`, `test_unit/test_dataManager`, `test_unit/test_mcpServer`): **PASSED** (all 6 suites passed via `pio-antigravity_pio`).
- `pio_build` (`esp32s3nano`): **PASSED** (RAM: 61224 bytes, Flash: 1386471 bytes).
