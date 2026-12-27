---
schema_version: 1
wo_id: WO-384.1
pr_id: PR-384
title: Add optional deferred brightness callback hook to DisplayServiceHelper
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- lib/DisplayServiceHelper/DisplayServiceHelper.h
- lib/DisplayServiceHelper/DisplayServiceHelper.cpp
- test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && g++ -std=c++17 -fsyntax-only
  -Wall -Wextra -DUNIT_TEST -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\" -DBOARD_ID=\"native\"
  -DBOARD_HEADER=\"hardware/native/board.h\" -I lib/DisplayServiceHelper -I lib/DeepStackExecutor
  -I lib/OtaBootState -I lib/ConfigManifest -I lib/DeviceCrypto -I lib/Redactor -I
  lib/LogPipeline -I include -I hardware -I hardware/_common -I modules -I modules/Application
  -I modules/EventBus -I modules/DataManager -I modules/WebServer -I modules/ConfigManager
  -I modules/WifiManager -I modules/KeyManager -I modules/AuthManager -I modules/PreconditionEngine
  -I modules/MCPServer -I test/stubs/platform -I .pio/libdeps/native/ArduinoJson/src
  -I .pio/libdeps/native/U8g2/src -I .pio/libdeps/native/U8g2/src/clib -I . lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  && g++ -std=c++17 -fsyntax-only -DUNIT_TEST -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\"
  -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\" -I lib/DisplayServiceHelper
  -I lib/DeepStackExecutor -I lib/OtaBootState -I include -I hardware -I hardware/_common
  -I modules -I test/stubs/platform -I .pio/libdeps/native/ArduinoJson/src -I .pio/libdeps/native/googletest/googletest/include
  -I . test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp
max_attempts: 5
max_structural_failures: 2
spec_hash: 19488bbac06b81aaa8d717e73d87e1aa80aa8330d725d45fc21438ed86fa0ebd
completion: null
---

# WO-384.1 — Add optional deferred brightness callback hook to DisplayServiceHelper

## 1. Role & Objective

Add an optional deferred brightness callback hook on `DisplayServiceHelper::registerBrightnessRoute()` so display modules whose hardware bus (e.g., SPI on `U8G2GLDisplayModule`) and LittleFS persistence must run on `loopTask` can enqueue a deferred control command instead of calling `_display->setBrightness()` and `_saveCallback()` directly on the 8 KiB `httpd` task. Preserve 100% backward compatibility for existing 1-argument callers (such as `LVGLDisplayModule`) and unit-test both the default synchronous path and the deferred callback path.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY `lib/DisplayServiceHelper/DisplayServiceHelper.h`, `lib/DisplayServiceHelper/DisplayServiceHelper.cpp`, and `test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp`.
- **Forbidden:** Do NOT modify `modules/LVGLDisplay/`, `modules/U8G2GLDisplay/`, `platformio.ini`, or any other file. Do NOT invoke raw `pio`/`esptool` CLI commands (Rule 04).
- **Callback contract:** Use a raw function pointer (`using BrightnessCallback = void (*)(uint8_t value, void* ctx);`) + opaque `void* ctx` per framework convention (no `std::function`, GRAVE-05).
- **Newlib-nano printf safety:** Do not introduce any `%zu`/`%lld`/`%llu` format specifiers (`scripts/check_newlib_printf.py`).

## 3. Line-Item Instructions

1. **`lib/DisplayServiceHelper/DisplayServiceHelper.h`:**
   - Add `using BrightnessCallback = void (*)(uint8_t value, void* ctx);` alongside `SaveCallback` and `OtaPredicate`.
   - Update `registerBrightnessRoute` signature with backward-compatible default parameters:
     ```cpp
     void registerBrightnessRoute(PsychicHttpServer& server,
                                  BrightnessCallback onBrightness = nullptr,
                                  void* brightnessCtx = nullptr);
     ```
   - Document with Doxygen that when `onBrightness != nullptr`, the route validates and clamps `value` to `[0, 255]` and invokes `onBrightness(clamped, brightnessCtx)` without calling `_display->setBrightness()` or `_saveCallback()` on the HTTP task thread.

2. **`lib/DisplayServiceHelper/DisplayServiceHelper.cpp`:**
   - Update `DisplayServiceHelper::registerBrightnessRoute(PsychicHttpServer& server, BrightnessCallback onBrightness, void* brightnessCtx)`:
     - Capture `[this, onBrightness, brightnessCtx]` in the route lambda.
     - Keep existing validation (`body_required` 400, invalid JSON or missing integer `value` 400) and `[0, 255]` clamping.
     - When `onBrightness != nullptr`: call `onBrightness(static_cast<uint8_t>(value), brightnessCtx);` and skip calling `_display->setBrightness()` and `_saveCallback()`.
     - When `onBrightness == nullptr`: retain exact existing behavior (`_display->setBrightness(static_cast<uint8_t>(value)); if (_saveCallback) _saveCallback(_saveCtx);`).
     - Send `200`, `"application/json"`, `"{\"status\":\"ok\"}"` and return `ESP_OK`.

3. **`test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp`:**
   - Enhance `MockDisplayModuleForScreenshot` to record `int setBrightnessCalls = 0;` and `uint8_t lastBrightness = 0;` inside `setBrightness(uint8_t level)`.
   - Add a local request subclass overriding `bodyCStr()`/`body()`/`contentLength()`/`method()` for POST JSON testing.
   - Add unit tests covering:
     1. `BrightnessRouteDefaultAppliesDirectlyAndSaves`: 1-argument `registerBrightnessRoute(server)` applies clamped brightness (`-5`→`0`, `300`→`255`, `128`→`128`), invokes `_saveCallback`, and rejects empty/invalid/missing-value bodies with HTTP 400 (`ESP_FAIL`).
     2. `BrightnessRouteDeferredCallbackSkipsDirectSetAndSave`: 3-argument `registerBrightnessRoute(server, cb, &ctx)` invokes `cb(clampedValue, &ctx)` (testing clamping `<0`, `>255`, and mid-range) while `display.setBrightnessCalls == 0` and save callback count remains `0`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` and verify exit code `0`.
2. Stage and commit ONLY files in `allowed_files` (do not touch unrelated dirty workspace files).
3. Run `pa_wo_verify(wo_id: "WO-384.1", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and record Part II (`status: COMPLETED`, `completion`, and `## Completion Report`) cleanly.
4. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **`lib/DisplayServiceHelper/DisplayServiceHelper.h`:**
  - Added `#include <cstdint>` and `using BrightnessCallback = void (*)(uint8_t value, void* ctx);`.
  - Extended `registerBrightnessRoute` with backward-compatible defaults (`BrightnessCallback onBrightness = nullptr, void* brightnessCtx = nullptr`) and Doxygen documentation describing both synchronous and deferred behavior.
- **`lib/DisplayServiceHelper/DisplayServiceHelper.cpp`:**
  - Updated `DisplayServiceHelper::registerBrightnessRoute` to capture `[this, onBrightness, brightnessCtx]`, preserve JSON validation and `[0, 255]` clamping, and invoke `onBrightness(clamped, brightnessCtx)` without calling `_display->setBrightness()` or `_saveCallback()` when `onBrightness != nullptr` (preserving exact existing synchronous behavior when `onBrightness == nullptr`).
- **`test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp`:**
  - Extended `MockDisplayModuleForScreenshot` to track `setBrightnessCalls` and `lastBrightness`.
  - Added `PostJsonRequest` helper subclass overriding `body()`, `contentLength()`, `bodyCStr()`, and `method()`.
  - Added `BrightnessRouteDefaultAppliesDirectlyAndSaves` (clamping `-5`→`0`, `300`→`255`, `128`→`128`, save callback invocation, HTTP 400 / `ESP_FAIL` on empty/invalid/missing-value bodies) and `BrightnessRouteDeferredCallbackSkipsDirectSetAndSave` (clamping `-10`→`0`, `999`→`255`, `180`→`180`, invalid body rejection, verifying `setBrightnessCalls == 0` and `saveCalls == 0`).

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `python3 scripts/check_newlib_printf.py`: `check_newlib_printf: OK (0 violations)`.
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra ... lib/DisplayServiceHelper/DisplayServiceHelper.cpp`: exit 0 (0 warnings in modified files).
  - `g++ -std=c++17 -fsyntax-only ... test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp`: exit 0.
- **Host gtest execution (`tmp/test_displayServiceHelper`, cleaned up after run):** **PASSED (`5/5` tests)**
  - `ScreenshotUsesExecutorWhenAvailable` — OK
  - `ScreenshotUsesStoredPNGWhenExecutorNotAvailable` — OK
  - `ScreenshotOTAGate` — OK
  - `BrightnessRouteDefaultAppliesDirectlyAndSaves` — OK
  - `BrightnessRouteDeferredCallbackSkipsDirectSetAndSave` — OK
- **Commit:** `857ef9e5` (`feat(display): add optional deferred brightness callback to DisplayServiceHelper`, `PA-WorkOrder: WO-384.1`; strictly the 3 `allowed_files`).
- **`pa wo verify WO-384.1 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`:**
  - `pa_wo_verify` MCP tool was not exposed in session; executed `/Users/mcneillm/.local/bin/pa wo verify WO-384.1 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`.
  - **Exited with code 1** solely due to pre-existing unrelated dirty/untracked files outside `allowed_files` (legacy `.agents/plugins/principal-architect-workspace/pr-144..pr-383`, `.agents/plugins/principal-architect-workspace/programme-u8g2gl-display/PROGRAM.md`, and `.memory/**`).
  - None of the 3 `WO-384.1` files were flagged; unrelated dirty files were left untouched and no cryptographic receipt was fabricated (awaiting PA reconciliation).
