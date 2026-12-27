---
schema_version: 1
wo_id: WO-384.4
pr_id: PR-384
title: Fix sample-app Unicode degree glyph, WeatherModule precondition thrash, zero-heap
  tick, and button handler
complexity: standard
depends_on:
- WO-384.2
- WO-384.3
status: COMPLETED
allowed_files:
- sample-app/platformio.ini
- sample-app/src/IWeatherDataProvider.hpp
- sample-app/src/WeatherModule.hpp
- sample-app/src/WeatherModule.cpp
- sample-app/src/WeatherScreenController.hpp
- sample-app/src/WeatherScreenController.cpp
- sample-app/src/main.cpp
- sample-app/test/test_unit/test_weather/test_main.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && ! grep -q -- '-DU8G2_WITHOUT_UNICODE'
  sample-app/platformio.ini && g++ -std=c++17 -fsyntax-only -Wall -Wextra -DUNIT_TEST
  -DARDUINO=100 -DBUILD_VERSION=\"0.0.0-native\" -DWITH_DISPLAY_U8G2GL -DBOARD_ID=\"native\"
  -DBOARD_HEADER=\"hardware/native/board.h\" -I sample-app/src -I sample-app/uidesign/ssd1322-256x64/u8g2gl/generated
  -I modules/U8G2GLDisplay -I .pio/libdeps/native/u8g2gl/src -I .pio/libdeps/native/U8g2/src
  -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/ArduinoJson/src -I include
  -I modules -I modules/EventBus -I modules/Application -I hardware -I hardware/_common
  -I test/stubs/platform -I . sample-app/src/WeatherScreenController.cpp
max_attempts: 5
max_structural_failures: 2
spec_hash: f5cbb2b908ce8f25f961a00050b6525a3af3fd0e352e0a88cf154cc4dd688fc6
completion: null
---

# WO-384.4 — Fix sample-app Unicode degree glyph, WeatherModule precondition thrash, zero-heap tick, and button handler

## 1. Role & Objective

Fix all P0/P1 `sample-app` hardware and architectural bugs surfaced during `v1.0.2-dev.4` live `esp32s3nano` bench testing and review:
1. Remove `-DU8G2_WITHOUT_UNICODE` from `sample-app/platformio.ini` so `u8g2_font_helvB14_tf` renders real UTF-8 `°C` / `°F` via `drawUTF8()`.
2. Eliminate `WeatherModule` precondition hot-path thrash by caching `std::atomic<bool> _hasApiKey{false}` (and synchronizing `_lat`, `_lon`, `_locationConfigured`, `_pollingIntervalMs`), and fix the stale `WeatherModule::tick()` comment.
3. Add buffer-filling `copyUnits(char*, size_t)` and `copyCondition(char*, size_t)` to `IWeatherDataProvider` and `WeatherModule` so `WeatherScreenController::tick()` performs zero heap allocations; add RAII `~WeatherScreenController()` unsubscribe; map `"Mist"` / `"Fog"` / `"Haze"` to `UI_WEATHER_ICON_CLOUDS`.
4. Fix `sample-app/src/main.cpp` `button.click` handler for wake-and-swallow, carousel suspension respect, `uint32_t` timing, and `#ifndef WITH_U8G2GL_INPUT` collision guard.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY the 8 files listed in `allowed_files` under `sample-app/`.
- **Forbidden:** Do NOT edit root `platformio.ini`, `modules/U8G2GLDisplay/`, `sample-app/uidesign/`, or any file outside `allowed_files`. Do NOT invoke raw `pio`/`esptool` CLI commands (Rule 04).
- **ArduinoJson v7 `char[N]` rule:** Cast fixed `char[N]` buffers via `static_cast<const char*>(buf)` when assigning to `JsonObject` / `JsonDocument`.
- **Newlib-nano printf safety:** Do not introduce `%zu`, `%lld`, or `%llu`.

## 3. Line-Item Instructions

1. **`sample-app/platformio.ini`:**
   - Remove `-DU8G2_WITHOUT_UNICODE` from `[env:esp32dev]` and `[env:esp32s3nano]` (all derived envs `esp32dev_all_on`, `esp32dev_all_off`, `esp32s3nano_ble` inherit from these). Keep `-DU8G2_WITHOUT_FONT_ROTATION`.

2. **`sample-app/src/IWeatherDataProvider.hpp`:**
   - Include `<cstddef>` and `<cstring>`.
   - Add two buffer-filling virtual methods (with backward-compatible default implementations delegating to `getUnits()`/`getCondition()` so external mocks don't break, while `WeatherModule` overrides them with zero-heap mutex-protected `strlcpy`):
     - `virtual size_t copyUnits(char* buf, size_t len) const`
     - `virtual size_t copyCondition(char* buf, size_t len) const`
     - Both must safely handle `buf == nullptr || len == 0` (return `0`), guarantee NUL-termination when `len > 0`, and return the copied length (excluding NUL).

3. **`sample-app/src/WeatherModule.hpp` & `sample-app/src/WeatherModule.cpp`:**
   - Add `std::atomic<bool> _hasApiKey{false};` and `std::atomic<bool> _apiKeyLoaded{false};` plus private helper `void refreshApiKeyCache();`:
     ```cpp
     void WeatherModule::refreshApiKeyCache() {
         if (!_keyManager) {
             _hasApiKey.store(false, std::memory_order_release);
             return;
         }
         const bool hasKey = !_keyManager->getKeyById("owm_api_key").empty();
         _hasApiKey.store(hasKey, std::memory_order_release);
         _apiKeyLoaded.store(true, std::memory_order_release);
     }
     ```
   - Convert `_locationConfigured` to `std::atomic<bool> _locationConfigured{false};` and `_pollingIntervalMs` to `std::atomic<uint32_t> _pollingIntervalMs{600000};`.
   - Protect `_lat` and `_lon` reads and writes under `_dataMutex` across `applyConfig`, `serializeConfig`, `resetConfig`, `GET /api/weather/config`, `POST /api/weather/config`, and `fetchUpdate` (copy into local `double lat, lon` under `_dataMutex` before building the URL or serializing JSON).
   - **CRITICAL cold-boot ordering:** Do **NOT** call `_keyManager->getKeyById(...)` inside `WeatherModule::begin(Application& app)` because `sample-app/src/main.cpp` calls `weatherModule.begin(app)` BEFORE `app.begin(config)` mounts LittleFS and initializes `KeyManager`! Instead:
     - In `WeatherModule::begin(Application& app)`: wire `_keyManager`, `_eventBus`, `_configManager`, `_dataManager` and reset `_apiKeyLoaded.store(false, std::memory_order_release);`.
     - In `registerPreconditions()` `"Weather API Key"` lambda: lazily load **once** after `app.begin()` has initialized LittleFS + `KeyManager`:
       ```cpp
       auto* self = static_cast<WeatherModule*>(ctx);
       if (!self->_keyManager)
           return {false, Cause::Indeterminate};
       if (!self->_apiKeyLoaded.exchange(true, std::memory_order_acq_rel)) {
           self->refreshApiKeyCache();
       }
       return self->_hasApiKey.load(std::memory_order_acquire)
           ? PreconditionStatus{true, Cause::Met}
           : PreconditionStatus{false, Cause::NotConfigured};
       ```
       That performs at most **one** `KeyManager` read after boot and **zero** LittleFS reads, JSON parses, AES-GCM decrypts, or `ESP_LOGW` spam on the 50–100 Hz `loopTask` hot path!
     - In `POST /api/weather/config`: when a non-empty `apiKey` is provided and `_keyManager->addKey("owm_api_key", apiKey, "WeatherModule", false)` returns `true`, set `_hasApiKey.store(true, std::memory_order_release); _apiKeyLoaded.store(true, std::memory_order_release);`.
     - In `GET /api/weather/config`: call `refreshApiKeyCache()` (infrequent portal tab load — keeps cache in sync if the user deleted the key via KeyManager UI!) and set `doc["hasApiKey"] = _hasApiKey.load(std::memory_order_acquire);`.
     - In `fetchUpdate()`: update `_hasApiKey.store(!apiKey.empty(), std::memory_order_release); _apiKeyLoaded.store(true, std::memory_order_release);`.
   - Implement zero-heap `copyUnits(char* buf, size_t len) const override` and `copyCondition(char* buf, size_t len) const override` under `_dataMutex` (fallback `"metric"` for `copyUnits` and `""` for `copyCondition` if mutex fails).
   - Fix `WeatherModule::serializeConfig()`: assign `config["units"] = static_cast<const char*>(localUnits);`.
   - Update `WeatherModule::tick()` Doxygen comment in both `.hpp` and `.cpp` to accurately describe draining `_publishPending`, publishing Home Assistant sensor states, and emitting `"weather.updated"` on `EventBus` (remove stale `"intentionally empty"` wording).

4. **`sample-app/src/WeatherScreenController.hpp` & `sample-app/src/WeatherScreenController.cpp`:**
   - Forward-declare `class EventBus;` in `WeatherScreenController.hpp` (or include `"EventBus.hpp"`) and `#include "EventBus.hpp"` in `WeatherScreenController.cpp` so host `UNIT_TEST` compilation succeeds cleanly (since `AppFoundation.h` only includes `EventBus.hpp` under `#ifdef ESP_PLATFORM`).
   - Declare and implement `~WeatherScreenController() override;` unsubscribing `"weather.updated"` from `_eventBus` if `_eventBus != nullptr`.
   - **CRITICAL P0 C++ hex-escape fix:** Replace `"\xC2\xB0C"` and `"\xC2\xB0F"` in `WeatherScreenController.cpp` with `"\xC2\xB0" "C"` and `"\xC2\xB0" "F"`! (Because `C` and `F` are hex digits, `"\xC2\xB0C"` parsed `\xB0C` as a single out-of-range hex escape, corrupting both `°` AND dropping `C`/`F`!)
   - Rewrite `tick(uint32_t currentMillis)` to eliminate all `std::string` / heap allocations:
     - Use stack `char unitsBuf[16] = {};` via `_dataProvider->copyUnits(unitsBuf, sizeof(unitsBuf))` and `std::strcmp(unitsBuf, "imperial") == 0`.
     - Use stack `char condBuf[CONDITION_BUFFER_SIZE] = {};` via `_dataProvider->copyCondition(condBuf, sizeof(condBuf))` (fallback `"No Data"` if empty).
     - Use wrap-safe & skew-safe elapsed check: `const uint32_t elapsed = currentMillis - _lastRefreshMs; if (!forced && _hasSynced && (static_cast<int32_t>(elapsed) < 0 || elapsed < REFRESH_INTERVAL_MS)) { return; }`.
     - Map `"Clouds"`, `"Mist"`, `"Fog"`, `"Haze"` → `UI_WEATHER_ICON_CLOUDS` (keep `"Rain"`/`"Drizzle"` → `RAIN`, `"Thunderstorm"` → `THUNDERSTORM`, `"Snow"` → `SNOW`, default `CLEAR`).

5. **`sample-app/src/main.cpp`:**
   - Update the `button.click` carousel subscriber:
     ```cpp
     #if defined(WITH_BUTTONS) && defined(WITH_DISPLAY_U8G2GL) && !defined(WITH_U8G2GL_INPUT)
         // Advance display carousel on button click (wake-and-swallow when screensaver active)
         app.getEventBus().subscribe("button.click", [](const char*, const void*, void* ctx) {
             auto* display = static_cast<U8G2GLDisplayModule*>(ctx);
             if (display == nullptr) {
                 return;
             }
             const bool wasScreensaverActive = display->getScreensaver().isActive();
             display->resetActivity();
             if (wasScreensaverActive || display->getCarousel().isSuspended()) {
                 return;
             }
             display->getCarousel().nextScreen(static_cast<uint32_t>(millis()));
         }, &displayModule);
     #endif
     ```

6. **`sample-app/test/test_unit/test_weather/test_main.cpp`:**
   - Add unit tests verifying `copyUnits()` (default `"metric"`, `"imperial"`, truncation, `nullptr`/`0` guard) and `copyCondition()` (empty initial, `nullptr`/`0` guard).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` and verify exit code `0`.
2. Stage and commit ONLY files in `allowed_files`.
3. Run `pa_wo_verify(wo_id: "WO-384.4", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and complete Part II of `WORKORDER.md`.
4. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **`sample-app/platformio.ini`:** Removed `-DU8G2_WITHOUT_UNICODE` from `[env:esp32dev]` and `[env:esp32s3nano]` (inherited by `esp32dev_all_on`, `esp32dev_all_off`, and `esp32s3nano_ble`) while retaining `-DU8G2_WITHOUT_FONT_ROTATION`, enabling UTF-8 `°C` / `°F` rendering via `drawUTF8()`.
- **`sample-app/src/IWeatherDataProvider.hpp`:** Added `<cstddef>` and `<cstring>` and backward-compatible virtual buffer-filling getters `copyUnits(char*, size_t)` and `copyCondition(char*, size_t)` handling `nullptr`/`len == 0` safely, guaranteeing NUL termination, and returning copied length (excluding NUL).
- **`sample-app/src/WeatherModule.{hpp,cpp}`:**
  - Added `std::atomic<bool> _hasApiKey{false}`, `std::atomic<bool> _apiKeyLoaded{false}`, and private `refreshApiKeyCache()` helper; converted `_locationConfigured` to `std::atomic<bool>` and `_pollingIntervalMs` to `std::atomic<uint32_t>`.
  - Preserved cold-boot ordering by NOT calling `KeyManager::getKeyById()` inside `WeatherModule::begin(app)` (resetting `_apiKeyLoaded` to `false` instead), and performing a lazy one-shot `refreshApiKeyCache()` inside the `"Weather API Key"` precondition lambda so `PreconditionEngine` performs zero LittleFS/AES-GCM/log I/O on the 50–100 Hz `loopTask` hot path.
  - Updated cache on `POST /api/weather/config` (when `addKey()` succeeds), `GET /api/weather/config` (`refreshApiKeyCache()`), and `fetchUpdate()`.
  - Protected `_lat` and `_lon` under `_dataMutex` across `applyConfig`, `serializeConfig`, `resetConfig`, `GET/POST /api/weather/config`, and `fetchUpdate`; cast fixed `char[16]` `localUnits` via `static_cast<const char*>(localUnits)` for ArduinoJson v7.
  - Implemented zero-heap mutex-protected `copyUnits()` and `copyCondition()` overrides and updated stale `WeatherModule::tick()` Doxygen comments in both `.hpp` and `.cpp`.
- **`sample-app/src/WeatherScreenController.{hpp,cpp}`:**
  - Forward-declared `class EventBus;` in `.hpp` and included `"EventBus.hpp"` in `.cpp` for clean host `UNIT_TEST` compilation; added RAII `~WeatherScreenController()` unsubscribing `"weather.updated"`.
  - Fixed C++ hex-escape overflow bug by replacing `"\xC2\xB0C"` / `"\xC2\xB0F"` with `"\xC2\xB0" "C"` / `"\xC2\xB0" "F"`.
  - Rewrote `tick(uint32_t)` to be strictly zero-heap using stack `unitsBuf`/`condBuf` with `copyUnits()`/`copyCondition()`, wrap-safe and backward-clock-skew-safe elapsed check (`static_cast<int32_t>(elapsed) < 0 || elapsed < REFRESH_INTERVAL_MS`), and mapped `"Clouds"`, `"Mist"`, `"Fog"`, `"Haze"` → `UI_WEATHER_ICON_CLOUDS`.
- **`sample-app/src/main.cpp`:** Updated `button.click` carousel handler with `#if defined(WITH_BUTTONS) && defined(WITH_DISPLAY_U8G2GL) && !defined(WITH_U8G2GL_INPUT)` guard, wake-and-swallow when screensaver is active, carousel suspension check, and `static_cast<uint32_t>(millis())`.
- **`sample-app/test/test_unit/test_weather/test_main.cpp`:** Added unit tests for `copyUnits()` (default `"metric"`, `"imperial"`, truncation, `nullptr`/`0` guards) and `copyCondition()` (empty initial, `nullptr`/`0` guards).

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `check_newlib_printf: OK (0 violations)`
  - `! grep -q -- '-DU8G2_WITHOUT_UNICODE' sample-app/platformio.ini`: **PASSED**
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra ... sample-app/src/WeatherScreenController.cpp`: **0 errors, 0 warnings**.
- **Commit (8 allowed files):** `ea3ec9e7acb747dac7d4d2246208bfa4a32b9bdd` (`fix(sample-app): fix Unicode degree glyph, WeatherModule cache, zero-heap tick, and button handler`, `PA-WorkOrder: WO-384.4`).
- **`pa wo verify WO-384.4 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`:**
  - Reported only pre-existing unrelated dirty/untracked legacy PA workspace files and `.memory/**` outside `allowed_files`; none of the 8 `WO-384.4` files were flagged; unrelated dirty files were left untouched.
