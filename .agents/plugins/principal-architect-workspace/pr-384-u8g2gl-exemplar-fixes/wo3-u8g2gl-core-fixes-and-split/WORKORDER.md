---
schema_version: 1
wo_id: WO-384.3
pr_id: PR-384
title: Core U8G2GLDisplay P0/P1/P2 timing, SPI safety, screensaverPolicy, and exemplar
  split
complexity: architect
depends_on:
- WO-384.1
- WO-384.2
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp
- modules/U8G2GLDisplay/U8G2GLScreensaverController.cpp
- modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp
- modules/U8G2GLDisplay/U8G2GLCarouselEngine.cpp
- modules/U8G2GLDisplay/screens/SystemScreens.hpp
- modules/U8G2GLDisplay/screens/SystemScreens.cpp
- modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp
- modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp
- modules/U8G2GLDisplay/U8G2GLDisplay.hpp
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- modules/U8G2GLDisplay/U8G2GLDisplayWeb.cpp
- modules/U8G2GLDisplay/U8G2GLDisplayMCP.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && g++ -std=c++17 -fsyntax-only
  -Wall -Wextra -DUNIT_TEST -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\" -DWITH_OTA
  -DWITH_DISPLAY_U8G2GL -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\"
  -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE -I modules/U8G2GLDisplay -I
  uidesign/ssd1322-256x64/u8g2gl/generated -I .pio/libdeps/native/u8g2gl/src -I .pio/libdeps/native/U8g2/src
  -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/ArduinoJson/src -I include
  -I modules -I modules/EventBus -I modules/ConfigManager -I modules/MCPServer -I
  modules/WifiManager -I modules/Application -I modules/DataManager -I modules/WebServer
  -I modules/KeyManager -I modules/AuthManager -I modules/PreconditionEngine -I lib/DisplayServiceHelper
  -I lib/DeepStackExecutor -I lib/OtaBootState -I lib/ConfigManifest -I lib/DeviceCrypto
  -I lib/Redactor -I lib/LogPipeline -I hardware -I hardware/_common -I test/stubs/platform
  -I . modules/U8G2GLDisplay/U8G2GLScreensaverController.cpp modules/U8G2GLDisplay/U8G2GLCarouselEngine.cpp
  modules/U8G2GLDisplay/screens/SystemScreens.cpp modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp
  modules/U8G2GLDisplay/U8G2GLDisplay.cpp modules/U8G2GLDisplay/U8G2GLDisplayWeb.cpp
  modules/U8G2GLDisplay/U8G2GLDisplayMCP.cpp && g++ -std=c++17 -fsyntax-only -Wall
  -Wextra -DUNIT_TEST -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\" -DWITH_OTA -DWITH_DISPLAY_U8G2GL
  -DWITH_U8G2GL_INPUT -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\"
  -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE -I modules/U8G2GLDisplay -I
  uidesign/ssd1322-256x64/u8g2gl/generated -I .pio/libdeps/native/u8g2gl/src -I .pio/libdeps/native/U8g2/src
  -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/ArduinoJson/src -I include
  -I modules -I modules/EventBus -I modules/ConfigManager -I modules/MCPServer -I
  modules/WifiManager -I modules/Application -I modules/DataManager -I modules/WebServer
  -I modules/KeyManager -I modules/AuthManager -I modules/PreconditionEngine -I lib/DisplayServiceHelper
  -I lib/DeepStackExecutor -I lib/OtaBootState -I lib/ConfigManifest -I lib/DeviceCrypto
  -I lib/Redactor -I lib/LogPipeline -I hardware -I hardware/_common -I test/stubs/platform
  -I . modules/U8G2GLDisplay/U8G2GLDisplay.cpp
max_attempts: 5
max_structural_failures: 2
spec_hash: 9b1c1f28e7abe17198b7444e05cd52348a624e80e90899a71500d239f1317009
completion: null
---

# WO-384.3 — Core U8G2GLDisplay P0/P1/P2 timing, SPI safety, screensaverPolicy, and exemplar split

## 1. Role & Objective

Resolve all P0/P1/P2 correctness, thread-safety, and architectural findings in `modules/U8G2GLDisplay/` and elevate it to framework exemplar quality:
- Uniform 32-bit `uint32_t` monotonic timestamps with wrap-safe & skew-safe elapsed arithmetic (`static_cast<int32_t>(now - since) < 0 ? 0U : (now - since)`).
- Latch `_lastActivityMs = currentMs` inside `U8G2GLScreensaverController::tick(currentMs)` via atomic `_activityResetPending`, fix `blankTimeout == 0` ("Never"), and wire `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`) end-to-end across config, REST, and MCP.
- Wire `DisplayServiceHelper::registerBrightnessRoute()` deferred callback so SPI contrast and LittleFS persistence never execute on the `httpd` task.
- Fix `DisplayMessagePayload::durationMs` auto-expiry, OTA failure reason text preservation, `u8g2gl_set_active_screen()` before `_drainPendingInput()`, bounded `AppConfiguringPayload` & `PreconditionHealthPayload` snapshots (zero `std::vector` in EventBus queues), `_bootLogo` wiring (`ui_sys_boot_boot_logo.set_src(...)`), removal of dead `_actionableGateName` & `DATA_SOURCE_HEALTH`, removal of redundant `vTaskDelay(1)`, revision-throttled `_syncStatusSnapshot()`, `DiagnosticsScreen` zero-heap octet IP + `_hasRefreshed` + hostname refresh, and `U8G2GLCarouselEngine` lifecycle/overflow/`resume()` fixes.
- Split monolithic `U8G2GLDisplay.cpp` cleanly into `U8G2GLDisplay.cpp`, `U8G2GLDisplayWeb.cpp`, and `U8G2GLDisplayMCP.cpp` with shared `parseJsonBody()`, single-source clamping helpers, stack `char[384]` `/api/display/status` serialization, and consistent `snap` reads in MCP `display_status`.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY the 12 files listed in `allowed_files` under `modules/U8G2GLDisplay/`.
- **Forbidden:** Do NOT edit `modules/U8G2GLDisplay/README.md`, `lib/DisplayServiceHelper/`, `uidesign/`, `sample-app/`, or `test/`. Do NOT invoke raw `pio`/`esptool` CLI commands (Rule 04).
- **ArduinoJson v7 `char[N]` rule:** ALWAYS cast fixed `char[N]` fields via `static_cast<const char*>(field)` when assigning into `JsonDocument` / `JsonObject`.
- **Newlib-nano printf safety:** NEVER use `%zu`, `%lld`, or `%llu`. When formatting `uint32_t` with `%lu`, cast via `static_cast<unsigned long>(val)` (or `static_cast<unsigned>(val)` with `%u`) so both 32-bit ESP32 and 64-bit LP64 host compile with zero `-Wformat` warnings and pass `scripts/check_newlib_printf.py`.
- **`WITH_U8G2GL_INPUT`-off zero-overhead parity:** When `WITH_U8G2GL_INPUT` is undefined, zero input fields, includes, subscriptions, or `u8g2gl_dispatch()` calls may be compiled.
- **No scroll label / no `helvR08_tf`:** Do not reference `u8g2gl_scroll_label` or `u8g2_font_helvR08_tf`.
- **Header include ordering:** Any `.cpp` that touches generated UI symbols MUST include `"ui.hpp"` (or `"U8G2GLDisplay.hpp"`, which includes `"ui.hpp"` first) before any U8G2GL runtime header.

## 3. Line-Item Instructions

### 3.1 Wrap-Safe Monotonic Helper (shared inline helper)
Define a small inline helper (e.g. in `U8G2GLScreensaverController.hpp` or a small inline function visible to the module files, or `static inline uint32_t u8g2glElapsedMs(uint32_t nowMs, uint32_t sinceMs)`):
```cpp
inline uint32_t u8g2glElapsedMs(uint32_t nowMs, uint32_t sinceMs) {
    const uint32_t diff = nowMs - sinceMs;
    return (static_cast<int32_t>(diff) < 0) ? 0U : diff;
}
```
Notice how this handles BOTH:
- Backward clock skew (`nowMs = 999, sinceMs = 1000` → `diff = 0xFFFFFFFF`, `int32_t(diff) == -1 < 0` → returns `0U`!), AND
- True 32-bit `millis()` rollover (`nowMs = 0x00000100U, sinceMs = 0xFFFFFF00U` → `diff = 0x00000200U = 512`, `int32_t(diff) == +512 >= 0` → returns `512U`!).

### 3.2 `U8G2GLScreensaverController.{hpp,cpp}`
1. Convert all monotonic ms constants, fields, and method signatures from `unsigned long` to `uint32_t` (`DEFAULT_DIM_TIMEOUT_MS`, `DEFAULT_BLANK_TIMEOUT_MS`, `BOUNCE_INTERVAL_MS`, `setDimTimeout`, `getDimTimeout`, `setBlankTimeout`, `getBlankTimeout`, `_dimTimeoutMs`, `_blankTimeoutMs`, `_lastActivityMs`, `_lastBounceMs`).
2. Update `getClockDimensions()` heights to match WO-384.2 `screen_sys_screensaver.xml`:
   - `case 1`: `width = 36; height = 12;`
   - `case 2` (default): `width = 48; height = 15;` (was `14`)
   - `case 3`: `width = 56; height = 17;` (was `16`)
3. Add lock-free atomic flags & revision tracking:
   - `std::atomic<bool> _activityResetPending{true};` (starts `true` so the first `tick(currentMs)` latches `_lastActivityMs = currentMs`!).
   - `std::atomic<bool> _forceTimeoutPending{false};`
   - `std::atomic<bool> _wakeRequested{false};`
   - `bool _forcedTimeout = false;`
   - `uint32_t _revision = 0;` + `uint32_t revision() const { return _revision; }` (increment `_revision` in `setEnabled`, `setDimTimeout`, `setBlankTimeout`, `setPolicy`, `setClockFontSize`, `_dim`, `_blank`, `_wake`).
4. Implement thread-safe `resetActivity()` and `forceTimeout()` WITHOUT calling `millis()` / `_nowMs()`:
   - `resetActivity()`:
     - `_forceTimeoutPending.store(false, std::memory_order_release);`
     - `_activityResetPending.store(true, std::memory_order_release);`
   - `forceTimeout()`:
     - `_activityResetPending.store(false, std::memory_order_release);`
     - `_forceTimeoutPending.store(true, std::memory_order_release);`
   - Keep `setTickSource(u8g2gl_tick_cb_t)` as a harmless compatibility method if callers call it (or store `_tickCb`), while ensuring `resetActivity()` and `forceTimeout()` NEVER read `_nowMs()` so clock skew between tasks or between `Application::tick()`'s `now` and `millis()` is impossible!
5. Inside `tick(uint32_t currentMs, U8G2& display, uint8_t activeBrightness, uint16_t displayWidth, uint16_t displayHeight)`:
   - Resolve `displayWidth`/`displayHeight` if 0.
   - Check `const bool activityReset = _activityResetPending.exchange(false, std::memory_order_acq_rel);`
   - Check `const bool wakeReq = _wakeRequested.exchange(false, std::memory_order_acq_rel);`
   - If `activityReset`:
     - `_lastActivityMs = currentMs;`
     - `_forcedTimeout = false;`
     - If `_dimmed || _blanked`: call `_wake(display, activeBrightness); return;`
   - Else if `wakeReq`:
     - `_lastActivityMs = currentMs;`
     - `_forcedTimeout = false;`
     - If `_dimmed || _blanked`: call `_wake(display, activeBrightness); return;`
   - If `_forceTimeoutPending.exchange(false, std::memory_order_acq_rel)`:
     - `_forcedTimeout = true;`
   - If `!_enabled || (_dimTimeoutMs == 0U && !_forcedTimeout)`: return.
   - Compute `const uint32_t elapsed = u8g2glElapsedMs(currentMs, _lastActivityMs);`
   - Dim transition:
     ```cpp
     if (!_dimmed && (_forcedTimeout || elapsed >= _dimTimeoutMs)) {
         _dim(display, currentMs, displayWidth, displayHeight);
         return;
     }
     ```
   - Blank transition (**fix `blankTimeout == 0` ("Never")**!):
     ```cpp
     if (_dimmed && !_blanked &&
         _policy == U8G2GLScreensaverPolicy::FullSleep &&
         _blankTimeoutMs > 0U &&
         (_forcedTimeout || elapsed >= _blankTimeoutMs)) {
         _blank(display);
         _forcedTimeout = false;
         return;
     }
     ```
     (If `_dimmed && _forcedTimeout` and blanking is disabled by `DimOnly` or `_blankTimeoutMs == 0U`, clear `_forcedTimeout = false` so bounce continues cleanly.)
   - Bounce step: use `u8g2glElapsedMs(currentMs, _lastBounceMs) >= BOUNCE_INTERVAL_MS`.
   - In `setEnabled(bool enabled)`: if `!_enabled && (_dimmed || _blanked)` set `_wakeRequested.store(true, std::memory_order_release);` and increment `_revision`.

### 3.3 `U8G2GLCarouselEngine.{hpp,cpp}`
1. Convert all monotonic ms constants, fields, and signatures from `unsigned long` to `uint32_t` (`DEFAULT_INTERVAL_MS`, `DEFAULT_MAX_HOLD_MS`, `show`, `nextScreen`, `previousScreen`, `setInterval`, `getInterval`, `setMaxHoldMs`, `getMaxHoldMs`, `tick`, `_lastRotationMs`, `_intervalMs`, `_maxHoldMs`).
2. Add `uint32_t _revision = 0;` + `uint32_t revision() const { return _revision; }` incremented on every structural/active-index/suspension/interval change (`add`, `remove`, `clear`, `show`, `nextScreen`, `previousScreen`, `suspend`, `resume`, `setInterval`, `_evictExpired` when any removed, `_advance` when active changes).
3. Fix `remove(IU8G2GLScreen* screen)`:
   - Detect `const bool wasActive = (removedIndex == _activeIndex);`
   - If `wasActive`: call `screen->onDeactivate();` before erasing.
   - Erase and adjust `_activeIndex`.
   - If `wasActive`: `IU8G2GLScreen* nextActive = currentScreen(); if (nextActive != nullptr) { nextActive->onActivate(); }`
4. Fix `resume()`:
   - Add `bool _resetRotationOnResume = false;`
   - In `resume()`: `_suspended = false; _resetRotationOnResume = true; ++_revision;` (also provide optional `void resume(uint32_t currentMs)` or latch `_lastRotationMs = currentMs; _resetRotationOnResume = false;` at the top of `tick(uint32_t currentMs)` so callers of 0-arg `resume()` get a full interval starting from the next tick!).
   - In `show()`, `nextScreen()`, `previousScreen()`, `clear()`: clear `_resetRotationOnResume = false;`.
5. Fix `_evictExpired()` and `_advance()` lifecycle:
   - In `_evictExpired()`: when an expired screen at `removedIndex == _activeIndex` is evicted, call `(*it)->onDeactivate();` before erasing! (Handle carefully when multiple screens expire in one pass: track `IU8G2GLScreen* activePtr = currentScreen();`, compare `*it == activePtr` before erasing so `onDeactivate()` is called on the true outgoing active screen exactly once!).
   - In `_advance()`: since `_evictExpired()` already called `outgoing->onDeactivate()` when `activeRemoved == true`, call `outgoing->onDeactivate()` ONLY when `!activeRemoved && outgoing != incoming && outgoing != nullptr`. Call `incoming->onActivate()` whenever `incoming != nullptr && incoming != outgoing`.
6. Fix `tick(uint32_t currentMs)` overflow & skew safety:
   - If `_suspended`, return.
   - If `_resetRotationOnResume`: `_lastRotationMs = currentMs; _resetRotationOnResume = false;`
   - `const uint32_t heldMs = u8g2glElapsedMs(currentMs, _lastRotationMs);`
   - When `heldMs >= _intervalMs` and `prevActive != nullptr && !prevActive->canAdvance()`:
     - Use overflow-safe `(heldMs - _intervalMs) <= _maxHoldMs` (never `heldMs <= _intervalMs + _maxHoldMs`!).
   - Format `_maxHoldMs` in `ESP_LOGW` with `static_cast<unsigned long>(_maxHoldMs)`.

### 3.4 `screens/SystemScreens.{hpp,cpp}`
1. Convert all monotonic ms timestamps/intervals from `unsigned long` to `uint32_t`:
   - `BootScreenController`: `DEFAULT_SPLASH_DURATION_MS`, constructor, `setSplashDurationMs`, `getSplashDurationMs`, `_splashDurationMs`, `_splashStartMs`, `_nowMs()`, plus new `uint32_t _messageStartMs = 0; uint32_t _messageDurationMs = 0;`.
   - `ConfiguringScreenController`: `_lastAnimMs`.
   - `OtaProgressScreenController`: `kFailureTimeoutMs`, `_failedAtMs`, `_nowMs()`.
2. Use `u8g2glElapsedMs(...)` for all elapsed checks (`BootScreenController::setStatus`, `BootScreenController::tick`, `ConfiguringScreenController::tick`, `OtaProgressScreenController::isExpired`).
3. **`BootScreenController::showMessage` duration support:**
   - Provide two unambiguous overloads (so a legitimate `0U` timestamp is never misclassified):
     - `void showMessage(const char* message);` (persistent until cleared: `_messageDurationMs = 0`)
     - `void showMessage(const char* message, uint32_t durationMs, uint32_t currentMs);` (when `durationMs > 0`, sets `_messageDurationMs = durationMs; _messageStartMs = currentMs;`; when `durationMs == 0`, sets `_messageDurationMs = 0`).
   - Clear `_messageDurationMs = 0;` in `activate()`, `setStatus()`, and `setComplete()`.
   - In `BootScreenController::tick(uint32_t currentMillis)`: if `_messageDurationMs > 0U && !_complete && u8g2glElapsedMs(currentMillis, _messageStartMs) >= _messageDurationMs`, set `_complete = true; _messageDurationMs = 0;`.
   - Also check `isExpired()` or let `U8G2GLDisplayModule::tick()` call `visible->tick(now)` and check expiry! Note: in `U8G2GLDisplayModule::tick(now)`, if `_modal != nullptr`, check expiry AFTER or call `_modal->tick(now)` before clearing expired modal, OR have `BootScreenController::isExpired()` stay `return _complete;` and in `U8G2GLDisplayModule::tick(now)` tick `_modal` (or tick `visible` and re-check `_modal->isExpired()` so it dismisses on the exact tick it expires!).
4. **`ConfiguringScreenController` cleanup:**
   - Remove dead `_actionableGateName`, `setActionableGateName()`, and `getActionableGateName()` cleanly from `.hpp` and `.cpp`.
5. **`OtaProgressScreenController::setComplete(bool success, const char* status = nullptr)`:**
   - Update signature to `void setComplete(bool success, const char* status = nullptr);`.
   - When `!success`: set `_failedAtMs = _nowMs();` and call `ui_set_sys_ota_status((status != nullptr && status[0] != '\0') ? status : "FAILED");`.

### 3.5 `screens/DiagnosticsScreen.{hpp,cpp}`
1. Convert `DiagnosticsInputs::uptimeMs`, `DiagnosticsScreen::_lastRefreshMs`, and `REFRESH_INTERVAL_MS` from `unsigned long` to `uint32_t`.
2. Add `bool _hasRefreshed = false;` to `DiagnosticsScreen` (reset to `false` in `configure()`).
3. In `readDiagnosticsInputs(WifiManager* wifiManager)`:
   - Always copy `hostname` when `wifiManager != nullptr` (`wifiManager->copyHostname(inputs.hostname, sizeof(inputs.hostname))`) so hostname changes are picked up on tick!
   - When `inputs.wifiConnected`: format `WiFi.localIP()` octets directly with ZERO heap allocation:
     ```cpp
     const IPAddress ip = WiFi.localIP();
     snprintf(inputs.ip, sizeof(inputs.ip), "%u.%u.%u.%u",
              static_cast<unsigned>(ip[0]),
              static_cast<unsigned>(ip[1]),
              static_cast<unsigned>(ip[2]),
              static_cast<unsigned>(ip[3]));
     ```
   - `inputs.uptimeMs = static_cast<uint32_t>(millis());`
4. In `formatDiagnostics()`: cast `uint32_t` values to `unsigned long` when formatting `%lu` (Newlib-nano safe).
5. In `DiagnosticsScreen::tick(uint32_t currentMillis)`:
   - Refresh when `!_hasRefreshed || u8g2glElapsedMs(currentMillis, _lastRefreshMs) >= REFRESH_INTERVAL_MS`.
   - Set `_hasRefreshed = true; _lastRefreshMs = currentMillis;`.
   - Publish `ui_set_diag_hostname(inputs.hostname)` (when `inputs.hostname[0] != '\0'`), `ui_set_diag_wifi`, `ui_set_diag_uptime`, `ui_set_diag_heap`.

### 3.6 `U8G2GLDisplay.{hpp,cpp}` + `U8G2GLDisplayWeb.cpp` + `U8G2GLDisplayMCP.cpp`
1. **Header (`U8G2GLDisplay.hpp`):**
   - Convert `DisplayMessagePayload::durationMs` (guarded `#ifndef DISPLAY_MESSAGE_PAYLOAD_DEFINED`), `setSleepTimeout`, `setRotationInterval`, `getTargetFrameIntervalMs`, `_targetFrameIntervalMs`, and `PendingControlCommand` / `DisplayStatusSnapshot` timeouts/intervals to `uint32_t`.
   - Add `U8G2GLScreensaverPolicy screensaverPolicy = U8G2GLScreensaverPolicy::FullSleep;` and `bool hasScreensaverPolicy = false;` to `PendingControlCommand`.
   - Add `uint8_t brightness = 255;` and `U8G2GLScreensaverPolicy screensaverPolicy = U8G2GLScreensaverPolicy::FullSleep;` to `DisplayStatusSnapshot`.
   - Remove `#include "events/DataSourceHealthPayload.hpp"`, `_onDataSourceHealth`, `_pendingDataSourceHealth`, `_dataSourceUpdates`.
   - Replace `AppConfiguringPayload _pendingConfiguringPayload{}` with bounded `PendingConfiguringSnapshot` (`char preconditionName[48]`, `char hostname[48]`, `char deviceIP[32]`, `char helpText[96]`, `Severity severity`).
   - Replace `std::vector<PreconditionHealthPayload> _pendingPreconditionUpdates` with a fixed zero-heap `std::array<PendingPreconditionSnapshot, MAX_PENDING_PRECONDITION_UPDATES>` (`MAX_PENDING_PRECONDITION_UPDATES = 16`, storing `char name[32]`, `PreconditionRole`, `Cause`, `Severity`, `bool everMet`) + `size_t _pendingPreconditionCount = 0;`.
   - Add `uint32_t _pendingMessageDurationMs = 0;` next to `_pendingMessageText`.
   - Add single-source static clamp helpers:
     - `static uint8_t _clampBrightness(int value);`
     - `static uint8_t _clampClockFontSize(int value);`
     - `static uint8_t _clampTargetFps(int value);`
     - `static const char* _policyToString(U8G2GLScreensaverPolicy policy);`
     - `static bool _parsePolicy(const char* str, U8G2GLScreensaverPolicy& out);`
   - Update `_drainPendingEvents(uint32_t now)` signature to accept `now`.
   - Add change-detection fields for throttled `_syncStatusSnapshot()` (`bool _statusDirty = true; uint32_t _lastCarouselRev = UINT32_MAX; uint32_t _lastScreensaverRev = UINT32_MAX; const IU8G2GLScreen* _lastVisibleScreen = nullptr;` plus `_syncStatusSnapshotIfNeeded()`).
   - Remove `#include <vector>` from `U8G2GLDisplay.hpp` only if `_frameSnapshot` no longer needs it (note: `_frameSnapshot` uses `std::vector<uint8_t>` — keep `<vector>` for `_frameSnapshot`, that's fine).
2. **Core (`U8G2GLDisplay.cpp`):**
   - Wire `_bootLogo` in `_initHardwareAndUi()` after `ui_init()`: include `"widgets/xbm/u8g2gl_xbm.h"`; if `_bootLogo != nullptr && _bootLogo->bits != nullptr`, call `ui_sys_boot_boot_logo.set_src(_bootLogo->bits);` and if `_bootLogo->width > 0 && _bootLogo->height > 0`, center horizontally at `y = 18` via `ui_sys_boot_boot_logo.set_coords(...)`.
   - Remove `DATA_SOURCE_HEALTH` subscription/unsubscription and `_onDataSourceHealth`.
   - Remove `_configuringScreen.setActionableGateName(...)` calls.
   - `_onOtaProgress`: already copies `ota->status` into `_pendingOtaStatus`; in `_drainPendingEvents(now)`, pass `statusBuf` into `_otaScreen.setComplete(success, statusBuf)`.
   - `_onDisplayMessage`: capture `msg->durationMs` into `_pendingMessageDurationMs`; in `_drainPendingEvents(now)`, pass `(msgBuf, durationMs, now)` into `_bootScreen.showMessage(...)`.
   - `_onAppConfiguring`: copy `preconditionName`, `hostname`, `deviceIP`, `helpText` into `_pendingConfiguringPayload` bounded `char[]` buffers via `_copyBoundedString()`.
   - `_onPreconditionHealth`: store bounded `PendingPreconditionSnapshot` into `_pendingPreconditionQueue` (coalescing by matching `name` if already queued, dropping with `ESP_LOGW` if full).
   - `_drainPendingEvents(uint32_t now)`:
     - Pass `now` into `_carousel.show(..., now)` and `_bootScreen.showMessage(..., durationMs, now)`.
     - Handle `cmd.hasScreensaverPolicy` → `_screensaver.setPolicy(cmd.screensaverPolicy);`.
   - `applyConfig`, `serializeConfig`, `resetConfig`:
     - Wire `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`, defaulting to `"FullSleep"` when absent in `/mod/display.json` for seamless schema v3 backward compatibility!).
     - Use `_clampBrightness`, `_clampClockFontSize`, `_clampTargetFps`.
   - `setSleepTimeout(uint32_t timeoutMs)`: set `_screensaver.setDimTimeout(timeoutMs / 2U); _screensaver.setBlankTimeout(timeoutMs);` (aligned with `applyConfig` and `/api/display/sleep` `timeout`!).
   - **`resetActivity()` thread safety:** Make `U8G2GLDisplayModule::resetActivity()` strictly lock-free (`_screensaver.resetActivity();` ONLY — remove `_syncStatusSnapshot()` from `resetActivity()` so cross-thread callers never touch `_statusMutex` or non-atomic fields; `tick()`'s `_syncStatusSnapshotIfNeeded()` publishes any wake transition on `loopTask`).
   - **`tick(uint32_t now)` order & throttling:**
     1. `_drainPendingEvents(now);`
     2. If `_faultMode`:
        - `#ifdef WITH_U8G2GL_INPUT` drain & discard any queued input events (`_drainPendingInput()` returns early after clearing queue when `_faultMode`).
        - `_syncStatusSnapshotIfNeeded(); return;`
     3. Check if `_modal != nullptr && _modal->isExpired()` → `clearModal();`
     4. `#ifdef WITH_U8G2GL_INPUT`:
        - Sync active screen BEFORE `_drainPendingInput()`: if `IU8G2GLScreen* preInputVisible = visibleScreen();` has `preInputVisible != nullptr && preInputVisible->screen() != nullptr && preInputVisible->screen() != u8g2gl_get_active_screen()`, call `u8g2gl_set_active_screen(preInputVisible->screen()); _publishBoardChanged(preInputVisible);`.
        - Call `_drainPendingInput()`:
          - Drains queue under lock.
          - If `_faultMode || count == 0`, return.
          - Capture `const bool wasScreensaverActive = _screensaver.isActive();`
          - Call `resetActivity();` **ONCE** per non-empty drain!
          - If `wasScreensaverActive`, return (swallow waking input!).
          - Otherwise dispatch each `localQueue[i]` via `u8g2gl_dispatch(localQueue[i])`.
     5. Run `_screensaver.tick(now, _u8g2, _brightness, _displayWidth, _displayHeight);` and publish `DISPLAY_SLEEP`/`DISPLAY_WAKE` on transition.
     6. If `isBlanked`: `_syncStatusSnapshotIfNeeded(); return;`
     7. Run `_carousel.tick(now);`
     8. Resolve `IU8G2GLScreen* visible = visibleScreen();`. If `visible != nullptr`, call `visible->tick(now);`.
        If `_modal != nullptr && _modal->isExpired()`, call `clearModal();` and re-resolve `visible = visibleScreen();`.
     9. Sync `u8g2gl_set_active_screen(target)` + `_publishBoardChanged(visible)` if `target` changed.
     10. Render gating with wrap-safe `u8g2glElapsedMs(now, _lastRenderMs) >= _targetFrameIntervalMs` and `u8g2glElapsedMs(now, _lastUiHandlerMs) >= _nextUiDeadlineMs`.
         - **Remove redundant `vTaskDelay(1)`** (and remove unused `#include <freertos/FreeRTOS.h>` / `<freertos/task.h>`).
     11. Call `_syncStatusSnapshotIfNeeded();` ONCE at the end of `tick(now)` (zero `_statusMutex` lock when `_statusDirty == false`, `_carousel.revision() == _lastCarouselRev`, `_screensaver.revision() == _lastScreensaverRev`, and `visibleScreen() == _lastVisibleScreen`!).
3. **Web (`modules/U8G2GLDisplay/U8G2GLDisplayWeb.cpp`):**
   - Move `getTabIcon()`, `registerTabs()`, and `registerRoutes()` here.
   - Add file-local `static bool parseJsonBody(PsychicRequest* request, PsychicResponse* response, JsonDocument& doc)` used by all POST handlers (`/api/display/flip`, `/sleep`, `/interval`, `/clockFontSize`, `/show`).
   - Wire `_serviceHelper.registerBrightnessRoute(server, deferredCallback, this)` to enqueue `PendingControlCommand{hasBrightness=true, brightness=value, persist=true}`!
   - In `GET /api/display/status`:
     - Populate `width`, `height`, `brightness`, `dimmed`, `sleeping` directly from `snap` (and `_displayWidth`/`_displayHeight`), plus `flip`, `screensaverEnabled`, `screensaverPolicy`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `boardCount`, `clockFontSize`, `targetFps`, `activeBoard` (`static_cast<const char*>(snap.activeBoard)`).
     - Serialize into a stack `char buf[512]` via `serializeJson(doc, buf, sizeof(buf))` (zero Arduino `String` heap allocation, with headroom for escaped `activeBoard` strings!).
   - In `POST /api/display/sleep`: handle `screensaverPolicy` (`"DimOnly"` | `"FullSleep"` via `_parsePolicy`), `action`, `enabled`, `dimTimeout`, `blankTimeout`, `timeout`.
   - Use `_clampClockFontSize()` in `/api/display/clockFontSize`.
4. **MCP (`modules/U8G2GLDisplay/U8G2GLDisplayMCP.cpp`):**
   - Move `registerMCPTools()` here.
   - In `display_status`: read ALL fields consistently from a single `DisplayStatusSnapshot snap` copy (`width`, `height`, `brightness`, `dimmed`, `sleeping`, `flip`, `clockFontSize`, `targetFps`, `activeBoard` via `static_cast<const char*>(snap.activeBoard)`, `screensaverPolicy`, `screensaver.{enabled,state,dimTimeout,blankTimeout,policy}`, `carousel.{boardCount,rotationInterval,suspended}`) — note: under `#ifndef UNIT_TEST` preserve `width`/`height`/`brightness`/`dimmed`/`sleeping` populated from `snap` (instead of mixing atomic reads from `_serviceHelper.populateCommonMCPStatus` with `snap`)!
   - In `display_control`: add `screensaverPolicy` (`enum: ["DimOnly", "FullSleep"]`) to `kDisplayControlSchema`, parse via `_parsePolicy`, use `_clampBrightness` and `_clampClockFontSize`, and enqueue `PendingControlCommand`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` (verifying `check_newlib_printf.py` + strict `-Wall -Wextra` syntax checks both WITHOUT and WITH `-DWITH_U8G2GL_INPUT`) and verify exit code `0`.
2. Stage and commit ONLY files in `allowed_files`.
3. Run `pa_wo_verify(wo_id: "WO-384.3", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and complete Part II of `WORKORDER.md`.
4. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **Wrap/skew-safe monotonic timing & `U8G2GLScreensaverController` (`U8G2GLScreensaverController.{hpp,cpp}`):**
  - Added shared inline `u8g2glElapsedMs(uint32_t nowMs, uint32_t sinceMs)` handling both backward clock skew (`< 0` -> `0U`) and 32-bit `millis()` rollover.
  - Converted all monotonic ms constants, fields, and signatures to `uint32_t`, updated `getClockDimensions()` heights to `12 / 15 / 17`, added lock-free atomic `_activityResetPending{true}`, `_forceTimeoutPending{false}`, `_wakeRequested{false}` and `_revision` tracking, made `resetActivity()` / `forceTimeout()` never call `millis()`, fixed `blankTimeout == 0` ("Never"), and cleared `_forcedTimeout` when disabled or when blanking is disallowed.
- **`U8G2GLCarouselEngine` (`U8G2GLCarouselEngine.{hpp,cpp}`):**
  - Converted all monotonic ms constants, fields, and signatures to `uint32_t`; added `_revision` tracking across all pool/index/suspension/interval changes.
  - Fixed `remove()` and `_evictExpired()` / `_advance()` `onDeactivate()`/`onActivate()` lifecycle ordering (handling multi-screen eviction without double-deactivating or deactivating inactive screens), fixed `resume()` timer reset (`_resetRotationOnResume` + `resume(uint32_t)` overload), and used overflow-safe `(heldMs - _intervalMs) <= _maxHoldMs` with `u8g2glElapsedMs()`.
- **System & Diagnostics Screens (`screens/SystemScreens.{hpp,cpp}`, `screens/DiagnosticsScreen.{hpp,cpp}`):**
  - Converted monotonic ms fields/methods to `uint32_t` with `u8g2glElapsedMs()`.
  - Added 2-overload `BootScreenController::showMessage()` supporting `durationMs` auto-expiry in `tick()`.
  - Preserved OTA failure reason text in `OtaProgressScreenController::setComplete(bool success, const char* status = nullptr)`.
  - Removed dead `ConfiguringScreenController::_actionableGateName` / `setActionableGateName()` / `getActionableGateName()`.
  - Updated `DiagnosticsScreen` with zero-heap `WiFi.localIP()` octet formatting via `snprintf`, `_hasRefreshed` immediate initial refresh (`< 1000 ms`), and per-tick `diag_hostname` refresh.
- **Core Module & Exemplar Split (`U8G2GLDisplay.{hpp,cpp}`, `U8G2GLDisplayWeb.cpp`, `U8G2GLDisplayMCP.cpp`):**
  - Wired `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`, schema v3 backward-compatible default) end-to-end across `applyConfig`, `serializeConfig`, `resetConfig`, `/api/display/status`, `/api/display/sleep`, and MCP `display_status` / `display_control`.
  - Wired `_serviceHelper.registerBrightnessRoute()` deferred callback in `U8G2GLDisplayWeb.cpp` so SPI contrast and config persistence never execute on `httpd`.
  - Extracted single-source clamp/policy helpers (`_clampBrightness`, `_clampClockFontSize`, `_clampTargetFps`, `_policyToString`, `_parsePolicy`), shared `parseJsonBody()` in `U8G2GLDisplayWeb.cpp`, stack `char buf[512]` in `/api/display/status`, and consistent `DisplayStatusSnapshot snap` reads in MCP `display_status` (casting fixed `char[N]` via `static_cast<const char*>`).
  - Replaced dynamic EventBus queues with bounded `PendingConfiguringSnapshot` and fixed `std::array<PendingPreconditionSnapshot, 16>` (with coalescing), removed dead `DATA_SOURCE_HEALTH` subscription and redundant `vTaskDelay(1)`, wired `_bootLogo` onto `ui_sys_boot_boot_logo`, aligned `setSleepTimeout()`, made `resetActivity()` strictly lock-free, synced `u8g2gl_set_active_screen()` before `_drainPendingInput()` with single `resetActivity()` and `_faultMode` discard, and throttled `_syncStatusSnapshotIfNeeded()` by carousel/screensaver revisions and visible screen pointer.
  - Preserved `WITH_U8G2GL_INPUT`-off zero-overhead parity and avoided any `u8g2gl_scroll_label` or `u8g2_font_helvR08_tf` references.

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `check_newlib_printf: OK (0 violations)`
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra` (all 7 `.cpp` files without `-DWITH_U8G2GL_INPUT` + `U8G2GLDisplay.cpp` with `-DWITH_U8G2GL_INPUT`): **0 errors, 0 warnings in `modules/U8G2GLDisplay/`**.
- **Host render harness (`cmake --build tmp/render-build --target verify_all`):** **PASSED (exit code 0)**
  - `Render verification PASSED (16 frames, all deterministic and non-blank).`
- **Commit (12 allowed files):** `ba85d55e464331547a4b6643960c17f64a27fac4` (`fix(display): fix U8G2GL timing, SPI safety, screensaverPolicy, and split Web/MCP`, `PA-WorkOrder: WO-384.3`).
- **`pa wo verify WO-384.3 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`:**
  - Reported only pre-existing unrelated dirty/untracked legacy PA workspace files and `.memory/**` outside `allowed_files`; none of the 12 `WO-384.3` files were flagged; unrelated dirty files were left untouched.
