---
schema_version: 1
wo_id: WO-381.3
pr_id: PR-381
title: Delete legacy test_u8g2Display, migrate test_mcpServer display tests to real
  U8G2GLDisplayModule, and update test_u8g2glDisplay
complexity: standard
depends_on:
- WO-381.2
status: COMPLETED
allowed_files:
- test/test_unit/test_u8g2Display/
- test/test_unit/test_u8g2glDisplay/
- test/test_unit/test_mcpServer/
forbidden_files:
- modules/
- platformio.ini
- hardware/
- src/
- sample-app/
- template-app/
- web/
- docs/
- scripts/
- .github/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 -c "import
  pathlib; assert not pathlib.Path('test/test_unit/test_u8g2Display').exists(); mcp
  = pathlib.Path('test/test_unit/test_mcpServer/test_displayMcpTools.cpp').read_text();
  assert 'WITH_DISPLAY_U8G2GL' in mcp and 'U8G2GLDisplay.hpp' in mcp and 'U8G2Display'
  not in mcp and 'IDisplayBoard' not in mcp; lc = pathlib.Path('test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp').read_text();
  assert 'hasTab(\"Carousel\")' in lc; print('WO-381.3 checks passed')"
max_attempts: 5
max_structural_failures: 2
spec_hash: cd53d209f12ffadfe11c63111cd3f6d3cbc1c4cfa81f6e23091aa3b8645fecba
completion:
  summary: Deleted legacy test/test_unit/test_u8g2Display/ (12 files), migrated
    test/test_unit/test_mcpServer/ display MCP tests onto real U8G2GLDisplayModule
    with synced native U8g2 stubs, updated test/test_unit/test_u8g2glDisplay/ for
    Carousel tab registration and PR-380 Audit R2 test follow-ups (NON-BLOCKING-1
    and NON-BLOCKING-4), and removed u8g2gl_ui_sources.cpp so U8G2GLUI links cleanly
    as a single PlatformIO library. check_newlib_printf.py and verification_command
    passed (exit 0); PA MCP pio_test passed 991/991 on native and 1015/1015 on
    native_ha. Pending PA commit (pa wo verify skipped per PA instruction).
  files_modified:
  - test/test_unit/test_u8g2Display/test_boards.cpp
  - test/test_unit/test_u8g2Display/test_carousel.cpp
  - test/test_unit/test_u8g2Display/test_config.cpp
  - test/test_unit/test_u8g2Display/test_eventbus_integration.cpp
  - test/test_unit/test_u8g2Display/test_main.cpp
  - test/test_unit/test_u8g2Display/test_module.cpp
  - test/test_unit/test_u8g2Display/test_screensaver.cpp
  - test/test_unit/test_u8g2Display/test_status_reporter.cpp
  - test/test_unit/test_u8g2Display/test_widgets_generic.cpp
  - test/test_unit/test_u8g2Display/test_widgets_primitives.cpp
  - test/test_unit/test_u8g2Display/u8g2_module_native_stubs.cpp
  - test/test_unit/test_u8g2Display/u8g2_native_stubs.c
  - test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  - test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
  - test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp
  - test/test_unit/test_u8g2glDisplay/u8g2gl_ui_sources.cpp
  - test/test_unit/test_mcpServer/test_displayMcpTools.cpp
  - test/test_unit/test_mcpServer/u8g2_module_mcp_stubs.cpp
  - test/test_unit/test_mcpServer/u8g2_native_stubs.c
  - test/test_unit/test_mcpServer/test_native_u8g2_hooks.h
  verification_summary: 'check_newlib_printf: OK (0 violations); WO-381.3 checks passed
    (exit 0); MCP pio_test native PASSED (991/991 in 00:01:17.014); MCP pio_test
    native_ha PASSED (1015/1015 in 00:01:24.003)'
  receipt_id: null
  commit_sha: null
---

# WO-381.3 — Delete legacy test_u8g2Display, migrate test_mcpServer display tests to real U8G2GLDisplayModule, and update test_u8g2glDisplay

## 1. Role & Objective

Delete `test/test_unit/test_u8g2Display/`, migrate `test/test_unit/test_mcpServer/` display MCP tests off legacy `U8G2Display` stubs onto the real `U8G2GLDisplayModule`, update `test/test_unit/test_u8g2glDisplay/` for `U8G2GLUI` linking + `/carousel.js` tab registration, and close `PR-380` Audit Round 2 test follow-ups (`NON-BLOCKING-1` and `NON-BLOCKING-4`). Verify full `native` and `native_ha` test suites pass via `pio_test`.

## 2. Strict Boundary Box & Constraints

- Modify or delete **only** files inside `test/test_unit/test_u8g2Display/`, `test/test_unit/test_u8g2glDisplay/`, and `test/test_unit/test_mcpServer/`.
- Do **not** edit `modules/`, `platformio.ini`, `hardware/`, `src/`, `sample-app/`, `template-app/`, `web/`, `docs/`, `scripts/`, or `.github/`.
- Use bare headers (`"U8G2GLDisplay.hpp"`, `"MCPToolRegistry.hpp"`, `"Application.hpp"`, `"EventBus.hpp"`) so PlatformIO LDF resolves transitive dependencies cleanly.
- Use `pio-antigravity` MCP `pio_test` (`environments: ["native"]` and `["native_ha"]`) — never raw `pio` CLI.
- Do **not** run branch/remote/PR git commands (`git checkout`, `git switch`, `git branch`, `git push`, `git merge`, `git rebase`, `gh *`).

## 3. Line-Item Instructions

1. **Delete legacy test suite:**
   - Remove the entire `test/test_unit/test_u8g2Display/` directory (`rm -rf test/test_unit/test_u8g2Display`).

2. **Update `test/test_unit/test_u8g2glDisplay/`:**
   - Inspect whether `U8G2GLUI` is now linked as a PlatformIO library via `lib_extra_dirs` + `U8G2GLDisplay/library.json`. If linking produces duplicate `ui_*` symbols with `u8g2gl_ui_sources.cpp`, remove `u8g2gl_ui_sources.cpp` so `U8G2GLUI` is compiled once! (If LDF does NOT pull `U8G2GLUI` automatically, keep `u8g2gl_ui_sources.cpp` and document why in the Completion Report.)
   - In `test_lifecycle.cpp`:
     - Replace `RegisterTabsExcludesCarouselInPR380` with `RegisterTabsIncludesCarousel`, verifying 4 tabs: `"Display"`, `"Settings"`, `"Screenshot"`, and `"Carousel"` (parent `"Display"`, order `30`, script `"/carousel.js"`).
     - Add focused test `RegisterMCPToolsControlClampsAndDrainsOnTick` verifying `display_control` enqueues mutations, drains on `tick()`, clamps `brightness` (`<0` -> `0`, `>255` -> `255`), `clockFontSize` (`<1` -> `1`, `>3` -> `3`), updates `flip`, `rotationInterval`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `wake`/`sleep`, and reflects accurately in `display_status`! (Audit R2 `NON-BLOCKING-4`.)
   - In `test_carousel_and_events.cpp`:
     - Split `DisplayMessageAndReportStatusReopenBootScreenAfterClear` into two isolated test cases (`DisplayMessageReopensBootScreenAfterClear` and `ReportStatusReopensBootScreenAfterClear`). (Audit R2 `NON-BLOCKING-1`.)
     - Add `ClearModalWhileDimmedPreservesDimContrast` asserting `clearModal()` does NOT restore full `_brightness` contrast while `_screensaver.isActive()`. (Audit R2 `NON-BLOCKING-1`.)
   - In `test_diagnostics.cpp`:
     - Add `ReadDiagnosticsInputsNullWifiManagerReturnsSafeDefaults` calling `readDiagnosticsInputs(nullptr)` and asserting `!wifiConnected`, `!apMode`, empty strings, and valid uptime/heap read. (Audit R2 `NON-BLOCKING-4`.)

3. **Migrate `test/test_unit/test_mcpServer/`:**
   - Update `test_displayMcpTools.cpp`:
     - Replace `#ifdef WITH_DISPLAY_U8G2` → `#ifdef WITH_DISPLAY_U8G2GL`.
     - Replace `#include "U8G2Display.hpp"` → `#include "U8G2GLDisplay.hpp"`.
     - Replace `DisplayMcpMockBoard : public IDisplayBoard` → `DisplayMcpMockScreen : public IU8G2GLScreen` (`u8g2gl_screen* screen() override { return nullptr; }`, `const u8g2gl_screen* screen() const override { return nullptr; }`, `bool isExpired() const override { return false; }`, `const char* getScreenName() const override { return name; }`).
     - Replace `U8G2DisplayModule display;` → `U8G2GLDisplayModule display;` and `display.carousel` → `display.getCarousel()`.
     - Update tool registration count expectation (`EXPECT_EQ(registry.size(), 2u)` on `UNIT_TEST` since `DisplayServiceHelper::registerCaptureTool` is excluded under `#ifndef UNIT_TEST` in `U8G2GLDisplayModule`).
     - Because `display_control` mutations drain on `tick()` and `display_status` reads `_statusSnapshot` (`WO-381.1` thread-safety fix), ensure `g_native_u8g2_use_256x64 = 1;` and call `display.tick(0)` in `SetUp()` (so `_statusSnapshot` is initialized without fault mode), AND call `display.tick(now)` after **both** `callTool("display_control", ...)` **and** direct carousel mutations (`display.getCarousel().add(...)` in `Status_CarouselBoardCount_ReflectsAddedBoards`, `display.getCarousel().suspend()` in `Status_CarouselSuspended_ReflectsSuspend`) before asserting updated `display_status` values! Also verify `flip`, `clockFontSize`, `rotationInterval`, and brightness clamping!
   - Delete `test/test_unit/test_mcpServer/u8g2_module_mcp_stubs.cpp` (now links real `U8G2GLDisplayModule`!).
   - Replace/sync `test/test_unit/test_mcpServer/u8g2_native_stubs.c` and copy `test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h` into `test/test_unit/test_mcpServer/test_native_u8g2_hooks.h` (the legacy `test_mcpServer/u8g2_native_stubs.c` is missing ~30 U8g2 C symbols plus `u8g2_font_helvR08_tf` and `u8g2_font_5x7_mf` needed by `U8G2GLUI`/`u8g2gl`). Each `test_unit/<suite>/` links independently, so syncing these files avoids missing-symbol failures without duplicate symbols.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `pio_test` on `native` AND `native_ha` via MCP (`pio-antigravity`) and confirm **all** unit tests pass (0 failures!). Note exact test counts for both envs.
- Run `python3 scripts/check_newlib_printf.py` and the `verification_command`.
- Stamp cryptographic receipt via `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-381.3"`) and fill `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

**Status:** `COMPLETED` (pending PA commit with `PA-WorkOrder: WO-381.3`; `pa wo verify` was not invoked per PA instruction).

### Changes Made (Strictly Within `allowed_files`)
1. **Deleted legacy test suite (`test/test_unit/test_u8g2Display/`):**
   - Removed all 12 files: `test_boards.cpp`, `test_carousel.cpp`, `test_config.cpp`, `test_eventbus_integration.cpp`, `test_main.cpp`, `test_module.cpp`, `test_screensaver.cpp`, `test_status_reporter.cpp`, `test_widgets_generic.cpp`, `test_widgets_primitives.cpp`, `u8g2_module_native_stubs.cpp`, and `u8g2_native_stubs.c`.
2. **Updated `test/test_unit/test_u8g2glDisplay/`:**
   - Deleted `u8g2gl_ui_sources.cpp` so `U8G2GLUI` links once via `modules/U8G2GLDisplay/library.json` and `[env:native].lib_extra_dirs` (`pio_test` confirmed clean single-copy linkage on both `native` and `native_ha`).
   - `test_lifecycle.cpp` — replaced `RegisterTabsExcludesCarouselInPR380` with `RegisterTabsIncludesCarousel` (verifies 4 tabs including `"Carousel"` with parent `"Display"`, order `30`, script `"/carousel.js"`), and added `RegisterMCPToolsControlClampsAndDrainsOnTick` (verifies queued mutations do not mutate before `tick()`, clamps `brightness` `-20->0` / `999->255` and `clockFontSize` `0->1` / `9->3`, updates `flip`, `rotationInterval`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `sleep` (`dimmed` -> `blanked`), `wake` (`active`), and checks `display_status` output).
   - `test_carousel_and_events.cpp` — split `DisplayMessageAndReportStatusReopenBootScreenAfterClear` into `DisplayMessageReopensBootScreenAfterClear` and `ReportStatusReopensBootScreenAfterClear`; added `ClearModalWhileDimmedPreservesDimContrast`.
   - `test_diagnostics.cpp` — added `ReadDiagnosticsInputsNullWifiManagerReturnsSafeDefaults` (resets `WiFi.stub_is_connected = false`, calls `setMockMillis(12345UL)`, verifies `!wifiConnected`, `!apMode`, empty strings, `uptimeMs == 12345UL`, `freeHeapBytes > 0`, and resets stubs afterward).
3. **Migrated `test/test_unit/test_mcpServer/`:**
   - Rewrote `test_displayMcpTools.cpp` to `WITH_DISPLAY_U8G2GL`, `"U8G2GLDisplay.hpp"`, `DisplayMcpMockScreen : public IU8G2GLScreen`, real `U8G2GLDisplayModule` instantiated via `std::unique_ptr` after `g_native_u8g2_use_256x64 = 1`, `display->begin()`, `ASSERT_FALSE(display->isFaultMode())`, and `display->tick(s_nowMs)` (`s_nowMs = 1000` in `SetUp()`), `display->getCarousel()`, `EXPECT_EQ(registry.size(), 2u)` under `UNIT_TEST`, `display->tick(s_nowMs)` after both `display_control` calls and direct carousel mutations, plus tests for `flip`, `clockFontSize` clamping, `rotationInterval`, brightness clamping (`-10->0`, `999->255`, `128->128`), and `sleep`/`wake` transitions.
     - Note: Under `#ifdef UNIT_TEST`, `U8G2GLDisplayModule::registerMCPTools()` omits `_serviceHelper.populateCommonMCPStatus(result)` (alongside `registerCaptureTool()`), so default brightness and clamping are asserted via `display->getBrightness()` while `display_status` checks cover `flip`, `clockFontSize`, `targetFps`, `activeBoard`, `screensaver.*`, and `carousel.*`.
   - Deleted `u8g2_module_mcp_stubs.cpp`.
   - Synced `u8g2_native_stubs.c` and copied `test_native_u8g2_hooks.h` verbatim from `test/test_unit/test_u8g2glDisplay/`.

### Verification Results
1. **`python3 scripts/check_newlib_printf.py` + `verification_command`:**
   ```text
   check_newlib_printf: OK (0 violations)
   WO-381.3 checks passed
   ```
   (Exit code: `0`)
2. **Stub parity check (`diff -u`):**
   - `test_native_u8g2_hooks.h` and `u8g2_native_stubs.c` match `test/test_unit/test_u8g2glDisplay/` verbatim (`stubs identical`).
3. **Scoped `git status --short test/`:**
   ```text
    M test/test_unit/test_mcpServer/test_displayMcpTools.cpp
    D test/test_unit/test_mcpServer/u8g2_module_mcp_stubs.cpp
    M test/test_unit/test_mcpServer/u8g2_native_stubs.c
    D test/test_unit/test_u8g2Display/test_boards.cpp
    D test/test_unit/test_u8g2Display/test_carousel.cpp
    D test/test_unit/test_u8g2Display/test_config.cpp
    D test/test_unit/test_u8g2Display/test_eventbus_integration.cpp
    D test/test_unit/test_u8g2Display/test_main.cpp
    D test/test_unit/test_u8g2Display/test_module.cpp
    D test/test_unit/test_u8g2Display/test_screensaver.cpp
    D test/test_unit/test_u8g2Display/test_status_reporter.cpp
    D test/test_unit/test_u8g2Display/test_widgets_generic.cpp
    D test/test_unit/test_u8g2Display/test_widgets_primitives.cpp
    D test/test_unit/test_u8g2Display/u8g2_module_native_stubs.cpp
    D test/test_unit/test_u8g2Display/u8g2_native_stubs.c
    M test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
    M test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp
    M test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
    D test/test_unit/test_u8g2glDisplay/u8g2gl_ui_sources.cpp
   ?? test/test_unit/test_mcpServer/test_native_u8g2_hooks.h
   ```
4. **MCP `pio_test` (executed by Principal Architect via `pio-antigravity_pio`; no raw `pio` CLI was invoked):**
   - `native`: **PASSED — 991 test cases: 991 succeeded in 00:01:17.014** (log `test-2026-12-25T15-34-26-720Z-2eb9bcc0.log`).
   - `native_ha`: **PASSED — 1015 test cases: 1015 succeeded in 00:01:24.003** (log `test-2026-12-25T15-36-04-227Z-1d2fcbe2.log`).
   - `U8G2GLUI` linked cleanly without `u8g2gl_ui_sources.cpp`.

### Notes for PA
- Unrelated dirty legacy PA workspace files were left untouched and unstaged.
- Ready for PA commit with trailer `PA-WorkOrder: WO-381.3` and follow-on `WO-381.4`.
