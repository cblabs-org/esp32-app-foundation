---
schema_version: 1
wo_id: WO-380.8
pr_id: PR-380
title: Fix Audit Round 1 BLOCKING-1 (reopen BootScreen on message/status), NON-BLOCKING-1,
  and NON-BLOCKING-2
complexity: standard
depends_on:
- WO-380.7
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/screens/SystemScreens.hpp
- modules/U8G2GLDisplay/screens/SystemScreens.cpp
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
- test/test_unit/test_u8g2glDisplay/test_config.cpp
forbidden_files:
- modules/U8G2Display/
- hardware/
- src/
- platformio.ini
- uidesign/
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3 -c "import
  pathlib; s = pathlib.Path('modules/U8G2GLDisplay/screens/SystemScreens.cpp').read_text();
  d = pathlib.Path('modules/U8G2GLDisplay/U8G2GLDisplay.cpp').read_text(); assert
  '_complete = false' in s; assert 'blankTimeout' in d and '!section[\"dimTimeout\"].isNull()
  || !section[\"blankTimeout\"].isNull()' in d; assert '!_screensaver.isActive()'
  in d; print('AUDIT FIX CHECK OK')"
max_attempts: 5
max_structural_failures: 2
spec_hash: f61675356819f09b0af0b6f35ab853c050b123191e2d9a1e3ace93f6e023b7af
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - modules/U8G2GLDisplay/screens/SystemScreens.hpp
  - modules/U8G2GLDisplay/screens/SystemScreens.cpp
  - modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  - test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
  - test/test_unit/test_u8g2glDisplay/test_config.cpp
  verification_summary: 'verification_command exit 0 (check_newlib_printf: OK (0 violations);
    AUDIT FIX CHECK OK).'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-380.8 — Fix Audit Round 1 BLOCKING-1, NON-BLOCKING-1, and NON-BLOCKING-2

## 1. Role & Objective

Remediate `AUDIT-round-1.md` (`PR-380`) cleanly with regression tests:
1. **`BLOCKING-1`:** `BootScreenController::setStatus()` never reset `_complete = false` (and only set `_loading = true` when `_activated && elapsed >= _splashDurationMs`), causing every post-boot `DISPLAY_MESSAGE` / `reportStatus()` after `clearStatus()` to be evicted on the same `tick()` before rendering (and hidden behind the logo if arriving during splash).
2. **`NON-BLOCKING-1`:** `applyConfig()` checked only `!section["dimTimeout"].isNull()`, discarding `blankTimeout`-only overrides.
3. **`NON-BLOCKING-2`:** `clearModal()` restored `_u8g2.setContrast(_brightness)` unconditionally even when dimmed/blanked by `_screensaver`.

## 2. Strict Boundary Box & Constraints

- Allowed files: the 5 files listed above ONLY.
- First read the exact target lines in `SystemScreens.hpp`, `SystemScreens.cpp`, `U8G2GLDisplay.cpp`, `test_carousel_and_events.cpp`, and `test_config.cpp` before editing.
- Keep Newlib-nano safe (`check_newlib_printf.py`).
- Do NOT run raw `pio` CLI or touch pre-existing dirty PA workspace files.

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/screens/SystemScreens.hpp` & `.cpp` (`BLOCKING-1`):**
   - In `BootScreenController::setStatus(const char* message, float progress)`: reset `_complete = false;` immediately on entry (so `reportStatus()` always reopens the boot screen after `clearStatus()`).
   - Add `void showMessage(const char* message);` on `BootScreenController`: sets `_complete = false;`, `_loading = true;`, calls `ui_set_sys_boot_loading(true);`, `ui_set_sys_boot_status(message ? message : "");`, and `ui_set_sys_boot_progress(0);` (or leaves progress cleanly at 0 without requiring `activate()` or waiting for `_splashDurationMs`).
2. **`modules/U8G2GLDisplay/U8G2GLDisplay.cpp` (`BLOCKING-1`, `NON-BLOCKING-1`, `NON-BLOCKING-2`):**
   - In `_drainPendingEvents()` handling `_pendingMessage` (`DISPLAY_MESSAGE`): call `_bootScreen.showMessage(_pendingMessageText);` before `showModal(&_bootScreen);` so runtime messages reopen `_bootScreen` AND appear immediately (`sys_boot_loading == true`) even after `clearStatus()` or during splash.
   - In `applyConfig()`: change `if (!section["dimTimeout"].isNull())` to `if (!section["dimTimeout"].isNull() || !section["blankTimeout"].isNull())` so `blankTimeout`-only overrides are preserved (keeping `dimTimeout` default `150000` when absent).
   - In `clearModal()`: wrap `_u8g2.setContrast(_brightness);` in `if (!_screensaver.isActive()) { ... }` so dismissing a modal while dimmed/blanked does not flash full brightness.
3. **`test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp` (`BLOCKING-1` regression test):**
   - Add a test verifying that after `bootstrapHardware()`, `begin(&bus)`, and `clearStatus()`, publishing `U8G2GLDisplayEvents::DISPLAY_MESSAGE` and running `tick()` keeps `visibleScreen() == &display.getBootScreen()`, `display.getBootScreen().isExpired() == false`, `ui_subject_sys_boot_loading.get() == true`, and `ui_subject_sys_boot_status.get()` matches the published message — AND verify `reportStatus()` after `clearStatus()` also reopens `_bootScreen` cleanly!
4. **`test/test_unit/test_u8g2glDisplay/test_config.cpp` (`NON-BLOCKING-1` regression test):**
   - Add a test verifying JSON `{"blankTimeout": 90000}` (without `dimTimeout` or `sleepTimeout`) sets `blankTimeout == 90000` and defaults `dimTimeout == 150000`.

## 4. Verification

- Run `verification_command` directly, update Part II of `wo8-audit-r1-fixes/WORKORDER.md` (`status: COMPLETED`, `verification_summary` <= 200 chars), and reply via `send_message`. Tier 2 PA will run `pio_test` and Step 6A Audit Round 2.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** COMPLETED (verification command exited `0`; ready for Tier 2 PA `pio_test` and Audit Round 2).
- **Files Modified (strictly within `allowed_files`):**
  - `modules/U8G2GLDisplay/screens/SystemScreens.hpp` (declared `BootScreenController::showMessage(const char* message)`)
  - `modules/U8G2GLDisplay/screens/SystemScreens.cpp` (reset `_complete = false;` on entry to `setStatus()`; implemented `showMessage()` setting `_complete = false`, `_loading = true`, `ui_set_sys_boot_loading(true)`, `ui_set_sys_boot_status(message ? message : "")`, `ui_set_sys_boot_progress(0)`)
  - `modules/U8G2GLDisplay/U8G2GLDisplay.cpp` (`_drainPendingEvents()` calls `_bootScreen.showMessage(msgBuf)` using mutex-copied buffer; `applyConfig()` checks `!section["dimTimeout"].isNull() || !section["blankTimeout"].isNull()`; `clearModal()` guards `_u8g2.setContrast(_brightness)` with `if (!_screensaver.isActive())`)
  - `test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp` (added `DisplayMessageAndReportStatusReopenBootScreenAfterClear`)
  - `test/test_unit/test_u8g2glDisplay/test_config.cpp` (added `BlankTimeoutOnlyOverridePreserved`)
- **Verification Summary:** Exact `verification_command` exited `0` (`check_newlib_printf: OK (0 violations)`, `AUDIT FIX CHECK OK`).
- **Notes:** No raw `pio` CLI executed; pre-existing dirty PA workspace files untouched. `receipt_id` and `commit_sha` left `null` (not committed; `pa-daemon_pa` MCP server unavailable in this session).
