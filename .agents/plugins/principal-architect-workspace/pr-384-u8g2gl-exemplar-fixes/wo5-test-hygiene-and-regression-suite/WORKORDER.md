---
schema_version: 1
wo_id: WO-384.5
pr_id: PR-384
title: Deduplicate native U8g2 test stubs and add comprehensive PR-384 regression
  tests
complexity: standard
depends_on:
- WO-384.3
status: COMPLETED
allowed_files:
- test/test_helpers/test_native_u8g2_hooks.h
- test/test_helpers/u8g2_native_stubs.c
- test/test_unit/test_u8g2glDisplay/**
- test/test_unit/test_mcpServer/u8g2_native_stubs.c
- test/test_unit/test_mcpServer/test_native_u8g2_hooks.h
- test/test_unit/test_mcpServer/test_displayMcpTools.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && test -f test/test_helpers/u8g2_native_stubs.c
  && test -f test/test_helpers/test_native_u8g2_hooks.h && test ! -f test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h
  && test ! -f test/test_unit/test_mcpServer/test_native_u8g2_hooks.h && cc -fsyntax-only
  -I .pio/libdeps/native/U8g2/src -I .pio/libdeps/native/U8g2/src/clib -I test/test_helpers
  test/test_helpers/u8g2_native_stubs.c && g++ -std=c++17 -fsyntax-only -DUNIT_TEST
  -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\" -DWITH_OTA -DWITH_DISPLAY_U8G2GL
  -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\" -DU8G2_WITHOUT_FONT_ROTATION
  -DU8G2_WITHOUT_UNICODE -I modules/U8G2GLDisplay -I uidesign/ssd1322-256x64/u8g2gl/generated
  -I .pio/libdeps/native/u8g2gl/src -I .pio/libdeps/native/U8g2/src -I .pio/libdeps/native/U8g2/src/clib
  -I .pio/libdeps/native/ArduinoJson/src -I .pio/libdeps/native/googletest/googletest/include
  -I include -I modules -I modules/EventBus -I modules/ConfigManager -I modules/MCPServer
  -I modules/WifiManager -I modules/Application -I modules/DataManager -I modules/WebServer
  -I modules/KeyManager -I modules/AuthManager -I modules/PreconditionEngine -I lib/DisplayServiceHelper
  -I lib/DeepStackExecutor -I lib/OtaBootState -I lib/ConfigManifest -I lib/DeviceCrypto
  -I lib/Redactor -I lib/LogPipeline -I hardware -I hardware/_common -I test/stubs/platform
  -I . test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp test/test_unit/test_u8g2glDisplay/test_config.cpp
  test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp test/test_unit/test_mcpServer/test_displayMcpTools.cpp
  && g++ -std=c++17 -fsyntax-only -DUNIT_TEST -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\"
  -DWITH_OTA -DWITH_DISPLAY_U8G2GL -DWITH_U8G2GL_INPUT -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\"
  -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE -I modules/U8G2GLDisplay -I
  uidesign/ssd1322-256x64/u8g2gl/generated -I .pio/libdeps/native/u8g2gl/src -I .pio/libdeps/native/U8g2/src
  -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/ArduinoJson/src -I .pio/libdeps/native/googletest/googletest/include
  -I include -I modules -I modules/EventBus -I modules/ConfigManager -I modules/MCPServer
  -I modules/WifiManager -I modules/Application -I modules/DataManager -I modules/WebServer
  -I modules/KeyManager -I modules/AuthManager -I modules/PreconditionEngine -I lib/DisplayServiceHelper
  -I lib/DeepStackExecutor -I lib/OtaBootState -I lib/ConfigManifest -I lib/DeviceCrypto
  -I lib/Redactor -I lib/LogPipeline -I hardware -I hardware/_common -I test/stubs/platform
  -I . test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp
max_attempts: 5
max_structural_failures: 2
spec_hash: 723376a701dad2a4befd2c7fd38e2450117c5d47d08900ee4cc222a5c5ae16b8
completion: null
---

# WO-384.5 — Deduplicate native U8g2 test stubs and add comprehensive PR-384 regression tests

## 1. Role & Objective

Consolidate the duplicated 572-line `u8g2_native_stubs.c` and `test_native_u8g2_hooks.h` into `test/test_helpers/` and expand unit test coverage across `test_u8g2glDisplay/` and `test_mcpServer/` to lock in every P0/P1/P2 fix from `WO-384.3`.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY `test/test_helpers/test_native_u8g2_hooks.h`, `test/test_helpers/u8g2_native_stubs.c`, `test/test_unit/test_u8g2glDisplay/**`, `test/test_unit/test_mcpServer/u8g2_native_stubs.c`, `test/test_unit/test_mcpServer/test_native_u8g2_hooks.h`, and `test/test_unit/test_mcpServer/test_displayMcpTools.cpp`.
- **Forbidden:** Do NOT edit `platformio.ini`, `modules/U8G2GLDisplay/`, `lib/`, or any other test directory. Do NOT invoke raw `pio`/`esptool` CLI commands (Rule 04).
- **PlatformIO stub compilation rule:** Because `platformio.ini` runs each `test_unit/<suite>` folder independently (`test_filter = test_unit/*, test_native/*`), keep a thin 3-line wrapper `u8g2_native_stubs.c` in both `test_u8g2glDisplay/` and `test_mcpServer/` containing `#include "../../test_helpers/u8g2_native_stubs.c"` so PlatformIO links the single canonical C implementation into each suite with zero duplication.
- **Newlib-nano printf safety:** Do not introduce `%zu`, `%lld`, or `%llu`.

## 3. Line-Item Instructions

1. **Deduplicate native U8g2 stubs into `test/test_helpers/`:**
   - Create `test/test_helpers/test_native_u8g2_hooks.h` (canonical header moved from `test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h`, with updated module header comment).
   - Create `test/test_helpers/u8g2_native_stubs.c` (canonical C implementation moved from `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c`, with updated module header comment; keeps `#include "clib/u8g2.h"`, `#include "clib/u8x8.h"`, `#include "test_native_u8g2_hooks.h"`).
   - Delete `test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h` and `test/test_unit/test_mcpServer/test_native_u8g2_hooks.h`.
   - Replace both `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` and `test/test_unit/test_mcpServer/u8g2_native_stubs.c` with thin wrappers:
     ```c
     /* Shared native U8g2 stubs — canonical source lives in test/test_helpers/. */
     #include "../../test_helpers/u8g2_native_stubs.c"
     ```
   - Update `#include "test_native_u8g2_hooks.h"` → `#include "../../test_helpers/test_native_u8g2_hooks.h"` in all `.cpp` files in `test/test_unit/test_u8g2glDisplay/` and in `test/test_unit/test_mcpServer/test_displayMcpTools.cpp`.

2. **Update existing tests for P0/P1 behavioral fixes (`test_carousel_and_events.cpp` & `test_u8g2gl_input.cpp`):**
   - `CarouselAddRemoveClearSuspendShowNextPrev`: after `car.resume()`, verify `car.tick(5000)` latches `_lastRotationMs = 5000` (stays on `s3`) and `car.tick(6000)` advances to `s1` (verifying `resume()` resets `_lastRotationMs`!).
   - `ScreensaverFullSleepLifecycleAndWake`: after `ss.resetActivity()`, call `ss.tick(10000, display, 200, 256, 64)` to latch `_lastActivityMs = 10000` (mirroring `LVGLDisplay`), then verify `10999` awake, `11000` dimmed, `13000` blanked, and wake.
   - `ScreensaverDimOnlyForceTimeoutWraparoundAndTime`: after `ss.resetActivity()`, call `ss.tick(0xFFFFFF00U, ...)` to latch `_lastActivityMs = 0xFFFFFF00U`, then verify both non-expiration AND expiration across 32-bit rollover.
   - `ClearModalWhileDimmedPreservesDimContrast` (`test_carousel_and_events.cpp:456-470`) and `DisabledInputIsStrictNoOp` (`test_u8g2gl_input.cpp:108-127`): add an initial latching `display.tick(1000)` right after `display.clearStatus()` so `_lastActivityMs = 1000` is latched before advancing `s_nowMs` to `1500` / `2000`.

3. **Add comprehensive regression tests in `test/test_unit/test_u8g2glDisplay/`:**
   - **In `test_carousel_and_events.cpp`:**
     - `ScreensaverClockSkewUnderflowDoesNotDimOrBlank`: latch activity at `1000`, call `tick(999)` (1 ms backward skew) and `tick(500)` — assert `!isDimmed() && !isBlanked()`. Also verify `U8G2GLDisplayModule` with `resetActivity()` + `tick(now)` where `_tickCb` is 1 ms ahead does NOT trigger false dim/blank!
     - `ScreensaverTrue32BitRolloverNonExpirationAndExpiration`: `dimTimeout = 1000`, `blankTimeout = 2000`; latch at `0xFFFFFF00U`; at `0x00000100U` (`512 ms` elapsed) assert `!isDimmed() && !isBlanked()`; at `0x000002E8U` (`1000 ms` elapsed) assert `isDimmed() && !isBlanked()`; at `0x000006D0U` (`2000 ms` elapsed) assert `isBlanked()`.
     - `ScreensaverBlankTimeoutZeroNeverBlanks`: `FullSleep`, `dimTimeout = 500`, `blankTimeout = 0`; latch at `1000`; dims at `1500`; stays dimmed and `!isBlanked()` at `500000`!
     - `DisplayMessageDurationMsAutoExpiresModal`: publish `DisplayMessagePayload{"Transient", 1500}`; stays visible on `tick(now + 1000)`; auto-clears modal on `tick(now + 1500)`. Also verify `durationMs == 0` stays visible indefinitely.
     - `OtaFailurePreservesStatusMessage`: verify `OtaProgressScreenController::setComplete(false, "SHA-256 mismatch")` sets `sys_ota_status` to `"SHA-256 mismatch"` (and `nullptr`/`""` defaults to `"FAILED"`), and verify via deferred `ApplicationEvents::OTA_PROGRESS` event (`complete=true, success=false, status="Verify failed"`).
     - `CarouselRemoveAndEvictInvokeDeactivateAndActivate`: removing the active screen calls `onDeactivate()` on it and `onActivate()` on the next screen; evicting an expired active screen calls `onDeactivate()` on the expired screen and `onActivate()` on the replacement; `maxHoldMs` near `UINT32_MAX - interval` does not overflow.
     - `AppConfiguringCopiesStringsIntoBoundedBuffers`: publish `AppConfiguringPayload` pointing at stack buffers, overwrite those stack buffers BEFORE `tick()`, verify `WiFiWizard` / `GateHelper` still receive the copied strings cleanly.
   - **In `test_config.cpp`:**
     - `ScreensaverPolicyConfigRoundTripAndDefaultFallback`: verify `"DimOnly"` / `"FullSleep"` round-trip through `applyConfig`/`serializeConfig`, missing key defaults to `"FullSleep"` (schema v3 backward compat), `resetConfig()` restores `"FullSleep"`, and `setSleepTimeout(60000)` sets both `dimTimeout == 30000` and `blankTimeout == 60000`.
   - **In `test_diagnostics.cpp`:**
     - `DiagnosticsScreenRefreshesImmediatelyBelowOneSecondAndUpdatesHostname`: verify `DiagnosticsScreen::tick(100)` (`< 1000 ms`) refreshes immediately via `_hasRefreshed`, formats `WiFi.localIP()` octets cleanly without heap String, and updates `diag_hostname` when hostname changes on subsequent tick.
   - **In `test_lifecycle.cpp`:**
     - `HttpPostRoutesFlipSleepIntervalClockFontSize`: test `POST /api/display/flip`, `POST /api/display/sleep` (`enabled`, `dimTimeout`, `blankTimeout`, `timeout`, `screensaverPolicy`, `action: sleep/wake`), `POST /api/display/interval`, `POST /api/display/clockFontSize` (valid + clamping + empty/malformed JSON 400), plus `GET /api/display/status` returning `"screensaverPolicy"` and consistent fields from stack buffer.
     - `CustomBootLogoWiresXbmSource`: construct `U8G2GLDisplayModule` with a non-null `U8G2GLBootLogo`, call `begin()`, verify `ui_sys_boot_boot_logo.get_src() == customLogoBits`.
   - **In `test_u8g2gl_input.cpp` (`#ifdef WITH_U8G2GL_INPUT`):**
     - `FaultModeDiscardsQueuedInputWithoutDispatch`: configure `g_native_u8g2_use_256x64 = 0` (`isFaultMode() == true`), publish button clicks and encoder rotations, call `tick()`, verify zero hits and no crash.
     - `ActiveScreenSyncedBeforeInputDrainOnSameTick`: call `showModal(&testScr.wrapper)` and immediately publish `button.click` BEFORE any `tick()`, call `tick(s_nowMs)` ONCE, and assert `s_hits.size() == 1` on `testScr.item0`!
   - **In `test/test_unit/test_mcpServer/test_displayMcpTools.cpp`:**
     - Add tests verifying `display_status` returns `screensaverPolicy` and `screensaver.policy` and `display_control` accepts `screensaverPolicy: "DimOnly"` / `"FullSleep"` (and ignores invalid policy strings safely).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` and verify exit code `0`.
2. Stage and commit ONLY files in `allowed_files` (including the git deletions of the two removed duplicate `test_native_u8g2_hooks.h` files).
3. Run `pa_wo_verify(wo_id: "WO-384.5", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and complete Part II of `WORKORDER.md`.
4. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **Deduplicated native U8g2 stubs into `test/test_helpers/`:**
  - Created canonical `test/test_helpers/test_native_u8g2_hooks.h` and `test/test_helpers/u8g2_native_stubs.c`.
  - Removed duplicate `test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h` and `test/test_unit/test_mcpServer/test_native_u8g2_hooks.h`.
  - Replaced both `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` and `test/test_unit/test_mcpServer/u8g2_native_stubs.c` with thin wrappers including `../../test_helpers/u8g2_native_stubs.c`.
  - Updated `#include "test_native_u8g2_hooks.h"` → `#include "../../test_helpers/test_native_u8g2_hooks.h"` across all `test_u8g2glDisplay/*.cpp` (`test_carousel_and_events.cpp`, `test_config.cpp`, `test_lifecycle.cpp`, `test_render_gating.cpp`, `test_snapshot.cpp`, `test_u8g2gl_input.cpp`) and `test/test_unit/test_mcpServer/test_displayMcpTools.cpp`.
- **Updated existing tests for P0/P1 behavioral fixes:**
  - `CarouselAddRemoveClearSuspendShowNextPrev`: verified `resume()` latches `_lastRotationMs = 5000` on first tick (stays on `s3`) and advances to `s1` on `tick(6000)`.
  - `ScreensaverFullSleepLifecycleAndWake`: added latching `ss.tick(10000, ...)` after `ss.resetActivity()`.
  - `ScreensaverDimOnlyForceTimeoutWraparoundAndTime`: added latching `ss.tick(0xFFFFFF00U, ...)` and verified both non-expiration (`0x00000080U`) and expiration (`0x00000200U`) across 32-bit rollover.
  - `ClearModalWhileDimmedPreservesDimContrast` and `DisabledInputIsStrictNoOp`: added latching `display.tick(1000)` right after `display.clearStatus()`.
- **Added PR-384 regression tests:**
  - `test_carousel_and_events.cpp`: `ScreensaverClockSkewUnderflowDoesNotDimOrBlank`, `ScreensaverTrue32BitRolloverNonExpirationAndExpiration`, `ScreensaverBlankTimeoutZeroNeverBlanks`, `DisplayMessageDurationMsAutoExpiresModal`, `OtaFailurePreservesStatusMessage`, `CarouselRemoveAndEvictInvokeDeactivateAndActivate`, `AppConfiguringCopiesStringsIntoBoundedBuffers`.
  - `test_config.cpp`: `ScreensaverPolicyConfigRoundTripAndDefaultFallback` (including schema v3 missing-key fallback, `resetConfig()`, and `setSleepTimeout(60000)`).
  - `test_diagnostics.cpp`: `DiagnosticsScreenRefreshesImmediatelyBelowOneSecondAndUpdatesHostname` (`< 1000 ms` initial refresh, octet IP formatting, and hostname refresh on subsequent tick).
  - `test_lifecycle.cpp`: `HttpPostRoutesFlipSleepIntervalClockFontSize` (valid/clamped/400 error cases + `GET /api/display/status` `screensaverPolicy`) and `CustomBootLogoWiresXbmSource`.
  - `test_u8g2gl_input.cpp` (`#ifdef WITH_U8G2GL_INPUT`): `FaultModeDiscardsQueuedInputWithoutDispatch` and `ActiveScreenSyncedBeforeInputDrainOnSameTick`.
  - `test_displayMcpTools.cpp`: `Status_DefaultScreensaverPolicy_IsFullSleep` and `Control_ScreensaverPolicy_UpdatesAndIgnoresInvalid`.

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `check_newlib_printf: OK (0 violations)`
  - Canonical stub files present in `test/test_helpers/`, duplicate `test_native_u8g2_hooks.h` files removed.
  - `cc -fsyntax-only` on `test/test_helpers/u8g2_native_stubs.c` and `g++ -std=c++17 -fsyntax-only` across all test files (both without and with `-DWITH_U8G2GL_INPUT`): **0 errors**.
- **Native host GoogleTest runtime execution (built in `tmp/wo5-test/` and cleaned up):**
  - `test_u8g2glDisplay` (without `WITH_U8G2GL_INPUT`): **46/46 PASSED**.
  - `test_u8g2gl_input` (with `-DWITH_U8G2GL_INPUT`): **7/7 PASSED**.
  - `test_displayMcpTools`: **36/36 PASSED**.
- **Commit (13 changed/renamed/deleted files strictly within `allowed_files`):** `2132653eb616cca983a7fbfc5de39120fab8c8d7` (`test(display): deduplicate native U8g2 stubs and add PR-384 regression suite`, `PA-WorkOrder: WO-384.5`).
- **`pa wo verify WO-384.5`:** Reported only pre-existing unrelated dirty/untracked legacy PA workspace files and `.memory/**` outside `allowed_files`; zero `WO-384.5` files were flagged; unrelated dirty files were left untouched.
