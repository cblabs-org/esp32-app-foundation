---
schema_version: 1
charter:
  pr_id: PR-341
  programme_id: prog-dhcp-ntp-timezone
  slug: pr-341-ota-maintenance-boot
  title: 'feat(ota,boot,ble): unified Dedicated OTA Maintenance Boot replacing runtime
    BLE teardown (Resolves #341, #340)'
  branch: feat/pr-341-ota-maintenance-boot
  base_branch: main
  depends_on: []
  allowed_modules:
  - include/AppFoundation.h
  - include/types/BootMode.hpp
  - include/interfaces/IOtaMaintenanceModule.hpp
  - include/portal_assets/ota_js.hpp
  - lib/DisplayServiceHelper/
  - lib/OtaBootState/
  - modules/Application/
  - modules/WifiManager/
  - modules/AuthManager/
  - modules/ConfigManager/
  - modules/KeyManager/
  - modules/WebServer/
  - modules/OTAUpdateManager/
  - modules/TimeManager/
  - modules/AuditModule/
  - modules/LVGLDisplay/
  - modules/U8G2Display/
  - modules/BLEManager/
  - modules/DataManager/
  - modules/MCPServer/
  - modules/HomeAssistant/
  - modules/ButtonModule/
  - modules/EncoderModule/
  - test/stubs/
  - test/test_unit/test_otaBootState/
  - test/test_unit/test_application/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_bleManager/
  - test/test_unit/test_dataManager/
  - test/test_hardware/test_ble_ota/
  - test/web/
  - docs/developer/adr/adr-ota-maintenance-boot.md
  - docs/developer/ota-update-system.md
  - docs/developer/bluetooth.md
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/architecture-overview.md
  - docs/developer/performance-guide.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: dd10d9ac60a385d6fb11b1f24544fc3789b2ec74c32d0d1f643b3e2749bfc283
status: STAGED_FOR_AUDIT
approved_at: '2026-12-13T13:17:27.056047Z'
github_pr: null
work_orders:
- id: WO-341.1
  slug: wo1-ota-boot-state-and-app-manifest
  title: Early RTC_NOINIT OtaBootState mailbox and Application maintenance boot allowlist
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: 1ae54714bdac9b0c9533e76b76632eb8b536d185
- id: WO-341.2
  slug: wo2-ble-cleanup-and-early-release
  title: Early BT DRAM release and removal of runtime BLE/DataManager OTA teardown
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: d79b5d2477d53be5107d4e24ba4cd291ae2cb842
- id: WO-341.3
  slug: wo3-ota-maintenance-driver-and-portal
  title: OTAUpdateManager maintenance boot driver, 409 Normal-boot upload gate, and
    Web Portal ota.js automation
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: 4388e8ca7745c8263dfedaa73227befa21b0a7d0
- id: WO-341.4
  slug: wo4-adr-docs-and-hardware-tests
  title: Architecture Decision Record, developer docs sync, hardware test update,
    and full verification floor
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 59af89906493cef9204844d3143c43e847a3cc35
- id: WO-341.5
  slug: wo5-audit-polish
  title: Audit Round 1 polish fixes (ota.js idle maintenance guard, install 403 availability
    preservation, ADR wording)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: f10f9d7d65bf405faaa0f86287da92f82cb4a636
---

# PR-341 — feat(ota,boot,ble): unified Dedicated OTA Maintenance Boot replacing runtime BLE teardown (Resolves #341, #340)

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Replace runtime `BLEOtaMode::FullTeardown` (`BLEStack::deinit()` / `NimBLEDevice::deinit()` / `esp_bt_mem_release()`) and multi-mode OTA branching (`Pause` vs `FullTeardown`) with a **single universal Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`)** architecture (`#341`), so every firmware update (GitHub Pull-OTA and Manual Signed Upload, PSRAM and non-PSRAM boards alike) runs in a clean, minimal-manifest boot with unfragmented internal DRAM and zero runtime NimBLE teardown:

1. **Pre-`setup()` One-Shot Mailbox, Session Continuity, & Early BT DRAM Release (`lib/OtaBootState/` + `AuthManager` + `BLEStack`):**
   - `OtaBootState` stores an `RTC_NOINIT_ATTR` mailbox (`OtaBootRequest` + `OtaBootResult` with magic words, schema version, optional 16-byte portal session continuity token for `UploadWindow`, and IEEE CRC-32 — zero flash/NVS wear).
   - `OtaBootState::latchEarly()` validates `esp_reset_reason() == ESP_RST_SW`, `magic`, and `crc32`, copies `OtaBootRequest` into normal BSS RAM, and **immediately zeroes `OtaBootRequest` in `RTC_NOINIT_ATTR`** so any crash, watchdog reset, power cut, or timeout automatically falls back to `BootMode::Normal` (impossible to bootloop).
   - `AuthManager` preserves an authenticated browser session's 16-byte `_sessionToken` across the `prepareUpload` reboot into `BootMode::OtaMaintenance` (`UploadWindow`) via `OtaBootRequest`, while unauthenticated requests continue to fail closed (`401`).
   - `extern "C" bool bleInUse(void)` returns `!OtaBootState::latchEarly().isOtaMaintenance()`, causing Arduino `initArduino()` to release the ~35–40 KB BT controller ROM data/BSS directly into the fresh boot heap pre-`setup()`.
2. **Explicit Maintenance Boot Mode & Allowlist Filtering (`Application`, `include/types/BootMode.hpp`, `include/interfaces/IOtaMaintenanceModule.hpp`):**
   - `BootMode::Normal` vs `BootMode::OtaMaintenance`, latched once via `OtaBootState::latchEarly()`.
   - `Application::registerModule<T>()` automatically filters registrations in `BootMode::OtaMaintenance` using `std::is_base_of_v<IOtaMaintenanceModule, T>` (plus `IBootReporter`/`IStatusReporter`), skipping consumer modules, preconditions, web tabs/routes, MCP tools, and `IDataSource` workers without requiring consumer `main.cpp` rewrites.
   - Allowlisted `IOtaMaintenanceModule` subsystems: `WifiManager`, `AuthManager`, `ConfigManager`, `KeyManager`, `WebServerManager`, `OTAUpdateManager`, `TimeManager`, `AuditModule`, `LVGLDisplayModule`, `U8G2DisplayModule`, and `Application::PreconditionWebContributor`.
   - Excluded subsystems skip initialization/tasks cleanly in maintenance boot: `BLEManager`, `DataManager`, `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, `DataSourceWebContributor`, `AppTabContributor`, and `DeepStackExecutor` display screenshot workers.
   - `ConfigManifest::snapshotActiveToPrevious()` preserves all on-disk module slots (read from `/config_manifest.json`) even when consumer `IConfigurable`s are not loaded in RAM.
3. **Eliminate Runtime BLE / DataManager OTA Teardown (`BLEManager`, `BLEStack`, `DataManager`):**
   - Remove runtime `BLEStack::deinit()`, `BLEStack::disconnectAllCentralClients()`, runtime `NimBLEDevice::deinit()` / `esp_bt_mem_release()`, `BLEOtaMode`, `otaMode`, `otaTeardownThresholdBytes`, `WorkerCommand::Type::Teardown`, `_otaPaused`/`_otaTeardownRequested`/`_otaBtMemReleased`, `triggerOtaRecoveryReboot_()`, and `OTA_PREPARING` subscriptions across `BLEManager` and `DataManager` (while ignoring legacy `otaMode`/`otaTeardownThresholdBytes` JSON keys in `BLEManager::applyConfig()` for backwards compatibility).
   - Carry forward `#340` / PR `#342` normal-runtime central-client hygiene: `setConnectTimeout(5000)`, `setConnectRetries(0)`, lock-free `abortActiveCentralOps()` for `forget()`/`pause()`, and initialized guards in `BLEStack::getOwnAddress()` / `BLESerialization.cpp` (`#339`).
4. **Unified OTA Maintenance Driver & Single Portal Flow (`OTAUpdateManager`, `ota.js`):**
   - **Normal Boot:** `checkForUpdate()` remains read-only (~2 KB manifest + sig). `tick()` auto-checks (`checkOnBoot`/`checkHour`) and uncached `checkGithub`/`install` triggers run manifest-check-only on `ota_worker` and ONLY arm `OtaBootRequest(PullUpdate)` + `esp_restart()` if an update is confirmed and not vetoed by `_deferralCheck`. Cached `install` arms immediately (`202`) + reboots. New `POST /api/ota {"action":"prepareUpload"}` arms `OtaBootRequest(UploadWindow)` (carrying active `AuthManager` session token if any), replies `202` (`timeoutSec: 120`), and calls `esp_restart()` after TX flush. Direct `POST /api/ota/upload` in Normal boot returns `HTTP 409 Conflict` (`code: "ota_boot_required"`). `OTAUpdateManager::begin()` consumes `OtaBootResult` into `_lastOtaError` / `OTAState::Error`.
   - **Maintenance Boot:** `markAppValid()` is a no-op (firmware blessing and Golden config snapshots happen ONLY in `BootMode::Normal`). `GET /api/ota` exposes `otaMaintenanceMode`, `otaBootIntent`, and `uploadWindowRemainingSec`. `PullUpdate` ignores `_silentCheck`, waits up to **45 s** for Wi-Fi STA, downloads/verifies/flashes, and routes ALL non-success/no-update paths back to `BootMode::Normal` via `OtaBootResult` + `AUDIT_SYNC` + `esp_restart()`. `UploadWindow` enforces a **120 s** idle window before writing `OtaBootResult` and rebooting to `BootMode::Normal`. Any failure/timeout writes `OtaBootResult` + `AUDIT_SYNC` and reboots to `BootMode::Normal`.
   - `ota.js` automates `prepareUpload` → poll `GET /api/ota` (`otaMaintenanceMode: true`) → XHR multipart `POST /api/ota/upload` with one button click.
5. **ADR, Developer Docs, & Hardware Verification:**
   - Commit ADR at `docs/developer/adr/adr-ota-maintenance-boot.md` and update `ota-update-system.md`, `bluetooth.md`, `ota-e2e-test-plan.md`, `architecture-overview.md`, and `performance-guide.md`.
   - Update `test/test_hardware/test_ble_ota/test_ble_ota.cpp` and verify native tests + multi-env builds (`esp32dev`, `esp32dev_ha`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary`).

### Non-Goals
- Do NOT close PR `#342` (`fix/ble-ota-teardown-340`) in this PR — `#342` remains open until `PR-341` is validated downstream.
- Do NOT touch `scripts/deploy_release.py` or auto-merge/push to `main`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Single Universal Path:** Normal runtime NEVER erases or writes OTA partitions; `POST /api/ota/upload` fails closed with `HTTP 409` in `BootMode::Normal`.
- **SPI Flash Cache & Security Invariants:** `ota_task`, `httpd`, and `loopTask` stacks stay in internal DRAM; `AuthManager` (JWT/PAT), `KeyManager`/`DeviceCrypto`, RSA-2048 signature verification, SHA-256, `SECURITY_VERSION`, and A/B rollback blessing (`markAppValid()` only in `BootMode::Normal`) remain intact.
- **ADR Interface Placement Rule (`docs/developer/adr/adr-interface-placement.md`):** `IOtaMaintenanceModule` is a zero-dependency tag interface in `include/interfaces/IOtaMaintenanceModule.hpp` exported via `include/AppFoundation.h`.
- **Newlib-Nano & Coding Safety:** Zero `%zu` / `%llu` / `PRI*64` (use `%u` + `static_cast<unsigned>(...)`), zero `std::function`, static/global module instances (ADR-16).
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** NEVER invoke raw `pio`, `platformio`, or `esptool` via `run_command` — ALWAYS use `pio-antigravity_pio` (`pio_test`, `pio_build`, `pio_flash`, `pio_devices`).
- **Verification Floor:** `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` plus native GoogleTest suites via `pio_test` and multi-env hardware builds via `pio_build`.

## 3. Implementation Plan & Work Order Breakdown

`PR-341` is decomposed into 5 sequential, single-writer Work Orders (`WO-341.1 → WO-341.2 → WO-341.3 → WO-341.4 → WO-341.5`) so every Work Order commit builds and passes tests cleanly on its own:

1. **`WO-341.1` (`wo1-ota-boot-state-and-app-manifest`, complexity: `architect`):**
   - Implement `lib/OtaBootState/` (`RTC_NOINIT_ATTR` mailbox with CRC-32, `ESP_RST_SW` check, immediate one-shot disarm, `OtaBootResult` persistence) + `include/types/BootMode.hpp` + `include/interfaces/IOtaMaintenanceModule.hpp` + `include/AppFoundation.h` + `test/stubs/platform/esp_system.h` reset-reason stubs.
   - Add `Application` boot-mode latching (`BootMode::Normal` vs `BootMode::OtaMaintenance`), `IOtaMaintenanceModule` filtering in `Application::registerModule<T>()`, allowlist tagging across core modules, and early-return guards in excluded modules (`MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, `DisplayServiceHelper`) plus unit tests (`test_otaBootState`, `test_application`).
2. **`WO-341.2` (`wo2-ble-cleanup-and-early-release`, complexity: `architect`, depends_on: `["WO-341.1"]`):**
   - Wire `extern "C" bool bleInUse(void)` in `BLEStack.cpp` to `!OtaBootState::latchEarly().isOtaMaintenance()`, remove runtime `FullTeardown` / `BLEOtaMode` / `NimBLEDevice::deinit()` OTA teardown and `OTA_PREPARING` listeners in `BLEManager` and `DataManager`, carry forward bounded 5 s `NimBLEClient` connect timeout + `abortActiveCentralOps()` for `forget()`/`pause()`, ignore legacy JSON keys in `applyConfig()`, and update `test_bleManager` / `test_dataManager`.
3. **`WO-341.3` (`wo3-ota-maintenance-driver-and-portal`, complexity: `architect`, depends_on: `["WO-341.2"]`):**
   - Remove `ApplicationEvents::OTA_PREPARING` from `Application.hpp`.
   - Implement `OTAUpdateManager` Normal vs Maintenance lifecycle (`PullUpdate` 45 s Wi-Fi timeout, `UploadWindow` 120 s idle window, `prepareUpload` action, `HTTP 409` Normal-boot upload gate, `markAppValid()` suppression in `OtaMaintenance`, `OtaBootResult` consumption in `Normal`, `GET /api/ota` maintenance fields), automate `ota.js` + regenerate `include/portal_assets/ota_js.hpp`, and update `test_otaUpdateManager` + `test/web/` Playwright tests.
4. **`WO-341.4` (`wo4-adr-docs-and-hardware-tests`, complexity: `standard`, depends_on: `["WO-341.3"]`):**
   - Commit `docs/developer/adr/adr-ota-maintenance-boot.md`, sync developer docs (`ota-update-system.md`, `bluetooth.md`, `ota-e2e-test-plan.md`, `architecture-overview.md`, `performance-guide.md`), update `test/test_hardware/test_ble_ota/test_ble_ota.cpp`, and run full verification floor + multi-env firmware builds.
5. **`WO-341.5` (`wo5-audit-polish`, complexity: `standard`, depends_on: `["WO-341.4"]`):**
   - Remediate all 3 non-blocking findings from Cold-Firewall Audit Round 1: guard `pollOtaStatus()` idle-completion in `ota.js` when `rebootingForOta && otaMaintenanceMode === true` (+ regenerate `ota_js.hpp` and Playwright regression test), check `_updatesEnabled.load()` before clearing `_availableUpdate.updateAvailable` on `POST /api/ota` `install` in `OTAUpdateManager.cpp` (+ unit test), and correct `adr-ota-maintenance-boot.md:L69` symbol wording.

## 4. Outcome & Session Log
