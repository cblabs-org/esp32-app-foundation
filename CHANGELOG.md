# Changelog

All notable changes to the ESP32 App Foundation framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Removed (BREAKING)
- **Retired legacy `modules/U8G2Display/` (`IDisplayBoard`, `IU8G2SystemScreens`, `CarouselEngine`, `IScreensaverAware`) and `-D WITH_DISPLAY_U8G2`:** This is a **breaking SemVer change** replacing imperative U8G2 board rendering with standalone declarative `modules/U8G2GLDisplay/` (`U8G2GLDisplayModule`, `IU8G2GLScreen`, `U8G2GLCarouselEngine`, `U8G2GLScreensaverController`) and `-D WITH_DISPLAY_U8G2GL`. Defining `-D WITH_DISPLAY_U8G2` now fails loudly via `#error` in `hardware/_common/board_contract.h`, which also enforces mutual exclusion between `WITH_DISPLAY_U8G2GL` and `WITH_DISPLAY_LVGL`.

### Added
- **Standalone declarative `U8G2GLDisplayModule` (`PR-380`/`PR-381`/`PR-382`):**
  - Upstream pin: `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` (runtime `0.29.8`, CLI `0.47.12`, schema `0.7`, `olikraus/U8g2 ^2.36.18`, MIT). Generated code owns `ui_binding_pool` via `u8g2gl_set_binding_pool()`, requiring **no SCons `AddBuildMiddleware`** or forced header injection.
  - 6 framework interfaces: `ITickable`, `IConfigurable` (schema v3), `IWebContributor`, `IMCPContributor`, `IDisplayModule` (incl. `IBootReporter`), and `IOtaMaintenanceModule`.
  - 8 contracted XML screens (`sys_boot`, `sys_configuring`, `sys_wifi_wizard`, `sys_ota`, `sys_error`, `sys_gate_helper`, `sys_screensaver`, `diagnostics`) with 31 `sys_*` / `diag_*` subjects under `uidesign/ssd1322-256x64/u8g2gl/` (exporting library name `U8G2GLUI`) and deterministic regeneration via `python3 scripts/u8g2gl_generate.py`.
  - `U8G2GLFaultScreen` as the sole direct-U8G2 fallback (activated only when `!ui_display_matches(_u8g2)`).
  - Tear-free 1bpp tile snapshot capture (`2,048 B` on 256×64 SSD1322) under `_frameSnapshotMutex` for `capturePNG()`; zero-heap `captureStoredPNG()` streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, no 2 KiB copy) for zero-PSRAM boards like `esp32dev`.
  - `U8G2GLScreensaverController` 3-state machine (`Active` → `Dimmed` → `Blanked`) with `localtime_r()` conversion in `computeLocalDaySeconds(time_t)` (since `u8g2gl_clock` does not apply TZ/DST offsets).
  - Declarative `sample-app` weather screen (`sample-app/src/WeatherScreenController.{hpp,cpp}`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/`) and `template-app` migration.
- **Opt-in `-D WITH_U8G2GL_INPUT`:** Guards deferred `ButtonModule` / `EncoderModule` EventBus forwarding into `u8g2gl_dispatch()` (generated `ui_dispatch()` wraps `u8g2gl_dispatch()` when a UI defines focus rings or `<event_cb>` handlers). Guarantees **zero flash/RAM penalty** when undefined.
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
- **Upgraded U8G2GL pin to `#runtime-v1.0.0` (`14ff4783`, runtime `1.0.0`, CLI `1.1.1`, schema `1.0`):**
  - Updated all 7 pin files (`platformio.ini`, `sample-app/platformio.ini`, `template-app/platformio.ini`, `modules/U8G2GLDisplay/library.json`, `uidesign/ssd1322-256x64/u8g2gl/library.json`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/library.json`, `test/render/CMakeLists.txt` with `GIT_SHALLOW TRUE`) plus the pin comment in `test/render/main.cpp`.
  - Bumped both SSD1322 UI projects (`uidesign/ssd1322-256x64/u8g2gl/`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/`) from `schema="0.7"` → `schema="1.0"`, removed 3 inert `valign="center"` attributes on `<u8g2gl_clock>` in both `screen_sys_screensaver.xml` files (`0 errors, 0 warnings`), and regenerated all committed C++ sources with CLI `1.1.1`.
  - Updated `scripts/u8g2gl_generate.py` to support both native executable binaries and `.js` entrypoints, fall back to `u8g2gl` on `PATH` in manual CLI runs (keeping SCons opt-in), and add `--all` (compatible with `--check`). Added tests in `scripts/tests/test_u8g2gl_generate.py` covering binary/JS invocation, `--all`, `TestU8g2glPinConsistency`, and `TestU8g2glSharedScreenParity`.
  - Added an **Upgrading U8G2GL** runbook to `modules/U8G2GLDisplay/README.md` and synced `THIRD-PARTY-NOTICES.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, and `.agents/skills/framework-expert/`.
  - Measured Flash & RAM savings vs prior `#f1882b87` baseline (all 8 targets shrank; `0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch`):
    - root `esp32dev`: `.bin` `1,390,032 B` (`88.4%`, `-1,760 B`), RAM `60,896 B` (`-608 B`)
    - root `esp32dev_ota`: `.bin` `1,486,176 B` (`94.5%`, `-1,792 B`), RAM `67,824 B` (`-592 B`)
    - root `esp32s3nano`: `.bin` `1,419,856 B` (`33.9%`, `-1,120 B`), RAM `63,148 B` (`-608 B`)
    - root `esp32s3nano_ble_ota`: `.bin` `1,838,912 B` (`43.8%`, `-1,808 B`), RAM `73,644 B` (`-600 B`)
    - `sample-app esp32dev`: `.bin` `1,482,720 B` (`94.3%`, `-1,456 B`), RAM `61,196 B` (`-672 B`)
    - `sample-app esp32dev_all_on`: `.bin` `1,551,008 B` (`98.6%`, `21.3 KB` free, `-1,424 B`), RAM `69,124 B` (`-664 B`)
    - `sample-app esp32s3nano`: ELF `1,497,971 B` (`35.7%`, `-1,428 B`; `.bin` `1,498,368 B`), RAM `63,564 B` (`-688 B`)
    - `template-app esp32dev`: `.bin` `1,348,336 B` (`85.7%`, `-2,512 B`), RAM `59,356 B` (`-608 B`)
- **Display module modular split & deferred brightness callback (`PR-384`):** Split `U8G2GLDisplayWeb.cpp` and `U8G2GLDisplayMCP.cpp` out of `U8G2GLDisplay.cpp`, added an optional deferred `BrightnessCallback` to `DisplayServiceHelper::registerBrightnessRoute()` (backward-compatible for `LVGLDisplay`), wired `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`) end-to-end across config schema v3, `/api/display/status`, `/api/display/sleep`, and MCP tools, serialized `/api/display/status` via a stack buffer, throttled `_syncStatusSnapshot()` via revision tracking, deduplicated native U8g2 test stubs into `test/test_helpers/`, and added a CI `WITH_U8G2GL_INPUT` host test step in `.github/workflows/ci.yml`.
- **Display build flag & config schema v3:** Renamed `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`. `/mod/display.json` schema v3 auto-migrates legacy `sleepTimeout` (`dimTimeout = sleepTimeout / 2`, `blankTimeout = sleepTimeout`). All `modules/*/web/*` assets must have unique basenames (`scripts/portalBuilder.py` exits on duplicate basenames; U8G2GL ships `modules/U8G2GLDisplay/web/carousel.js`).
- **CMake `PROJECT_VER` injection:** `scripts/inject_version.py` writes `.pio/ota_project_ver.cmake` (`set(PROJECT_VER ...)`) included before `project.cmake` in `CMakeLists.txt` (`root`, `sample-app`, `template-app`) so ESP-IDF populates `esp_app_desc_t.version` with `BUILD_VERSION`.
- **Cross-platform release deployment:** `scripts/deploy_release.py` replaces external `sha256sum` with Python `hashlib.sha256` (`generate_manifest.sha256_file()`), runs `preflight_gates()` clean-tree check before `ensure_tag_on_head()` and tag-gate verification after, and resolves multi-tag `HEAD` deterministically via `git tag --points-at HEAD`.
- **OTA config & channel lifecycle:** Migrated `ota` config schema to v6 (`checkOnBoot`, `checkHour`), expanded the channel allowlist (`stable`, `beta`, `rc`, `dev`), and enabled scheduled-check `Error` recovery in `OTAUpdateManager::tick()`.
- **Public key header format:** `scripts/generate_keys.sh` generates `include/publicKey.hpp` as `const unsigned char public_key_pem[]` in `.rodata` with a trailing `0x00` null terminator.
- **MCP tool schema storage (`#320`):** `MCPToolRegistry::addTool()` accepts zero-heap flash-resident `const char* inputSchemaJson` literals (`MCPToolEntry::rawSchemaJson`), converts legacy `JsonDocument` schemas to one-shot `legacySchemaJson`, and streams `tools/list` per tool entry.

### Fixed
- **U8G2GL hardware timing, SPI thread-safety, XML clipping, & `sample-app` Unicode (`PR-384`):**
  - Converted monotonic ms timestamps/intervals across `U8G2GLDisplay`, `U8G2GLScreensaverController`, `U8G2GLCarouselEngine`, `SystemScreens`, and `DiagnosticsScreen` to wrap/skew-safe 32-bit `uint32_t`, latched inactivity resets atomically inside `U8G2GLScreensaverController::tick()`, and fixed `blankTimeout == 0` ("Never") so the display does not blank.
  - Queued `POST /api/display/brightness` onto the main-loop control queue via `DisplayServiceHelper`'s deferred callback so U8g2 SPI and LittleFS config saves never execute on the 8 KiB `httpd` task.
  - Re-enabled Unicode in `sample-app` (removed `-DU8G2_WITHOUT_UNICODE`) so `u8g2_font_helvB14_tf` renders real `°C`/`°F` via `drawUTF8()`; cached `std::atomic<bool> _hasApiKey` in `WeatherModule` to stop per-tick LittleFS/AES-GCM precondition thrash; added zero-heap `copyUnits()`/`copyCondition()` overloads on `IWeatherDataProvider` with RAII unsubscribe and `Mist`/`Fog`/`Haze` icon mapping in `WeatherScreenController`; hardened `sample-app/src/main.cpp` `button.click` handling (wake-and-swallow, carousel suspension, `#ifndef WITH_U8G2GL_INPUT` guard).
  - Fixed XML vertical glyph-box clipping across root and `sample-app` SSD1322 screens (`screen_diagnostics.xml` switched to `long_mode="dots"`), eliminated Arduino `String` IP formatting and fixed `< 1000 ms` initial refresh in `DiagnosticsScreen`, honored `DisplayMessagePayload::durationMs` auto-expiry, preserved OTA failure reason text, synced active screen before draining input, wired `_bootLogo`, fixed `U8G2GLCarouselEngine` lifecycle/overflow bugs, and removed dead `DATA_SOURCE_HEALTH` subscription and redundant `vTaskDelay(1)`.
- **Manual web upload (`POST /api/ota/upload`) HTTP 413 & retry bricking:** Configured partition-aware dynamic `maxUploadSize` (`min(ESP.getFreeSketchSpace() + 4096, 4 MiB)`), completed the multipart upload lifecycle, and reset `_uploadAborted` / `OTAState::Error` cleanly at `index == 0` on subsequent retries.
- **OTA worker stack safety:** Heap-allocated `OTAManifest` (`~10.2 KB`) via `new (std::nothrow)` in a short-lived scope inside `performUpdateTask()` and `checkForUpdate()`, keeping it off the 16 KB (`OTA_TASK_STACK_BYTES`) DRAM task stack.
- **Channel persistence & validation (`#104`):** Persists `_lastCheckedChannel` only after a confirmed up-to-date check or verified download/flash (never before a downgrade finishes), and rejects invalid channel names with HTTP `400`.
- **Manifest/signature raw fetch reliability:** Fixed `downloadRawFile_()` HTTP/1.0 handling, partial-read completion loops, and CA-bundle fallback on TLS certificate errors.
- **Download engine & portal UI:** Fixed `uint32_t` `millis()` rollover handling in `OTADownloadEngine`, buffered 288-byte `esp_app_desc_t` headers across partial chunks before flash writes, and fixed `ota.js` release-notes linking, progress updates, and two-step panel state.
- **EventBus concurrency & ring buffers (`#227`):** Added fixed publisher ring buffers (`_progressRing`, reserved `_terminalProgressRing`, `_preparingRing`) and `>= 2%` / `>= 250 ms` throttling in `OTAUpdateManager`, fixed `DataManager` payload lifetime races, removed `BLEManager` `// FALLBACK(#227)`, and hardened cross-task `std::atomic` / mutex synchronization in `OTAUpdateManager` and `ConfigManifest`.
- **MCP Serial input overflow (`-32600`):** `MCPServer::tick()` now emits a JSON-RPC `-32600` `Invalid Request: input buffer overflow` error upon newline instead of silently dropping lines exceeding `kMaxInputLen` (`8192` bytes).

### Performance
- **U8G2GL post-exemplar firmware footprints (`PR-384`):** Preserves `0` linked symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` on `root esp32dev` and `sample-app esp32dev` while re-enabling Unicode (`°C`/`°F`) in `sample-app`:
  - `root esp32dev`: ELF `1,390,719 B` (`61,488 B` RAM) | `.bin` `1,391,120 B` (`88.4%`, `177.5 KiB` free)
  - `root esp32dev_ota`: ELF `1,486,927 B` (`68,408 B` RAM) | `.bin` `1,487,328 B` (`94.6%`, `83.5 KiB` free)
  - `root esp32s3nano`: ELF `1,420,579 B` (`63,756 B` RAM) | `.bin` `1,420,976 B` (`33.9%`, `2,708.3 KiB` free)
  - `root crowpanel-128-rotary`: ELF `1,947,811 B` (`66,068 B` RAM) | `.bin` `1,948,208 B` (`46.4%`, `2,193.5 KiB` free)
  - `sample-app esp32dev`: ELF `1,483,087 B` (`61,860 B` RAM) | `.bin` `1,483,488 B` (`94.3%`, `87.3 KiB` free)
  - `sample-app esp32dev_all_on`: ELF `1,551,583 B` (`69,788 B` RAM) | `.bin` `1,551,984 B` (`98.7%`, `20.4 KiB` free; `WARN` ceiling, Unicode enabled)
  - `sample-app esp32s3nano`: ELF `1,498,859 B` (`64,244 B` RAM) | `.bin` `1,499,264 B` (`35.7%`, `2,631.9 KiB` free)
  - `template-app esp32dev`: ELF `1,350,443 B` (`59,964 B` RAM) | `.bin` `1,350,848 B` (`85.9%`, `216.8 KiB` free)
- **U8G2GL flash quick-wins (`PR-383`):** Reclaimed **`-3,080 B` to `-5,128 B`** (**`-3.01 to -5.01 KiB`** binary / `-3.08 to -5.13 KB` decimal) across all 6 rebuilt targets vs `PR-381`/`PR-382` (static `.bss` RAM `+1,088 B` to `+1,112 B`), reducing the INFO-level delta vs legacy `U8G2Display` to **`+15,952 B` to `+18,928 B`** (**`+15.6–18.5 KiB`** binary / `+16.0–18.9 KB` decimal):
  - **Optimizations:** (1) switched `sys_error_message` and `sys_gate_help` from `long_mode="scroll"` to `long_mode="dots"`, unlinking `u8g2gl_scroll_label.cpp.o` (`0 B` in `.text`/`.rodata`/`.data`/`.bss`, `0` symbols in `firmware.elf`); (2) switched `u8g2_font_helvR08_tf` (`2,180 B`, now `0 B` / `0` symbols) to `u8g2_font_helvR08_tr` (`1,041 B`, `-1,139 B`) across UI XMLs and `U8G2GLFaultScreen` plus ASCII `" | "` separator in `DiagnosticsScreen` (regenerated with local CLI `0.47.18`, runtime floor `0.29.8`, schema `0.7`; `u8g2_font_helvB14_tf` `3,681 B` preserved in `sample-app` for `°C`); (3) replaced `std::vector`/`std::string` snapshot and control-queue buffers in `U8G2GLDisplayModule` with bounded zero-heap `std::array`/`char[32]` buffers (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`; `0` symbols for `std::vector<BoardSnapshot>` / `std::vector<PendingControlCommand>`).
  - `root esp32dev`: `1,385,227 B` / `88.1%` (`60,672 B` RAM; **`-5,128 B`** = `-5.01 KiB` / `-5.13 KB` vs `PR-381`; `+15,952 B` = `+15.6 KiB` / `+16.0 KB` vs legacy; `.bin` `1,385,632 B`, `182.8 KiB` free)
  - `root esp32dev_ota`: `1,482,899 B` / `94.3%` (`67,608 B` RAM; **`-3,080 B`** = `-3.01 KiB` / `-3.08 KB` vs `PR-381`; `+18,928 B` = `+18.5 KiB` / `+18.9 KB` vs legacy; `.bin` `1,483,296 B`, `87.5 KiB` free; ELF free `89,965 B` = `87.9 KiB` / `90.0 KB`)
  - `root esp32s3nano`: `1,417,139 B` / `33.8%` (`62,932 B` RAM; **`-3,140 B`** = `-3.07 KiB` / `-3.14 KB` vs `PR-381`; `+17,208 B` = `+16.8 KiB` / `+17.2 KB` vs legacy; `.bin` `1,417,536 B`, `2,711.7 KiB` free)
  - `sample-app esp32dev`: `1,479,599 B` / `94.1%` (`61,060 B` RAM; **`-3,204 B`** = `-3.13 KiB` / `-3.20 KB` vs `PR-381`; `+17,136 B` = `+16.7 KiB` / `+17.1 KB` vs legacy; `.bin` `1,480,000 B`, `90.7 KiB` free)
  - `sample-app esp32dev_all_on`: `1,547,535 B` / `98.4%` (`68,988 B` RAM; **`-3,176 B`** = `-3.10 KiB` / `-3.18 KB` vs `PR-381`; `-6,184 B` = `-6.04 KiB` / `-6.18 KB` vs legacy; `.bin` `1,547,936 B`, `24.3 KiB` free; `WARN` ceiling unchanged)
  - `template-app esp32dev`: `1,346,855 B` / `85.6%` (`59,164 B` RAM; **`-3,252 B`** = `-3.18 KiB` / `-3.25 KB` vs `PR-381`; `+17,816 B` = `+17.4 KiB` / `+17.8 KB` vs legacy; `.bin` `1,347,264 B`, `220.3 KiB` free)
- **U8G2GL initial cutover flash baseline vs legacy `U8G2Display` (Dec 20–23 baselines, `PR-381`):** **`+19.9–21.8 KiB`** binary (`+20.3–22.3 KB` decimal) across all `PR-381` targets (targets not rebuilt in `PR-383` retain these baselines):
  - `root esp32dev`: `1,390,355 B` / `88.4%` (`+21,080 B`; see `PR-383` above)
  - `root esp32dev_ota`: `1,485,979 B` / `94.5%` (`+22,008 B`, `86,885 B` = `84.8 KiB` free; see `PR-383` above)
  - `root esp32s3nano`: `1,420,279 B` / `33.9%` (`+20,348 B`; see `PR-383` above)
  - `root esp32s3nano_ble_ota`: `1,839,451 B` / `43.9%` (`+21,484 B`; `PR-381` baseline, not rebuilt in `PR-383`)
  - `sample-app esp32dev`: `1,482,803 B` / `94.3%` (`+20,340 B`; see `PR-383` above)
  - `sample-app esp32dev_all_on`: `1,550,711 B` / `98.6%` via `WARN` log ceiling in `sample-app/sdkconfig.defaults.esp32dev_all_on` (overflowed at `100.8%` under `INFO`; see `PR-383` above)
  - `sample-app esp32s3nano_ble`: `1,826,127 B` / `43.5%` (`+22,280 B`; `PR-381` baseline, not rebuilt in `PR-383`)
  - `template-app esp32dev`: `1,350,107 B` / `85.8%` (`+21,068 B`; see `PR-383` above)
  - `crowpanel-128-rotary`: `1,947,775 B` / `46.4%` (`+32 B`; `PR-381` baseline, LVGL unaffected)
- **PROGMEM MCP schemas & streaming `tools/list` (`#320`):** Eliminates per-tool persistent `JsonDocument` heap allocations and monolithic `tools/list` response buffering.
- **ESP32-S3 PSRAM TLS & lwIP offload (`#321`):** Enabled `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` in `hardware/esp32s3nano/sdkconfig.defaults` and `hardware/crowpanel-128-rotary/sdkconfig.defaults`, keeping NimBLE (`CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y`) and flash-writing task stacks (`httpd`, `ota_worker`, `DataManager`, `Audit`, `loopTask`) in internal DRAM.

### Security
- **Anti-rollback & partition rollback validation:** Enforced `SECURITY_VERSION` pre-flash in `checkForUpdate()` / `performUpdateTask()` and post-boot in `markAppValid()` (`checkSecurityVersion()` fail-closed + `rollbackFirmware()`), and hardened `rollbackFirmware()` / `canRollback()` to validate the inactive OTA partition.
- **Fail-closed OTA verification:** Fixed `ota_signature` precondition (`Cause::NotConfigured` when `otaPublicKey == nullptr`, `Cause::FallbackEngaged` only under `OTA_ALLOW_UNSIGNED`), enforced fail-closed `POST /api/ota/upload` key and RSA-2048 checks, enforced Gate 3 `PROJECT_VER` + 288-byte `esp_app_desc_t.version` validation, and enforced manifest `size` + streaming SHA-256 checks.

### Migration Guide (`U8G2Display` → `U8G2GLDisplay`)
1. Replace `-D WITH_DISPLAY_U8G2` with `-D WITH_DISPLAY_U8G2GL` in `platformio.ini`, add `lib_deps = https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`, and add `lib_extra_dirs` pointing at your `uidesign/<target>/` folder exporting `library.json` name `U8G2GLUI`.
2. Replace `U8G2DisplayModule` includes/types with `U8G2GLDisplayModule` (`U8G2GLDisplay.hpp`).
3. Convert custom `IDisplayBoard` classes and `IU8G2SystemScreens` overrides into declarative U8G2GL XML screens (`schema="0.7"`) preserving the 8 contracted system/diagnostics screens and 31 `sys_*` / `diag_*` subjects, backed by thin `IU8G2GLScreen` controllers (see `sample-app/src/WeatherScreenController.{hpp,cpp}` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/`).
4. Regenerate deterministically via `python3 scripts/u8g2gl_generate.py` (no SCons `AddBuildMiddleware`).
5. Ensure unique basenames across all `modules/*/web/*` (`portalBuilder.py` exits on duplicate basenames).
6. Opt in to `-D WITH_U8G2GL_INPUT` only if your UI defines focus rings or `<event_cb>` handlers driven by `ButtonModule` / `EncoderModule`.
7. Note `/mod/display.json` schema v3 migrates legacy `sleepTimeout` automatically (`dimTimeout = sleepTimeout / 2`, `blankTimeout = sleepTimeout`).

### Release Gates & Follow-Ups
- **Mandatory hardware bench verification gate:** Validate on `esp32s3nano` + `esp32dev` SSD1322 following Tag → Build → Flash (`.agents/rules/03-versioning.md`) before final human merge.
- **Manual GitHub cleanup:** Close superseded draft PR `#292` on GitHub.
- **Completed in `PR-384`:** Deleted the 2 obsolete doc-sample exemptions in `scripts/check_doc_cpp_samples.py`, refreshed the `.github/workflows/ci.yml` size comment, added the CI `WITH_U8G2GL_INPUT` host test step, updated stale `U8G2DisplayModule` header comments, and wired thread-safe deferred brightness queueing on `DisplayServiceHelper::registerBrightnessRoute()`.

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
