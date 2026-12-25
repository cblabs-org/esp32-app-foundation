---
schema_version: 1
wo_id: WO-381.3
pr_id: PR-381
title: Delete legacy test_u8g2Display, migrate test_mcpServer display tests to real
  U8G2GLDisplayModule, and update test_u8g2glDisplay
complexity: standard
depends_on:
- WO-381.2
status: PENDING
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
completion: null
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

_Pending execution._
