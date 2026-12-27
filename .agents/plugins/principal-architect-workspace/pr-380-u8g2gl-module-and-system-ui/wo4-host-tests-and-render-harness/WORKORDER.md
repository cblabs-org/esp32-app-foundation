---
schema_version: 1
wo_id: WO-380.4
pr_id: PR-380
title: Add test/render/ CMake host render harness and test/test_unit/test_u8g2glDisplay/
  against real u8g2gl#f1882b87
complexity: architect
depends_on:
- WO-380.3
status: COMPLETED
allowed_files:
- test/test_unit/test_u8g2glDisplay/
- test/render/
- test/stubs/
forbidden_files:
- modules/
- uidesign/
- hardware/
- src/
- sample-app/
- template-app/
- platformio.ini
- scripts/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: 'cmake -S test/render -B tmp/render-build -DU8G2_SOURCE_DIR="$PWD/.pio/libdeps/native/U8g2"
  -DU8G2GL_SOURCE_DIR=/Users/mcneillm/Documents/Projects/U8G2GL && cmake --build tmp/render-build
  --target verify_all && python3 -c "import pathlib; t = pathlib.Path(''test/test_unit/test_u8g2glDisplay'');
  req = [''test_main.cpp'',''test_config.cpp'',''test_lifecycle.cpp'',''test_render_gating.cpp'',''test_snapshot.cpp'',''test_diagnostics.cpp'',''test_carousel_and_events.cpp'',''u8g2gl_ui_sources.cpp'',''u8g2_native_stubs.c''];
  assert all((t / f).is_file() for f in req), f''missing: {[f for f in req if not
  (t/f).is_file()]}''"'
max_attempts: 5
max_structural_failures: 2
spec_hash: ff09ff8b1e74542a9e7d5a949da14284156ce831454e996d447b3039e83ccaba
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - test/render/
  - test/test_unit/test_u8g2glDisplay/
  verification_summary: verify_all passed (16/16 deterministic PBM frames, diagnostics
    U+00B7 middle-dot verified sep_lit=2 dot_added_px=2); clang++ host GoogleTest
    passed 26/26 across 6 suites; pio_test triggered WO-380.5 to wire u8g2gl#f1882b87
    into [env:native].
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-380.4 — Add test/render/ CMake host render harness and test/test_unit/test_u8g2glDisplay/ against real u8g2gl#f1882b87

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.4` for `PR-380` (`prog-u8g2gl-display`).
Deliver:
1. The `test/render/` CMake host render harness verifying pixel-level rendering of all 8 contracted U8G2GL screens + `U8G2GLFaultScreen` using real `U8g2 2.36.18` and real `cblabs-org/u8g2gl#f1882b87`.
2. The `test/test_unit/test_u8g2glDisplay/` PlatformIO GoogleTest suite running cleanly under `pio_test(environment: "native", filter: "test_unit/test_u8g2glDisplay")` against real `cblabs-org/u8g2gl#f1882b87`, with ZERO regression to the full `pio_test(environment: "native")` suite.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `test/test_unit/test_u8g2glDisplay/`, `test/render/`, and `test/stubs/` (strictly minimal additive edits only if required — never break existing `test_u8g2Display` / `test_lvglDisplay` / other `env:native` tests!).
- **Forbidden:** Do NOT edit `modules/`, `uidesign/`, `hardware/`, `src/`, `sample-app/`, `template-app/`, `platformio.ini`, or `scripts/`.
- **MCP-First PlatformIO:** Run all PlatformIO tests via `pio-antigravity` MCP tool `pio_test` — NEVER raw `pio`/`platformio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Workspace hygiene:** Write build dirs and rendered PBM/PNG outputs inside `tmp/` (e.g. `tmp/render-build/`, `tmp/render-out/`), never `/tmp` and never commit large rendered binaries (`.agents/rules/02-tmp_workspace.md`).
- **Real runtime only:** `test/test_unit/test_u8g2glDisplay/` MUST compile and link against the real `cblabs-org/u8g2gl#f1882b87` runtime (`U8G2GL_PINNED_SHA = "f1882b87f2130c83ea78afe9b7428ec49813d73a"`) and real `uidesign/ssd1322-256x64/u8g2gl/generated/*.cpp` — NO fake stub runtime!
- Read-only spike reference: `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/test/render/` (adapt cleanly; note v0.29.8 uses `src/**/*.cpp` recursively and needs NO forced `-include u8g2gl_generated_config.h`!).

## 3. Line-Item Instructions

1. **`test/render/` CMake host render harness:**
   - `CMakeLists.txt`, `main.cpp`, and minimal `shim/` (`Arduino.h`, `Print.h`, `WiFi.h`, `WifiManager.hpp` with `copyHostname`/`copySSID`/`getAPMode`, `esp_heap_caps.h`, `HostEnvironment.hpp`/`.cpp`, plus `esp_log.h` / `FreeRTOS` if needed by `SystemScreens.cpp`).
   - Support BOTH U8g2 directory layouts via `U8G2_SOURCE_DIR`:
     - Upstream git layout (`csrc/*.c` + `cppsrc/U8g2lib.cpp`, `cppsrc/U8x8lib.cpp` if present).
     - PlatformIO Arduino layout (`src/clib/*.c` + `src/U8g2lib.cpp` + `src/U8x8lib.cpp`, as in `.pio/libdeps/native/U8g2`, which has NO `.git/` directory — do NOT fail or warn if `git describe` fails when `.git` is absent!).
   - Pin `U8G2_PINNED_VERSION "2.36.18"` and `U8G2GL_PINNED_SHA "f1882b87f2130c83ea78afe9b7428ec49813d73a"` for FetchContent fallback when `U8G2_SOURCE_DIR`/`U8G2GL_SOURCE_DIR` are unset.
   - Compile `u8g2gl_runtime` recursively via `file(GLOB_RECURSE U8G2GL_RUNTIME_SOURCES "${U8G2GL_DIR}/src/*.cpp")` followed by `list(FILTER U8G2GL_RUNTIME_SOURCES EXCLUDE REGEX "/src/editor/")`, with NO `-include u8g2gl_generated_config.h` flag!
   - Compile `u8g2gl_ui` from `uidesign/ssd1322-256x64/u8g2gl/generated/*.cpp` and `u8g2gl_screens` from `modules/U8G2GLDisplay/screens/*.cpp` + `U8G2GLCarouselEngine.cpp` + `U8G2GLScreensaverController.cpp` (with `BUILD_VERSION=harnessBuildVersion()`).
   - `main.cpp` renders ALL 8 screens (+ variants) into `tmp/render-out/*.pbm` (`256x64`, 2048-byte raw tile buffer verified):
     1. `sys_boot_splash` (logo + title + version)
     2. `sys_boot_loading` (title + status + 65% progress bar)
     3. `sys_configuring` (header + 3 precondition rows with prefixes + progress + IP footer)
     4. `sys_wifi_wizard` (title + AP SSID + portal URL)
     5. `sys_ota` (title + 42% progress bar + status)
     6. `sys_error` (title + long error message + code)
     7. `sys_gate_helper` (title + help text + URL)
     8. `sys_screensaver` (clock sizes 1, 2, 3 rendered cleanly)
     9. `diagnostics_connected` (with UTF-8 `\xC2\xB7` middle dot — assert lit pixels in the separator region between SSID and IP, confirming `u8g2_font_helvR08_tf` renders the dot, not an 8px gap!), `diagnostics_ap`, `diagnostics_disconnected`, `diagnostics_long_ssid`.
     10. `fault_screen_mismatch` (`U8G2GLFaultScreen` rendered when simulated panel is 128×64 or displayed on 256×64).
   - Assert every rendered frame is non-blank (minimum lit-pixel count > 0), exact expected dimensions, and deterministic (re-render produces identical bytes).
   - Define CMake custom target `verify_all` that builds and runs `render_harness --out ${REPO_ROOT}/tmp/render-out` and exits non-zero on any failure.
2. **`test/test_unit/test_u8g2glDisplay/` PlatformIO GoogleTest suite:**
   - **Generated UI linkage (`u8g2gl_ui_sources.cpp`):** Because `platformio.ini` `[env:native]` does not include `uidesign/ssd1322-256x64` in `lib_extra_dirs` yet (deferred to `PR-381`), include a thin unity-build wrapper `test/test_unit/test_u8g2glDisplay/u8g2gl_ui_sources.cpp` that `#include`s every `../../../uidesign/ssd1322-256x64/u8g2gl/generated/*.cpp` file (zero copy, zero `platformio.ini` edit!).
   - **Stateful `u8g2_native_stubs.c` (do NOT copy `test_u8g2Display`'s no-op stubs!):**
     - Populate real `u8x8_display_info_t` geometry + static tile buffers for BOTH `u8g2_Setup_ssd1306_i2c_128x64_noname_f` (128×64, `tile_buf_height = 8`, 1024 B) and `u8g2_Setup_ssd1322_nhd_256x64_f` (256×64, `tile_buf_height = 8`, 2048 B) so `getDisplayWidth()`, `getDisplayHeight()`, `getBufferTileWidth()`, `getBufferTileHeight()`, and `getBufferPtr()` return real coherent values!
     - Track a `sendBuffer()` call counter (`g_u8g2_send_buffer_count`, resettable by tests) and write deterministic sentinel bytes on draw calls (e.g., `u8g2_DrawStr`, `u8g2_DrawUTF8`, `u8g2_DrawBox`, `u8g2_ClearBuffer`) into the tile buffer so `test_render_gating.cpp` and `test_snapshot.cpp` verify actual buffer updates and dirty-gated skipping!
     - Define all fonts referenced by `U8G2GLUI` (`u8g2_font_helvR08_tf`, `u8g2_font_helvR10_tr`, `u8g2_font_helvB10_tr`, `u8g2_font_helvB12_tr`, plus any others emitted) and every U8g2 C symbol referenced by real `u8g2gl/src/` (`setMaxClipWindow`, `drawRBox`, `drawRFrame`, `drawFrame`, `drawDisc`, `drawCircle`, `drawEllipse`, `drawFilledEllipse`, `drawHLine`, `drawVLine`, `drawPixel`, `drawArc`, `getXOffsetUTF8`, `setFontMode`, `setBitmapMode`, `setFontPosTop`, `setFontRefHeightAll`, `setFlipMode`, etc.).
   - **Real `u8g2gl#f1882b87` LDF check:** Test with `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native", filter="test_unit/test_u8g2glDisplay")` and confirm `.pio/libdeps/native/u8g2gl` is installed at `f1882b87` and compiled by PlatformIO LDF (NO fake stub runtime!). If LDF fails to auto-discover the git URL from `modules/U8G2GLDisplay/library.json` in `env:native`, escalate cleanly to PA (`status: ESCALATED_TO_PA`) with the exact PlatformIO log so PA can decide whether to wire `${u8g2gl.lib_deps}` in `[env:native]` (without changing `WITH_DISPLAY_U8G2`).
   - Test files:
     - `test_main.cpp`: GoogleTest entry point.
     - `test_config.cpp`: `display` namespace, schema version `3`, full 8-key round-trip, legacy `sleepTimeout` migration (`dim=sleep/2`, `blank=sleep`), `dimTimeout` precedence, `targetFps` `0->30` & `60` exact round-trip, `clockFontSize` clamp `[1,3]`, `resetConfig()` defaults.
     - `test_lifecycle.cpp`: all 6 interface `static_assert`s (`ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`), mismatched 128×64 panel triggers `U8G2GLFaultScreen` (`isFaultMode() == true`), matched 256×64 panel satisfies `ui_display_matches()` (`isFaultMode() == false`, normal boot flow runs, fault screen NOT shown), `registerTabs()` registers `Display`, `Settings`, `Screenshot` and NOT `Carousel`.
     - `test_render_gating.cpp`: clean screen skips redundant `sendBuffer()` calls across repeated `tick()` calls; subject mutation marks screen dirty and flushes once after `1000 / targetFps` ms elapses (FPS rate cap verified).
     - `test_snapshot.cpp`: snapshot buffer size equals `tileWidth * tileHeight * 8` (2048 bytes on 256×64), copied bytes match rendered tile contents, `captureStoredPNG()` returns `false`, tear-free behavior check.
     - `test_diagnostics.cpp`: `formatDiagnostics()` connected (`\xC2\xB7`), AP mode, disconnected, uptime `Xh Xm Xs`, heap KB + `BUILD_VERSION`, long SSID truncation safety.
     - `test_carousel_and_events.cpp`: `U8G2GLCarouselEngine` (add/remove/clear/suspend/resume/next/previous/show/bounded `canAdvance` hold/eviction), `U8G2GLScreensaverController` (Active->Dimmed->Blanked->Wake, DimOnly vs FullSleep, `forceTimeout()`, `millis()` wraparound, clock font size), `SystemScreens` (boot splash->loading, configuring prefixes & overflow `"+N more"`, OTA success expiry vs failure hold, WiFi wizard, error fatal/non-fatal, gate helper), deferred EventBus dispatch (`app.configuring` WiFi wizard vs generic helper, `app.running`, `precondition.health`, `ota.progress`, `display.message`, `data.source.health`).
3. **Full native regression check:**
   - Run `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native", filter="test_unit/test_u8g2glDisplay")`.
   - Run `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native")` to confirm ZERO regression across existing suites (`test_u8g2Display`, `test_lvglDisplay`, etc.)!
   - Remember to report exact test suite pass counts and release any PIO lock if needed.
   - Note: if `U8G2GLDisplay.cpp` has a subtle bug discovered during real compilation/testing, do NOT edit `modules/U8G2GLDisplay/` (forbidden!) — set `status: ESCALATED_TO_PA` with exact compiler/test diagnostics so the PA can fix it in a bounded WO!

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `pa_wo_verify(wo_id="WO-380.4", path="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` after `verify_all` and `pio_test` both pass.
- Record receipt ID, commit SHA, `test/render/` frame summary (including lit-pixel counts & separator verification), and full `pio_test` summary in `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** Files implemented and locally verified via CMake `verify_all` and `clang++` GoogleTest harness (26/26 passed). Pending Tier 2 PA execution of `pio_test` (`pio-antigravity_pio` not exposed in isolated worker session) and `pa wo verify` receipt stamping (blocked solely by pre-existing dirty/untracked files under `.agents/plugins/principal-architect-workspace/`).
- **Files Created (all within `allowed_files`; zero modifications to `test/stubs/` or any forbidden path):**
  - `test/render/CMakeLists.txt`
  - `test/render/main.cpp`
  - `test/render/shim/Arduino.h`
  - `test/render/shim/HostEnvironment.cpp`
  - `test/render/shim/HostEnvironment.hpp`
  - `test/render/shim/Print.h`
  - `test/render/shim/WiFi.h`
  - `test/render/shim/WifiManager.hpp`
  - `test/render/shim/esp_heap_caps.h`
  - `test/render/shim/esp_log.h`
  - `test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h`
  - `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c`
  - `test/test_unit/test_u8g2glDisplay/u8g2gl_ui_sources.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_main.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_config.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_render_gating.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp`
  - `test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp`
- **Verification Summary:**
  - Exact `verification_command`: **PASSED** (exit 0; 9/9 required files present in `test/test_unit/test_u8g2glDisplay/`).
  - `test/render/` (`verify_all` -> `tmp/render-out/`): **16/16 frames PASSED** (all non-blank, exact buffer size 2048 B / 1024 B, byte-identical across re-render):
    - `sys_boot_splash`: 256×64, 2048 B, 1684 lit px, deterministic=yes
    - `sys_boot_loading`: 256×64, 2048 B, 2219 lit px, deterministic=yes
    - `sys_configuring`: 256×64, 2048 B, 1747 lit px, deterministic=yes
    - `sys_wifi_wizard`: 256×64, 2048 B, 789 lit px, deterministic=yes
    - `sys_ota`: 256×64, 2048 B, 1738 lit px, deterministic=yes
    - `sys_error`: 256×64, 2048 B, 1119 lit px, deterministic=yes
    - `sys_gate_helper`: 256×64, 2048 B, 1124 lit px, deterministic=yes
    - `sys_screensaver_size1`: 256×64, 2048 B, 58 lit px, deterministic=yes
    - `sys_screensaver_size2`: 256×64, 2048 B, 144 lit px, deterministic=yes
    - `sys_screensaver_size3`: 256×64, 2048 B, 195 lit px, deterministic=yes
    - `diagnostics_connected`: 256×64, 2048 B, 1408 lit px, deterministic=yes
    - `diagnostics_ap`: 256×64, 2048 B, 1481 lit px, deterministic=yes
    - `diagnostics_disconnected`: 256×64, 2048 B, 1331 lit px, deterministic=yes
    - `diagnostics_long_ssid`: 256×64, 2048 B, 1704 lit px, deterministic=yes
    - `fault_screen_mismatch`: 128×64, 1024 B, 852 lit px, deterministic=yes
    - `fault_screen_mismatch_256x64`: 256×64, 2048 B, 1075 lit px, deterministic=yes
    - `diagnostics_connected` U+00B7 middle-dot check: glyph present in `u8g2_font_helvR08_tf`, `sep_x=[61,64)`, `sep_lit=2`, `dot_added_px=2` vs two spaces.
  - `clang++` host build & run of `test/test_unit/test_u8g2glDisplay/` against real `/Users/mcneillm/Documents/Projects/U8G2GL/src` and `.pio/libdeps/native/{U8g2,ArduinoJson,googletest}` (matching `[env:native]` flags incl. `-DARDUINO=100`): **26/26 tests PASSED (6 test suites, 2 ms)**.
  - `pa wo verify WO-380.4 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`: exited 1 solely due to pre-existing dirty/untracked files under `.agents/plugins/principal-architect-workspace/` (zero out-of-scope edits by this worker).
- **Notes for Tier 2 PA:**
  - Run `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native", filter="test_unit/test_u8g2glDisplay")` and full `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native")`.
  - Confirm LDF installs `u8g2gl#f1882b87` into `.pio/libdeps/native/u8g2gl` from `modules/U8G2GLDisplay/library.json` (currently only `ArduinoJson`, `U8g2`, `googletest` exist in `.pio/libdeps/native/`).
  - Note: no bugs found in `modules/U8G2GLDisplay/`. Two real-runtime behaviors surfaced and were properly accommodated in tests: (1) `u8g2gl_label::measure()` schedules one follow-up frame after measuring new text when `long_mode != CLIP` (`u8g2gl_label.cpp:337-342`), and (2) `BootScreenController` transitions from splash to loading after `DEFAULT_SPLASH_DURATION_MS = 3000` ms.
  - Note: `u8g2_native_stubs.c` MUST be compiled with `-DARDUINO=100` (matches `[env:native]`) so `U8X8_USE_PINS` matches `u8g2_t` struct layout between C and C++.
