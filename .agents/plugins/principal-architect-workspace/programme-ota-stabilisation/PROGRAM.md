---
schema_version: 1
programme_id: prog-ota-stabilisation
title: OTA Subsystem Stabilisation & Consumer Readiness
base_branch: main
status: DRAFT
prs:
- id: PR-332
  slug: pr-332-ota-core-safety
  title: 'fix(ota): core correctness, manual upload lifecycle, PROJECT_VER injection,
    and security hardening'
  branch: feat/pr-332-ota-core-safety
  base_branch: main
  depends_on: []
  allowed_modules:
  - CMakeLists.txt
  - sample-app/CMakeLists.txt
  - template-app/CMakeLists.txt
  - include/publicKey.hpp
  - include/types/FrameworkConfig.hpp
  - include/interfaces/IWebContributor.hpp
  - lib/OTADownloadEngine/
  - lib/OTAManifest/
  - modules/OTAUpdateManager/
  - modules/WebServer/
  - modules/Application/Application.cpp
  - scripts/inject_version.py
  - scripts/generate_keys.sh
  - scripts/tests/
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_ota_fail_closed/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_ota_manifest/
  - test/test_unit/test_webServer/
  - test/web/tests/ota.spec.ts
  - test/web/mocks/
  - docs/developer/ota-update-system.md
  - docs/developer/security.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-333
  slug: pr-333-ota-concurrency-events
  title: 'fix(ota,events,ble,data): EventBus ring buffers (#227), cross-task safety,
    two-step check, and deferral veto (#226)'
  branch: feat/pr-333-ota-concurrency-events
  base_branch: feat/pr-332-ota-core-safety
  depends_on:
  - PR-332
  allowed_modules:
  - include/interfaces/IOTAVerifier.hpp
  - include/types/FrameworkConfig.hpp
  - lib/ConfigManifest/
  - modules/OTAUpdateManager/
  - modules/DataManager/
  - modules/BLEManager/
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_bleManager/
  - test/test_unit/test_dataManager/
  - test/test_unit/test_configManager/
  - test/test_unit/test_eventBus/
  - test/web/tests/ota.spec.ts
  - test/web/mocks/
  - docs/developer/event-bus.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-334
  slug: pr-334-ota-memory-headroom
  title: 'perf(mcp,ota,s3): PROGMEM MCP schemas (#320), ESP32-S3 PSRAM TLS/lwIP offload
    (#321), and OTA unload/prep (#230)'
  branch: feat/pr-334-ota-memory-headroom
  base_branch: feat/pr-333-ota-concurrency-events
  depends_on:
  - PR-333
  allowed_modules:
  - hardware/esp32s3nano/sdkconfig.defaults
  - hardware/crowpanel-128-rotary/sdkconfig.defaults
  - include/interfaces/IMCPContributor.hpp
  - lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  - modules/MCPServer/
  - modules/OTAUpdateManager/
  - modules/BLEManager/
  - modules/DataManager/
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - modules/WifiManager/WifiManager.cpp
  - modules/ConfigManager/ConfigManager.cpp
  - modules/KeyManager/KeyManager.cpp
  - modules/HomeAssistant/HomeAssistant.cpp
  - modules/AuditModule/AuditModule.cpp
  - modules/LVGLDisplay/LVGLDisplay.cpp
  - modules/EncoderModule/EncoderModule.cpp
  - modules/ButtonModule/ButtonModule.cpp
  - test/stubs/
  - test/test_unit/test_mcpServer/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_bleManager/
  - test/test_unit/test_dataManager/
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-335
  slug: pr-335-ota-release-tooling
  title: 'feat(release,ota): consumer-ready deploy_release.py, hardware OTA test suite,
    and documentation sync'
  branch: feat/pr-335-ota-release-tooling
  base_branch: feat/pr-334-ota-memory-headroom
  depends_on:
  - PR-334
  allowed_modules:
  - scripts/deploy_release.py
  - scripts/generate_manifest.py
  - scripts/tests/
  - test/test_hardware/test_ota/
  - docs/developer/ota-update-system.md
  - docs/developer/security.md
  - docs/developer/performance-guide.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-336
  slug: pr-336-devicecrypto-test-isolation
  title: 'test(deviceCrypto): isolate NVS Preferences mock across simulated devices'
  branch: feat/pr-336-devicecrypto-test-isolation
  base_branch: feat/pr-335-ota-release-tooling
  depends_on:
  - PR-335
  allowed_modules:
  - test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp
  required_skills:
  - embedded-systems
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-337
  slug: pr-337-ota-test-clock-determinism
  title: 'test(ota): decouple Tick_SkipsBootCheck test from host 03:00 checkHour'
  branch: feat/pr-337-ota-test-clock-determinism
  base_branch: feat/pr-336-devicecrypto-test-isolation
  depends_on:
  - PR-336
  allowed_modules:
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  required_skills:
  - embedded-systems
  - pio-antigravity
  status: GRADUATED
  github_pr: null
- id: PR-338
  slug: pr-338-ble-ota-hardware-tests
  title: 'test(ble,ota): hardware BLE+OTA coexistence, PSRAM flash-safety, and FullTeardown
    suite'
  branch: feat/pr-338-ble-ota-hardware-tests
  base_branch: feat/pr-337-ota-test-clock-determinism
  depends_on:
  - PR-337
  allowed_modules:
  - platformio.ini
  - test/test_hardware/test_ble_ota/
  - test/test_hardware/test_ota/
  - modules/OTAUpdateManager/
  - modules/BLEManager/
  - modules/DataManager/
  - modules/WebServer/
  - modules/Application/Application.cpp
  - lib/OTADownloadEngine/
  - lib/OTAManifest/
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: GRADUATED
  github_pr: null
---

# OTA Subsystem Stabilisation & Consumer Readiness

## 1. Architectural Vision & System Invariants

This programme stabilises the OTA firmware update subsystem (`OTAUpdateManager`, `OTADownloadEngine`, `OTAManifest`, `MbedTLSSignatureVerifier`), resolves all open OTA/concurrency/DRAM blockers (**#103**, **#104**, **#226** pt 2, **#227**, **#230**, **#320**, **#321**), and prepares the framework for downstream consumers (starting with **Echenon** on `ex3-waveshare-nano`, Waveshare ESP32-S3-Nano with 16 MB flash / 8 MB OPI PSRAM / `~1.83 MB` binary before OTA).

### Programme Stack (`main` ← PR-332 ← PR-333 ← PR-334 ← PR-335)
1. **`PR-332` (`feat/pr-332-ota-core-safety`, base `main`):** P0/P1 core correctness, manual upload HTTP 413 fix + dynamic `maxUploadSize`, full manual upload OTA lifecycle integration, `OTAManifest` stack-overflow removal (`performUpdateTask`), `publicKey.hpp` null termination + RODATA, CMake `PROJECT_VER` propagation (`esp_app_desc_t.version`), `#104` `_lastCheckedChannel` persistence + allowlist + `rc` option, `downloadRawFile_()` HTTP/1.0 & partial-read fixes, `OTADownloadEngine` rollover & 288 B header accumulation, `SECURITY_VERSION` anti-rollback enforcement, `rollbackFirmware()` validation, `ota_signature` precondition fix, and `ota.js` / `FrameworkConfig.otaReleaseNotesUrl` fixes.
2. **`PR-333` (`feat/pr-333-ota-concurrency-events`, base `feat/pr-332-ota-core-safety`):** `#227` EventBus ring buffers & 1 KB progress throttling in `OTAUpdateManager` + `DataManager` payload race fix + `BLEManager` `// FALLBACK(#227)` removal + `docs/developer/event-bus.md` update; cross-task `std::atomic`/mutex synchronization across `OTAUpdateManager` and `ConfigManifest`; real non-flashing `checkForUpdate()` + two-step Check → Confirm → Install flow in `ota.js`/MCP; `#226` Part 2 runtime deferral veto (`setDeferralCheck`), C++ boot-default setters (`setDefaultAutoCheck`, `setDefaultCheckOnBoot`), and scheduled-check `Error` recovery.
3. **`PR-334` (`feat/pr-334-ota-memory-headroom`, base `feat/pr-333-ota-concurrency-events`):** `#320` PROGMEM pre-serialized `const char*` MCP tool schemas + streaming `tools/list` + Serial overflow error handling; `#321` ESP32-S3 `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` + `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` while keeping NimBLE and task stacks in internal DRAM for flash XIP safety; `#230` `ApplicationEvents::OTA_PREPARING` + `DataManager` pause + `BLEManager` configurable OTA teardown (`Pause` vs `FullTeardown` via `NimBLEDevice::deinit(true)` + `esp_bt_mem_release(ESP_BT_MODE_BTDM)`); multi-env builds + hardware bench validation on `/dev/cu.usbmodem101`.
4. **`PR-335` (`feat/pr-335-ota-release-tooling`, base `feat/pr-334-ota-memory-headroom`):** Consumer-ready `scripts/deploy_release.py` (`--boards`, `--security-version`, `hashlib.sha256`, asset `size` + `sha256`, `preflight_gates`/`ensure_tag_on_head` ordering, multi-tag HEAD handling), expanded `test_deploy_release.py` and `test/test_hardware/test_ota/`, and documentation + `CHANGELOG.md` sync.

### Non-Negotiable Programme Invariants
- **Exclusion Zones & Protected Files:** Never modify PR `#292` files (`modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`), protected docs (`docs/design_specification.md`, `README.md`), or `.agents/` dotfiles from worker WOs.
- **Newlib-Nano Format Contract:** `CONFIG_NEWLIB_NANO_FORMAT=y` is active on all targets. Never use `%zu`, `%llu`, `%ll*`, `%j*`, `%t*`, or `PRI*64`; use `%u` + `static_cast<unsigned>(...)`.
- **GRAVE-05 Callback Contract:** Never store `std::function` members; use static function pointer + `void* ctx`.
- **No Auto-Merge / No Live `deploy_release.py`:** Never push to `main` or execute `deploy_release.py` against live release repos (passphrase-gated human action).

## 2. Cross-PR Contracts & Interfaces

- **`PR-332` → `PR-333`:** `PR-332` establishes unified OTA start/progress/error/abort helpers in `OTAUpdateManager`, `FrameworkConfig::otaReleaseNotesUrl`, `IWebContributor` upload cap contract, and verified `PROJECT_VER == BUILD_VERSION`. `PR-333` extends `OTAUpdateManager` with atomic/mutex thread-safe accessors, `OTAProgress` ring buffer, two-step `checkForUpdate()`, and `setDeferralCheck` / `setDefault*`.
- **`PR-333` → `PR-334`:** `PR-334` fires `ApplicationEvents::OTA_PREPARING` at confirmed OTA start (and abort resume) cleanly on top of the serialized OTA lifecycle from `PR-333`, while `#320` + `#321` reclaim ~60–100 KB internal DRAM so `BLEManager` + `DataManager` + `OTAUpdateManager` can coexist with TLS downloads on ESP32-S3-Nano boards.
- **`PR-334` → `PR-335`:** `PR-335` aligns `deploy_release.py` and `generate_manifest.py` with the `size`, `sha256`, `security_version`, and `PROJECT_VER` invariants enforced in `PR-332`–`PR-334`.

## 3. Programme Session Log
