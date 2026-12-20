---
schema_version: 1
wo_id: WO-368.2
pr_id: PR-368
title: Fix AP-mode APP_CONFIGURING republish, add tick-name/boundary tests, silence
  test_wifi noise
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- modules/Application/Application.cpp
- test/test_unit/test_application/test_application.cpp
- test/test_hardware/test_wifi/test_main.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py
max_attempts: 5
max_structural_failures: 2
spec_hash: e27446ab57c4213ace2ada88e35be4da082df432d8373527078b9bcd4b286309
completion:
  commit_sha: 3835d544ad1cab7ecb908a2f4435dc58eff9a3fb
  receipt_id: null
  files_modified:
  - modules/Application/Application.cpp
  - test/test_unit/test_application/test_application.cpp
  - test/test_hardware/test_wifi/test_main.cpp
  verification_summary: "python3 scripts/check_newlib_printf.py passed (0 violations). Native unit tests (pio_test test_unit/test_application) and hardware WiFi compile check (pio_test esp32dev test_hardware/test_wifi compileOnly) delegated to PA via MCP; commit/receipt deferred to PA per Wave 1 coordination."
---

# WO-368.2 — Fix AP-mode APP_CONFIGURING republish, add tick-name/boundary tests, silence test_wifi noise

## 1. Role & Objective

Close Charter Goal 2 of `PR-368` by:
1. Fixing `Application::tick()` (`modules/Application/Application.cpp:443-451`) so AP mode compares against `"192.168.4.1"` instead of `WiFi.localIP()` (`0.0.0.0`), stopping AP-mode `APP_CONFIGURING` from re-publishing identically every 500 ms.
2. Adding native unit tests in `test/test_unit/test_application/test_application.cpp` for:
   - AP-mode `APP_CONFIGURING` NOT re-publishing identically every 500 ms.
   - `TimeManager::getTickName()` (`"TimeManager"`) and `OTAUpdateManager::getTickName()` (`"OTAUpdateManager"`).
   - Tick-budget spike-bypass boundaries: `elapsedMs == 2 * budgetMs` (must NOT bypass rate limit) and `budgetMs > UINT32_MAX / 2u` (must NOT overflow `uint32_t` and erroneously bypass).
3. Fixing `test/test_hardware/test_wifi/test_main.cpp` so `test_wifi_manager_reset_config()` does not trigger `ESP_ERR_WIFI_NOT_INIT` noise.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** ONLY modify the 3 files listed in `allowed_files` above.
- **Forbidden actions:** Do NOT run `pio`, `platformio`, or `esptool` CLI (`04-mcp-tooling.md` — PA runs `pio_test`/`pio_build` via MCP). Do NOT modify `modules/WifiManager/` (outside `allowed_files`). Do NOT touch `.memory/`, `PROGRAM.md`, or any file outside `allowed_files`. Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, or `git merge`.
- **No dynamic allocation regressions / `printf` safety:** Follow existing file style and conventions.

## 3. Line-Item Instructions

1. **`modules/Application/Application.cpp` (lines 443-451):**
   - Look at `_publishConfiguringEvent()` lines 861-867: when `_wifiManager.getAPMode()` is true, `_deviceIPBuf` is set to `"192.168.4.1"`.
   - In `Application::tick()` around line 443-451, update the IP comparison to match `_publishConfiguringEvent()`:
     ```cpp
     if (!changed) {
         // Also re-publish if IP changed (initial event may have 0.0.0.0).
         // Match _publishConfiguringEvent(): AP mode always reports "192.168.4.1",
         // while WiFi.localIP() returns 0.0.0.0 and would otherwise republish every 500 ms.
         char currentIP[16];
         if (_wifiManager.getAPMode()) {
             strncpy(currentIP, "192.168.4.1", sizeof(currentIP));
             currentIP[sizeof(currentIP) - 1] = '\0';
         } else {
             IPAddress ip = WiFi.localIP();
             snprintf(currentIP, sizeof(currentIP), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
         }
         if (strcmp(currentIP, _deviceIPBuf) != 0) {
             changed = true;
         }
     }
     ```
   - Confirm `#include <cstring>` is already present (`strcmp`/`strncpy` are already used).

2. **`test/test_unit/test_application/test_application.cpp`:**
   - **AP-mode `APP_CONFIGURING` non-republish test:**
     - Note the `WifiManager` FSM sequence in native builds when no credentials exist (do NOT call `app.disableWifi()`!):
       - `WifiManager::begin()` (`modules/WifiManager/WifiManager.cpp:346`) enters `WiFiState::Init` with a 2000 ms timer (`_stateTimer.setInterval(2000)`). `_isAPMode.store(true)` (`WifiManager.cpp:476`) only runs after ticking past the 2000 ms debounce (`Init -> ApStarting` at `WifiManager.cpp:589`) and ticking once more (`ApStarting -> startAccessPoint()` at `WifiManager.cpp:650`).
     - Set `WiFi.stub_local_ip = IPAddress(0, 0, 0, 0);`, call `app.begin(cfg)`, then step past the 2 s Init timer (e.g., `setMockMillis(0); app.tick(); setMockMillis(2001); app.tick(); setMockMillis(2002); app.tick();`).
     - Verify `ASSERT_TRUE(app.getWifiManager().getAPMode());` and `ASSERT_EQ(app.getState(), AppState::Configuring);`.
     - Warm up one more throttle interval (e.g., `setMockMillis(2600); app.tick();`) so severity settles (`Transient -> NeedsUser`) and the baseline AP-mode `APP_CONFIGURING` event (with `"192.168.4.1"`) has been published.
     - Subscribe to `ApplicationEvents::APP_CONFIGURING` and tick every 500 ms for 9 throttle intervals (`t = 3100` to `t = 7100` step `500`) keeping `WiFi.stub_local_ip = IPAddress(0, 0, 0, 0)`.
     - Assert `configuringEventCount == 0` (no spurious 500 ms republishes in AP mode!).
     - Double-check `modules/WifiManager/WifiManager.cpp` if `getAPMode()` requires one additional tick (e.g., check `setMockMillis` step sizes vs `_stateTimer`).
   - **`CoreTickables_ExposeNames` (~line 1610):**
     - Include `"TimeManager.hpp"` if not already included (check `OTAUpdateManager.hpp` is already included at line 31; check if `TimeManager` compiles cleanly with `test_unit/test_application` — if `TimeManager.hpp` is on the include path and doesn't break native link, instantiate `TimeManager` and assert `EXPECT_STREQ(timeMgr.getTickName(), "TimeManager")`, and assert `OTAUpdateManager` via `EXPECT_STREQ(otaMgr.getTickName(), "OTAUpdateManager")`).
     - Wait: verify `TimeManager` doesn't require constructor args or missing stubs in `test_unit/test_application/application_impl.cpp` — check its header first!
   - **Boundary tests in `ApplicationTickBudgetLogTest` (~lines 1779-1840):**
     - `elapsedMs == 2 * budgetMs`: with `budgetMs = 30`, tick 1 logs at `40 ms` (`maxElapsedMs = 40`). Next tick within 10 s with `advanceMs = 60` (note: `60 > 40`, so wait — to isolate the `isDoubleBudget` condition from `isNewMax`!!):
       - Tick 1: baseline `advanceMs = 60` (`elapsedMs == 2 * budgetMs == 60`, `maxElapsedMs = 60`). Logs immediately (first overrun).
       - Tick 2 (within 10 s): `advanceMs = 60` (`elapsedMs == 2 * budgetMs`, `elapsedMs == maxElapsedMs`, so neither `isDoubleBudget` nor `isNewMax` nor `intervalElapsed` is true!). Assert **0** warnings emitted (suppressed!).
       - Tick 3 (within 10 s): `advanceMs = 61` (`> 2 * budgetMs`). Assert **1** warning emitted with `1 suppressed`!
     - `budgetMs > UINT32_MAX / 2u`:
       - Create a `MockSlowTickable` with `budgetMs = (UINT32_MAX / 2u) + 1u` (Wait: remember the outer `if (elapsedMs > budgetMs)`! With mock millis we can advance `advanceMs = (UINT32_MAX / 2u) + 2u` so `elapsedMs > budgetMs` enters the rate-limit block, and `budgetMs * 2u` would wrap to `0u` if the overflow guard were missing!).
       - Tick 1 at `t = 1000` with `advanceMs = budgetMs + 1u` (wait: check `uint32_t` arithmetic so `endMs` doesn't falsely satisfy `intervalElapsed`): baseline logs (`maxElapsedMs = budgetMs + 1u`).
       - Tick 2 at `startMs = tick1EndMs + 1000u` (wait: if `advanceMs = budgetMs + 1u`, then `endMs - lastLogMs == 1000u + budgetMs + 1u >= 10000u`!! Oh! Look at line 488: `endMs - state.lastLogMs >= 10000u`!).
       - Wait — let's think carefully! Can `endMs - state.lastLogMs < 10000u` when `elapsedMs > UINT32_MAX / 2u`? Because `elapsedMs` is added to `startMs`, if `startMs = firstEndMs - elapsedMs + 1000u` (wrapping backwards!), wait: if we set `mockMillis` inside `tick()`! Even simpler: in `MockSlowTickable`, we control `startMs` before `tick()` and `endMs` at the end of `tick()` — `endMs = startMs + elapsedMs`, so setting `setMockMillis(firstEndMs + 1000u - elapsedMs)`? Wait: if `elapsedMs = (UINT32_MAX / 2u) + 2u`, then `startMs = firstEndMs + 1000u - elapsedMs` wraps around 32 bits cleanly, and `endMs = startMs + elapsedMs == firstEndMs + 1000u` (`endMs - firstEndMs == 1000u < 10000u`!), AND `elapsedMs = endMs - startMs == (UINT32_MAX / 2u) + 2u > budgetMs`!
       - Let's verify that arithmetic:
         - `budgetMs = (UINT32_MAX / 2u) + 1u` (`0x80000000u`)
         - `elapsedMs = budgetMs + 1u` (`0x80000001u`)
         - Tick 1: `startMs = 0x1000u`, `tick()` advances mock millis by `elapsedMs` -> `endMs = 0x80001001u`. Logs immediately (`hasLogged = true`, `lastLogMs = 0x80001001u`, `maxElapsedMs = 0x80000001u`).
         - Tick 2: `startMs = lastLogMs + 1000u - elapsedMs = 0x000013E8u` (`0x80001001u + 0x3E8u - 0x80000001u`). `tick()` advances mock millis by `elapsedMs` -> `endMs = 0x800013E9u`.
         - Check conditions on Tick 2:
           - `endMs - startMs` = `0x80000001u` (`> 0x80000000u`, enters `if (elapsedMs > budgetMs)`)
           - `endMs - lastLogMs` = `1000u` (`< 10000u`, `intervalElapsed == false`)
           - `elapsedMs == maxElapsedMs` (`isNewMax == false`)
           - Without overflow guard: `budgetMs * 2u == 0u`, so `elapsedMs > 0u` would be `TRUE` (bug)!
           - With overflow guard: `budgetMs <= (UINT32_MAX / 2u)` is `FALSE`, so `isDoubleBudget == false`!
           - Result: **0** warnings emitted (suppressed)!
         - And remember: `app.tick()` calls `millis()` at entry (`currentMillis`), then `startMs = millis()` before `module->tick()`, then `endMs = millis()` after — so `setMockMillis` works cleanly across that wrap! Note: double-check `_preconditionEngine.tick(currentMillis)` doesn't have any issue with that jump (if needed, `app.setWifiPreconditionRole` or normal startup met in `ApplicationTickBudgetLogTest` keeps `app` in `Running` state). Verify in native test run!

3. **`test/test_hardware/test_wifi/test_main.cpp`:**
   - Look at `test_wifi_manager_reset_config()` (lines 114-138).
   - `setUp()` calls `configMgr->beginAll()`, NOT `wifiMgr->begin()`.
   - When `wifiMgr->resetConfig()` runs (lines 119), `WifiManager::resetConfig()` calls `WiFi.disconnect(true, true); esp_wifi_restore();` which emits `ESP_ERR_WIFI_NOT_INIT` noise because ESP-IDF WiFi driver wasn't initialized!
   - Fix cleanly in `test_wifi_manager_reset_config()` (without modifying `modules/WifiManager/`): call `wifiMgr->begin();` right before `wifiMgr->resetConfig();` — wait: check if calling `wifiMgr->begin()` right after `updateWiFi("TestSSID", "TestPass123")` would start connecting to `"TestSSID"` in background during the test, and whether `WiFi.mode(WIFI_OFF)` or `wifiMgr->begin()` BEFORE `updateWiFi` is cleaner!
   - Calling `wifiMgr->begin()` before `updateWiFi` (when no credentials exist) starts the setup AP cleanly? Wait — check `tearDown()`! We don't want an active AP or DNS server left running into the next test or causing leaks if `WifiManager` destructor doesn't stop AP/DNS. Check `modules/WifiManager/WifiManager.cpp` destructor and `begin()` carefully, and choose the cleanest zero-noise approach (e.g., `wifiMgr->begin()` or `WiFi.mode(WIFI_STA)` / checking `esp_wifi_init` if needed — note `esp_wifi.h` works in `test_hardware/test_wifi`). Document clearly why you chose that approach in `## Completion Report`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/check_newlib_printf.py`.
- Record clearly in `## Completion Report` that `pio_test` (`native`: `test_application`) and `pio_test(esp32dev, test_hardware/test_wifi, compileOnly: true)` are delegated to the PA via MCP (`04-mcp-tooling.md`).
- Note `receipt_id: null` honestly if `pa wo verify` cannot pass due to pre-existing dirty `PROGRAM.md`/`pr-362`/`pr-363` files.
- Stage and commit ONLY your `allowed_files` + your `WORKORDER.md` (if in a branch workspace). Do NOT touch `.memory/`.
- Fill out `## Completion Report` in Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata).

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (awaiting PA MCP verification & atomic commit for Wave 1)
- **Commit / Receipt:** `commit_sha: null`, `receipt_id: null` (per Wave 1 shared-workspace coordination instructions, no `git add`/`git commit` was run; PA commits and verifies via MCP).
- **Files Modified (strictly within `allowed_files`):**
  - `modules/Application/Application.cpp` — in `Application::tick()` (lines 443–457), when `_wifiManager.getAPMode()` is true, compare `currentIP` against `"192.168.4.1"` instead of `WiFi.localIP()` (`0.0.0.0`), matching `_publishConfiguringEvent()` and stopping spurious 500 ms `APP_CONFIGURING` republishes in AP mode.
  - `test/test_unit/test_application/test_application.cpp`:
    - Added `#include "TimeManager.hpp"`.
    - Added `app.disableWifi();` in `ApplicationPreconditionLogDedupTest.RepeatedIdenticalCallsSuppressLogWhileEventStillPublishes` (line 1316) so `WifiManager` does not enter AP mode mid-loop at `t=2000` while toggling `WiFi.stub_local_ip`. (`ReminderEmitsAfter60Seconds` and `ReminderHandlesMillisWrapAround` only run 4 ticks: `Init -> ApStarting` on tick 2, `ApStarting -> startAccessPoint()` *after* the IP check on tick 3, and `"192.168.4.1"` vs `"192.168.1.12"` on tick 4, so all 3 publishes fire even without `disableWifi()`.)
    - Added `ApplicationPreconditionLogDedupTest.ApModeDoesNotRepublishConfiguringEvery500ms` (steps `WifiManager` past 2 s `Init` debounce -> `ApStarting` -> `startAccessPoint()`, warms up 1 throttle interval to settle `FallbackEngaged` + `"192.168.4.1"`, then asserts `configuringEventCount == 0` over 9 throttle intervals `t = 3100..7100` with `WiFi.stub_local_ip = 0.0.0.0`).
    - Extended `ApplicationTickBudgetLogTest.CoreTickables_ExposeNames` to assert `TimeManager::getTickName() == "TimeManager"` and (under `#ifdef WITH_OTA`) `OTAUpdateManager::getTickName() == "OTAUpdateManager"`.
    - Added `ApplicationTickBudgetLogTest.TickBudgetWarning_DoubleBudgetBoundaryAndOverflowGuard` verifying:
      - `elapsedMs == 2 * budgetMs` (60 ms with 30 ms budget, equal to `maxElapsedMs`) is suppressed, while `61 ms` bypasses and reports `1 suppressed`.
      - `budgetMs = (UINT32_MAX / 2u) + 1u` (`0x80000000u`) with `overrunMs = 0x80000001u` and wrapped `startMs` (`endMs - lastLogMs == 1000u`) does NOT overflow `budgetMs * 2u` to `0` and spuriously bypass rate-limiting.
  - `test/test_hardware/test_wifi/test_main.cpp`:
    - Added `#include <WiFi.h>` and bracketed `wifiMgr->resetConfig()` in `test_wifi_manager_reset_config()` with `WiFi.mode(WIFI_STA);` / `WiFi.mode(WIFI_OFF);`.
    - **Rationale & surfaced follow-up:** Inspecting Arduino-ESP32 `STA.cpp` / `WiFiGeneric.cpp` showed `WifiManager::begin()` calls `WiFi.disconnect(true, true)` *before* `WiFi.mode(...)`, so calling `wifiMgr->begin()` would still emit `STA disconnect failed! 0x3001: ESP_ERR_WIFI_NOT_INIT`. Calling `WiFi.mode(WIFI_STA)` initializes and starts the ESP-IDF WiFi driver cleanly without starting a captive AP or DNS server. **However**, `WiFi.disconnect(true, true)` in `modules/WifiManager/WifiManager.cpp:252-253` calls `wifiLowLevelDeinit()` -> `esp_wifi_deinit()` on STA-only teardown *right before* `esp_wifi_restore()`, so if `esp_wifi_restore()` still logs `ESP_ERR_WIFI_NOT_INIT` on hardware, the root fix belongs in `modules/WifiManager/WifiManager.cpp` (outside `WO-368.2` `allowed_files`) — e.g., calling `esp_wifi_restore()` before `WiFi.disconnect(true, true)` or passing `wifioff=false` first.
- **Verification Executed:**
  - `python3 scripts/check_newlib_printf.py` → `check_newlib_printf: OK (0 violations)` (exit code 0).
  - Delegated to PA via MCP (`04-mcp-tooling.md`; no raw `pio`/`platformio`/`esptool` CLI invoked):
    - `pio_test` (`native`, `test_unit/test_application`) — please confirm `TimeManager`/`OTAUpdateManager` LDF linkage and all new tests pass.
    - `pio_test` (`esp32dev`, `test_hardware/test_wifi`, `compileOnly: true`) — and note the `WifiManager::resetConfig()` `esp_wifi_restore()` ordering above if runtime log still shows `ESP_ERR_WIFI_NOT_INIT`.
