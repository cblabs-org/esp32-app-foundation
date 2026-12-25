---
schema_version: 1
wo_id: WO-381.1
pr_id: PR-381
title: Cut over U8G2GLDisplay portal carousel.js, library.json U8G2GLUI dep, Audit
  R2 fixes, and delete legacy U8G2Display
complexity: standard
depends_on: []
status: PENDING
allowed_files:
- modules/U8G2GLDisplay/
- modules/U8G2Display/
- web/display/display.js
- web/portal/index.html
forbidden_files:
- platformio.ini
- hardware/
- src/
- sample-app/
- template-app/
- test/
- docs/
- scripts/
- .github/
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/portalBuilder.py
  && python3 -c "import pathlib; assert not pathlib.Path('modules/U8G2Display').exists();
  assert pathlib.Path('modules/U8G2GLDisplay/web/carousel.js').is_file(); assert pathlib.Path('include/portal_assets/carousel_js.hpp').is_file();
  lj = pathlib.Path('modules/U8G2GLDisplay/library.json').read_text(); assert 'U8G2GLUI'
  in lj and '../../uidesign' not in lj; cpp = pathlib.Path('modules/U8G2GLDisplay/U8G2GLDisplay.cpp').read_text();
  assert '/carousel.js' in cpp and 'carousel_js_gz' in cpp; print('WO-381.1 checks
  passed')"
max_attempts: 5
max_structural_failures: 2
spec_hash: 8af57f5e3f4379f8663e28689dd44f029b531614c784cb1e2dbec1dd5d8d4e54
completion: null
---

# WO-381.1 — Cut over U8G2GLDisplay portal carousel.js, library.json U8G2GLUI dep, Audit R2 fixes, and delete legacy U8G2Display

## 1. Role & Objective

Atomically move `carousel.js` from legacy `modules/U8G2Display/web/carousel.js` into `modules/U8G2GLDisplay/web/carousel.js` while deleting the entire legacy `modules/U8G2Display/` directory (preserving `scripts/portalBuilder.py` basename-collision safety at every commit). Wire `/carousel.js` in `U8G2GLDisplayModule`, switch `modules/U8G2GLDisplay/library.json` from the hardcoded `-I../../uidesign/...` flag to a `U8G2GLUI` library dependency, resolve lightweight `PR-380` Audit Round 2 non-blocking items (`NON-BLOCKING-2`, `NON-BLOCKING-3`, `NON-BLOCKING-5`, and unused `TAG` warning in `U8G2GLScreensaverController.cpp`), and update portal comments in `web/display/display.js` and `web/portal/index.html`.

## 2. Strict Boundary Box & Constraints

- Modify or delete **only** files inside `modules/U8G2GLDisplay/`, `modules/U8G2Display/`, `web/display/display.js`, and `web/portal/index.html`.
- Do **not** run branch/remote/PR git commands (`git checkout`, `git switch`, `git branch`, `git push`, `git merge`, `git rebase`, `gh *`).
- Do **not** touch `platformio.ini`, `hardware/`, `src/`, `sample-app/`, `template-app/`, `test/`, `docs/`, `scripts/`, or `.github/`.
- Do **not** introduce `WITH_U8G2GL_INPUT` (`PR-382`) or any dependency on `U8G2Display`.
- Do **not** alter `IConfigurable` namespace `"display"` schema v3 keys or defaults.
- Preserve `git status` cleanliness outside `allowed_files` (`include/portal_assets/` is gitignored).

## 3. Line-Item Instructions

1. **Atomic `carousel.js` Move & Legacy Module Deletion:**
   - Copy `modules/U8G2Display/web/carousel.js` → `modules/U8G2GLDisplay/web/carousel.js`.
   - Update line 1-2 comment in `modules/U8G2GLDisplay/web/carousel.js` to note `U8G2GL only` (keep DOM IDs `#tab-carousel`, `#carousel-flip`, `#carousel-interval`, `#carousel-interval-btn`, `#carousel-boards-list` and REST endpoints `/api/display/status`, `/api/display/boards`, `/api/display/flip`, `/api/display/interval`, `/api/display/show` verified against `U8G2GLDisplay.cpp` and `web/portal/index.html`).
   - Delete the entire `modules/U8G2Display/` directory (`rm -rf modules/U8G2Display`).

2. **Wire `/carousel.js` in `modules/U8G2GLDisplay/U8G2GLDisplay.cpp` & Header Cleanup:**
   - In `U8G2GLDisplay.hpp`: remove the outdated PR-380 deferral note about `library.json` `-I../../uidesign/...` and missing `web/carousel.js`.
   - In `U8G2GLDisplay.cpp`:
     - Under `#ifndef UNIT_TEST`, add `#include "portal_assets/carousel_js.hpp"`.
     - In `registerTabs(ITabRegistry& registry)`, add:
       `registry.addTab("Carousel", "Display", 30, nullptr, "/carousel.js");`
     - In `registerRoutes(PsychicHttpServer& server)` (under `#ifndef UNIT_TEST`), register:
       ```cpp
       server.on("/carousel.js", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
           return serveGzipAsset(request, response, carousel_js_gz, carousel_js_gz_len, carousel_js_gz_etag, "application/javascript");
       });
       ```

3. **PR-380 Audit Round 2 Non-Blocking Fixes in `modules/U8G2GLDisplay/`:**
   - **`NON-BLOCKING-5` (`modules/U8G2GLDisplay/library.json`):** Replace `"-I../../uidesign/ssd1322-256x64/u8g2gl/generated"` in `build.flags` with a library dependency `{ "name": "U8G2GLUI" }` in `dependencies` (keep `"flags": ["-I.", "-I../../include"]`, do **not** add `"SPI"` which breaks native).
   - **`NON-BLOCKING-3` (`U8G2GLDisplay.cpp:captureStoredPNG`):** Do **NOT** delegate `captureStoredPNG()` to `capturePNG()` on the 8 KiB `BOARD_HTTP_STACK_SIZE` httpd stack during `DeepStackExecutor` OOM fallback (2 KiB `std::vector` copy + PNG encode risks stack/heap exhaustion under low-heap fallback). Keep `captureStoredPNG()` returning `false` with a concise comment explaining why.
   - **`NON-BLOCKING-2` (Thread safety for HTTP/MCP handlers):**
     - Add a `PendingControlCommand` struct + `std::vector<PendingControlCommand> _pendingControlQueue;` + `_pendingControl` `std::atomic<bool>` (guarded by existing `_pendingEventMutex`, matching `_pendingPreconditionUpdates` — **never** a single overwriting slot, so back-to-back commands are never lost!) for mutating HTTP/MCP routes (`/api/display/flip`, `/api/display/sleep`, `/api/display/interval`, `/api/display/clockFontSize`, `/api/display/show`, and `display_control` MCP tool). Drain `_pendingControlQueue` in FIFO order inside `_drainPendingEvents()` on the main-loop `tick()` thread so `_u8g2`, `_carousel`, `_screensaver`, and `_configManager->saveModuleConfig(this)` run strictly on `loopTask`.
     - Add a `DisplayStatusSnapshot` struct using owned strings (`std::string activeBoard`, `std::vector<BoardSnapshot>` with `std::string name`, `int index`, `bool isActive`, `bool isExpired`) — **never** raw `const char*` pointers to potentially removed screens — guarded by `mutable std::mutex _statusMutex` (never nested with `_pendingEventMutex` or `_frameSnapshotMutex`).
     - Update cached `std::atomic<bool>` / `std::atomic<uint8_t>` fields (`_cachedDimmed`, `_cachedSleeping`, `_cachedBrightness`) inside `_syncStatusSnapshot()`, and have `getBrightness()`, `isDimmed()`, and `isSleeping()` return those atomics so `DisplayServiceHelper::populateCommonStatus()` / `populateCommonMCPStatus()` never race with `tick()`. (Note: `lib/DisplayServiceHelper/DisplayServiceHelper.cpp`'s `registerBrightnessRoute()` calling `setBrightness()` + `saveModuleConfig()` is out of `PR-381` charter — record it as a noted residual in the Completion Report.)
     - Call `_syncStatusSnapshot()` right after `_drainPendingEvents()` **before** `if (_faultMode) return;`, after `_carousel.tick(now)` / modal expiry in `tick()`, and at the end of `_initHardwareAndUi()`, `applyConfig()`, `resetConfig()`, `setBrightness()`, `setFlipScreen()`, `setSleepTimeout()`, `setRotationInterval()`, `setTargetFps()`, `setClockFontSize()`, `showBase()`, `showModal()`, `clearModal()`, and `resetActivity()`. Also initialize defaults safely in the constructor.
     - Have `GET /api/display/status`, `GET /api/display/boards`, and MCP `display_status` read exclusively from `_statusSnapshot` under `_statusMutex` so HTTP/MCP threads never touch `_carousel`, `_screensaver`, or `_u8g2` directly.
     - **Important:** Preserve synchronous semantics of `applyConfig()`, `resetConfig()`, `setBrightness()`, `setFlipScreen()`, `setSleepTimeout()`, `setRotationInterval()`, `setTargetFps()`, `setClockFontSize()`, `resetActivity()`, and `showModal()`/`clearModal()` when called directly on the main loop / unit tests.
     - **Important:** Keep HTTP/MCP JSON response schemas identical (`{"status":"ok"}`, same field names in `display_status` and `/api/display/status` and `/api/display/boards`, same 400 validation errors for bad JSON/missing fields/out-of-range `index`). For `/api/display/show`, validate `index` against `_statusSnapshot.boards.size()`.
     - **Important:** In `display_control` MCP tool, also accept `dimTimeout` / `blankTimeout` / `rotationInterval` as `unsigned long` (matching existing behavior) and clamp `brightness` to `[0, 255]` and `clockFontSize` to `[1, 3]`.
   - **Compiler warning:** Remove the unused `static constexpr const char* TAG = "U8G2GLScreensaver";` at `modules/U8G2GLDisplay/U8G2GLScreensaverController.cpp:22`.

4. **Portal Comments:**
   - `web/display/display.js`: update line 4 comment `U8G2DisplayModule` → `U8G2GLDisplayModule`.
   - `web/portal/index.html`: update line 121 comment `U8G2DisplayModule` → `U8G2GLDisplayModule` and line 131 comment `U8G2 only` → `U8G2GL only`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Confirm `python3 scripts/check_newlib_printf.py` passes with 0 violations.
- Run `python3 scripts/portalBuilder.py` and confirm zero basename collisions and `include/portal_assets/carousel_js.hpp` is generated.
- Verify the `verification_command` exits 0, stamp cryptographic receipt via `pa_wo_verify` (passing `path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"` and `wo_id: "WO-381.1"`), and write the concise `## Completion Report`.
- Note: Do NOT run `pio_build`/`pio_test` in this WO because `platformio.ini` and `src/main.cpp` flip in `WO-381.2`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

_Pending execution._
