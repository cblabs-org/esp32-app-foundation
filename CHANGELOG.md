# Changelog

All notable changes to the ESP32 App Foundation framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- **Two-step OTA Check → Confirm → Install workflow:** Non-flashing `OTAUpdateManager::checkForUpdate()`, `getAvailableUpdateInfo()`, `hasUpdateAvailable()`, `AvailableUpdateInfo`, `POST /api/ota/check`, `POST /api/ota` (`"check"` / `"install"` actions), MCP `ota_check_now`, and portal `#ota-available-panel` confirmation UI.
- **Consumer OTA scheduling & deferral controls (`#226`):** `OTAUpdateManager::setDeferralCheck()` (raw function pointer + opaque context per GRAVE-05; manual checks/uploads bypass deferral), `setDefaultAutoCheck()`, `setDefaultCheckOnBoot()`, and `applyDefaults()`.
- **Release notes URL template:** `FrameworkConfig::otaReleaseNotesUrl` exposed as `release_notes_url` in `/api/ota` and `/api/system` and hyperlinked in `ota.js`.
- **Streaming upload middleware hooks:** `IWebContributor::getUploadPath()` and `IWebContributor::getMaxUploadSize()` so streaming binary uploads bypass small JSON `getMaxPostBody()` limits while sibling JSON endpoints remain capped.
- **OTA memory preparation coordinator (`#230`):** `ApplicationEvents::OTA_PREPARING` (`"ota.preparing"`, `OTAPreparingEvent`) pauses `DataManager` fetches/jobs (`isOtaPaused()`) and releases idle TLS clients (`releaseIdleClients_()`), while `BLEManager` supports `BLEOtaMode::Pause` vs `BLEOtaMode::FullTeardown` (with `otaTeardownThresholdBytes`, `setOtaMode()`, `setOtaTeardownThresholdBytes()`, `esp_bt_mem_release(ESP_BT_MODE_BTDM)`, and safe recovery `esp_restart()` on OTA abort).
- **Consumer-ready release tooling:** `scripts/deploy_release.py` and `scripts/generate_manifest.py` add `--boards` (auto-detecting `[platformio] default_envs`, fallback `esp32dev,esp32s3nano`), `--security-version` (auto-extracting `-DSECURITY_VERSION=N`, fallback `0`), and manifest board asset `size` + `sha256` fields.
- **Download engine integrity helpers:** `OTADownloadEngine::setExpectedSize()`, `setExpectedSha256()`, `isTimeoutElapsed()`, `validateAppDescVersion()`, `compareSha256Hex()`, and `OTAError::SizeMismatch` (`-17`) / `OTAError::Sha256Mismatch` (`-18`).
- **Heap DRAM/PSRAM telemetry:** `Application::_reportHeap()` logs `dram_free`, `dram_max_block` (`MALLOC_CAP_INTERNAL`), and `psram_free` (`MALLOC_CAP_SPIRAM`) alongside total `free` and `min-free`.
- **Test coverage:** Aligned hardware OTA suite (`test/test_hardware/test_ota/test_ota.cpp`), expanded hermetic `scripts/tests/test_deploy_release.py` and `scripts/tests/test_inject_version.py`, unit tests for `OTAUpdateManager`, `OTADownloadEngine`, `OTAManifest`, `WebServer`, `MCPServer`, `DataManager`, and `BLEManager`, plus Playwright `ota.spec.ts` specs.

### Changed
- **CMake `PROJECT_VER` injection:** `scripts/inject_version.py` writes `.pio/ota_project_ver.cmake` (`set(PROJECT_VER ...)`) included before `project.cmake` in `CMakeLists.txt` (`root`, `sample-app`, `template-app`) so ESP-IDF populates `esp_app_desc_t.version` with `BUILD_VERSION`.
- **Cross-platform release deployment:** `scripts/deploy_release.py` replaces external `sha256sum` with Python `hashlib.sha256` (`generate_manifest.sha256_file()`), runs `preflight_gates()` clean-tree check before `ensure_tag_on_head()` and tag-gate verification after, and resolves multi-tag `HEAD` deterministically via `git tag --points-at HEAD`.
- **OTA config & channel lifecycle:** Migrated `ota` config schema to v6 (`checkOnBoot`, `checkHour`), expanded the channel allowlist (`stable`, `beta`, `rc`, `dev`), and enabled scheduled-check `Error` recovery in `OTAUpdateManager::tick()`.
- **Public key header format:** `scripts/generate_keys.sh` generates `include/publicKey.hpp` as `const unsigned char public_key_pem[]` in `.rodata` with a trailing `0x00` null terminator.
- **MCP tool schema storage (`#320`):** `MCPToolRegistry::addTool()` accepts zero-heap flash-resident `const char* inputSchemaJson` literals (`MCPToolEntry::rawSchemaJson`), converts legacy `JsonDocument` schemas to one-shot `legacySchemaJson`, and streams `tools/list` per tool entry.

### Fixed
- **Manual web upload (`POST /api/ota/upload`) HTTP 413 & retry bricking:** Configured partition-aware dynamic `maxUploadSize` (`min(ESP.getFreeSketchSpace() + 4096, 4 MiB)`), completed the multipart upload lifecycle, and reset `_uploadAborted` / `OTAState::Error` cleanly at `index == 0` on subsequent retries.
- **OTA worker stack safety:** Heap-allocated `OTAManifest` (`~10.2 KB`) via `new (std::nothrow)` in a short-lived scope inside `performUpdateTask()` and `checkForUpdate()`, keeping it off the 16 KB (`OTA_TASK_STACK_BYTES`) DRAM task stack.
- **Channel persistence & validation (`#104`):** Persists `_lastCheckedChannel` only after a confirmed up-to-date check or verified download/flash (never before a downgrade finishes), and rejects invalid channel names with HTTP `400`.
- **Manifest/signature raw fetch reliability:** Fixed `downloadRawFile_()` HTTP/1.0 handling, partial-read completion loops, and CA-bundle fallback on TLS certificate errors.
- **Download engine & portal UI:** Fixed `uint32_t` `millis()` rollover handling in `OTADownloadEngine`, buffered 288-byte `esp_app_desc_t` headers across partial chunks before flash writes, and fixed `ota.js` release-notes linking, progress updates, and two-step panel state.
- **EventBus concurrency & ring buffers (`#227`):** Added fixed publisher ring buffers (`_progressRing`, reserved `_terminalProgressRing`, `_preparingRing`) and `>= 2%` / `>= 250 ms` throttling in `OTAUpdateManager`, fixed `DataManager` payload lifetime races, removed `BLEManager` `// FALLBACK(#227)`, and hardened cross-task `std::atomic` / mutex synchronization in `OTAUpdateManager` and `ConfigManifest`.
- **MCP Serial input overflow (`-32600`):** `MCPServer::tick()` now emits a JSON-RPC `-32600` `Invalid Request: input buffer overflow` error upon newline instead of silently dropping lines exceeding `kMaxInputLen` (`8192` bytes).

### Performance
- **PROGMEM MCP schemas & streaming `tools/list` (`#320`):** Eliminates per-tool persistent `JsonDocument` heap allocations and monolithic `tools/list` response buffering.
- **ESP32-S3 PSRAM TLS & lwIP offload (`#321`):** Enabled `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` in `hardware/esp32s3nano/sdkconfig.defaults` and `hardware/crowpanel-128-rotary/sdkconfig.defaults`, keeping NimBLE (`CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y`) and flash-writing task stacks (`httpd`, `ota_worker`, `DataManager`, `Audit`, `loopTask`) in internal DRAM.

### Security
- **Anti-rollback & partition rollback validation:** Enforced `SECURITY_VERSION` pre-flash in `checkForUpdate()` / `performUpdateTask()` and post-boot in `markAppValid()` (`checkSecurityVersion()` fail-closed + `rollbackFirmware()`), and hardened `rollbackFirmware()` / `canRollback()` to validate the inactive OTA partition.
- **Fail-closed OTA verification:** Fixed `ota_signature` precondition (`Cause::NotConfigured` when `otaPublicKey == nullptr`, `Cause::FallbackEngaged` only under `OTA_ALLOW_UNSIGNED`), enforced fail-closed `POST /api/ota/upload` key and RSA-2048 checks, enforced Gate 3 `PROJECT_VER` + 288-byte `esp_app_desc_t.version` validation, and enforced manifest `size` + streaming SHA-256 checks.

## [1.0.0-beta.1] — not yet released

First public release, and the start of the 1.0 public beta. Earlier `0.x`
tags were internal development builds and have no changelog entries; this
section summarises what the framework provides as of this release.

### Framework

- **Module model:** `registerModule()` with compile-time interface detection;
  `AppFoundation.h` as the single application-facing header; boot lifecycle
  and `AppState` machine in `Application`.
- **Interfaces:** `ITickable`, `IConfigurable`, `IWebContributor` /
  `ITabRegistry`, `IMCPContributor`, `IPreconditionContributor` /
  `IPreconditionRegistry`, `IDataSource`, `IStatusReporter`, `IBootReporter`,
  `IDisplayModule`, `ISanitizer`, `IOTAVerifier`; `IDisplayBoard` (U8g2) and
  `ILVGLHardwareAdapter` (LVGL) in their display modules; `IHaEntity`,
  `IBLEServiceProvider` and `IBLEClientProvider` in their optional modules.
- **Kernel services:** `ConfigManager` (per-module JSON config with schema
  migration, config manifest across OTA), `KeyManager` (AES-256 encrypted
  credentials), `AuthManager` (portal sessions, MCP bearer tokens, optional
  HTTPS certificate), `EventBus`, `WifiManager` (captive-portal setup,
  indefinite STA retry with backoff, fallback AP), `WebServer` (portal SPA and
  REST), `DataManager` (background fetches with deadlines and source health),
  `PreconditionEngine` (startup and operational readiness), log redaction.
- **Optional modules (`WITH_*`):** `OTAUpdateManager`, `MCPServer`,
  `HomeAssistant`, `TimeManager`, `U8G2Display`, `LVGLDisplay`,
  `ButtonModule`, `EncoderModule`, `BLEManager` (ESP32-S3), `AuditModule`.
- **OTA:** signed manifest and RSA-2048 signed firmware, `dev` / `beta` /
  `stable` channels, learned and compiled-in manifest URLs, anti-rollback
  counter, binary version check before flashing, post-boot self-test with
  bootloader rollback, signed manual upload from the portal.
- **Reference boards:** ESP32-DevKit V1 (`esp32dev`), Waveshare
  ESP32-S3-Nano (`esp32s3nano`, `esp32s3nano_ble`), Elecrow CrowPanel 1.28″
  rotary (`crowpanel-128-rotary`); `board.h` template for custom boards.
- **Apps:** `sample-app/` (weather station) and `template-app/` (minimal
  module).
- **Tooling:** native GoogleTest build, Playwright portal tests, documentation
  lint and C++ sample checks, `scripts/next_version.py` for choosing the next
  release tag, agent skills (`framework-expert`, `framework-setup`,
  `framework-portal-design`).
- **Release audit:** [v1.0.0-beta.1 release audit](docs/release-audits/v1.0.0-beta.1.md) —
  10-dimension pre-release gate across code discipline, memory budgets, security,
  web portal, CI build integrity, and live `esp32s3nano` soak telemetry.

### Since the last internal build (`v0.0.12-beta.4`)

#### Changed (breaking)
- **`ILVGLHardwareAdapter` relocated** from `include/interfaces/` to `modules/LVGLDisplay/`.
  Consumers implementing custom LVGL hardware adapters must update their `#include` path.
  See [migration guide](docs/developer/migration-guide-interface-placement.md) for details.

#### Fixed
- **`MCPServer._mcpReadOnly` now defaults to `true`** (was `false`). Closes a defence-in-depth
  fail-open window where mutating MCP tools could theoretically be served before ConfigManager
  applied the secure default. (#214)
- **`DeviceCrypto::removePKCS7Padding()` fail-closed PKCS#7 validation (CWE-354)**: returns `0`
  (rejecting decryption with `nullptr`) on any padding byte mismatch instead of returning
  `paddedLen`, backed by real RFC 4648 Base64 and 256-bit keyed CBC native unit tests.
- **`[env:esp32s3nano]` board, upload, and USB-CDC alignment** across `sample-app/platformio.ini`
  and `template-app/platformio.ini` (`board = arduino_nano_esp32`, `upload_protocol = esptool`,
  `board_upload.arduino.flash_extra_images =` suppression, `-DARDUINO_USB_MODE=1`,
  `-DARDUINO_USB_CDC_ON_BOOT=1`) matching root `platformio.ini`.
- **OTA TLS and RSA-2048 terminology alignment** across `OTACerts.h`, `OTAUpdateManager.cpp`,
  `ota.js`, and `docs/developer/ota-update-system.md` (removing stale `setInsecure()` comments
  and updating legacy `ECDSA` labels to `RSA-2048`).

#### Added
- **`BLEManager` optional module (`WITH_BLE`, ESP32-S3)**: Managed Bluetooth Low Energy infrastructure
  supporting concurrent Peripheral (`IBLEServiceProvider`) and Central (`IBLEClientProvider`) roles,
  static GATT topology, priority-based advertising budgeting, FreeRTOS worker queue isolation,
  web portal tab, MCP tools, and Wi-Fi/BLE coexistence hardening (RFC #225).
  Non-breaking: opt-in via the `[ble]` environment mix-in and `sdkconfig.ble.defaults` fragment.
- **DHCP NTP and Timezone support in `TimeManager`** (`#320`/`#322`): RFC 2132 DHCP Option 42
  NTP server discovery and RFC 4833 DHCP Options 100/101 (`PCode`/`TCode`) timezone acquisition.
- **GitHub Actions CI quality gates & platform pinning** (`#144`/`#326`): automated `lint-and-secrets`
  (`gitleaks` with `.gitleaks.toml`, `doc_lint.py`, `pytest`), `web-tests` (fail-closed
  `run_web_tests.py` Playwright gate), `native-tests` (`native`, `native_ha`,
  `check_doc_cpp_samples.py`), and `firmware-build` matrix pinned to `pioarduino` `55.03.311`.
- `ISanitizer`, `IBootReporter`, `IDisplayModule` added to `AppFoundation.h` facade.
- Interface placement ADR (`docs/developer/adr/adr-interface-placement.md`).
- `std::function` exception policy documented in `docs/developer/coding-patterns.md`.
