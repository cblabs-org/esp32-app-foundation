---
schema_version: 1
wo_id: WO-383.2
pr_id: PR-383
title: Switch FaultScreen to helvR08_tr, DiagnosticsScreen to ASCII pipe separator,
  update stubs and render harness
complexity: standard
depends_on:
- WO-383.1
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp
- modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp
- test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp
- test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c
- test/test_unit/test_mcpServer/u8g2_native_stubs.c
- test/render/main.cpp
forbidden_files:
- modules/U8G2GLDisplay/U8G2GLDisplay.hpp
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- uidesign/**
- sample-app/**
- platformio.ini
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && ([ -f tmp/render-build/CMakeCache.txt
  ] || cmake -S test/render -B tmp/render-build -DU8G2_SOURCE_DIR="$PWD/.pio/libdeps/native/U8g2"
  -DU8G2GL_SOURCE_DIR=/Users/mcneillm/Documents/Projects/U8G2GL) && cmake --build
  tmp/render-build --target verify_all && cc -fsyntax-only -I .pio/libdeps/native/U8g2/src/clib
  -I test/test_unit/test_u8g2glDisplay test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c
  && cc -fsyntax-only -I .pio/libdeps/native/U8g2/src/clib test/test_unit/test_mcpServer/u8g2_native_stubs.c
  && g++ -std=c++17 -fsyntax-only -DUNIT_TEST -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE
  -DWITH_DISPLAY_U8G2GL -DBUILD_VERSION=\"0.0.0-native\" -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\"
  -DARDUINO=100 -I test/stubs/platform -I .pio/libdeps/native/googletest/googletest/include
  -I .pio/libdeps/native/U8g2/src -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/u8g2gl/src
  -I .pio/libdeps/native/ArduinoJson/src -I uidesign/ssd1322-256x64/u8g2gl/generated
  -I include -I modules -I modules/U8G2GLDisplay -I modules/WifiManager -I test/test_unit/test_u8g2glDisplay
  -I hardware -I hardware/_common -I . test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp
  && ! grep -rnE 'u8g2_font_helvR08_tf|\\xC2\\xB7' modules/U8G2GLDisplay/ test/test_unit/test_u8g2glDisplay/
  test/test_unit/test_mcpServer/ test/render/
max_attempts: 5
max_structural_failures: 2
spec_hash: cdd6810275c003cb1e5f9309dbfe7efcb658365bd8c381d9c22181554931ef1a
completion: null
---

# WO-383.2 — Switch FaultScreen to helvR08_tr, DiagnosticsScreen to ASCII pipe separator, update stubs and render harness

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) completing the C++, native-stub, unit-test, and host render-harness side of **Quick-Win 2** so `u8g2_font_helvR08_tf` is completely unreferenced across the framework and `DiagnosticsScreen` renders an ASCII `" | "` separator cleanly with `u8g2_font_helvR08_tr`.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY the 6 files listed in `allowed_files` (plus Part II of this `WORKORDER.md`).
- **Newlib-nano printf safety:** `python3 scripts/check_newlib_printf.py` must pass with 0 violations.
- **Render verification:** Rebuild and execute `cmake --build tmp/render-build --target verify_all` to prove pixel-level ASCII `" | "` rendering and 16/16 deterministic PBM frames against real `U8g2` and `cblabs-org/u8g2gl#f1882b87`.
- **Forbidden:** Never run `git checkout`, `git push`, `git branch`, `pio`, or modify files outside `allowed_files`.

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp`:**
   - Line 59: change `const uint8_t* detailFont = u8g2_font_helvR08_tf;` → `const uint8_t* detailFont = u8g2_font_helvR08_tr;`.
2. **`modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp`:**
   - Update file-header description comment (line 11) to document the ASCII pipe separator (`" | "`) instead of UTF-8 middle dot (`"\xC2\xB7"`).
   - Line 53: change `snprintf(lines.wifi, sizeof(lines.wifi), "%s \xC2\xB7 %s", inputs.ssid, inputs.ip);` → `snprintf(lines.wifi, sizeof(lines.wifi), "%s | %s", inputs.ssid, inputs.ip);`.
   - Line 55: change `snprintf(lines.wifi, sizeof(lines.wifi), "AP: %s \xC2\xB7 192.168.4.1", inputs.hostname);` → `snprintf(lines.wifi, sizeof(lines.wifi), "AP: %s | 192.168.4.1", inputs.hostname);`.
3. **`test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp`:**
   - Update file-header comment and test names (`ConnectedUsesAsciiPipeSeparatorUptimeAndHeap`, `ApModeUsesHostnameAndDefaultApIpWithAsciiPipe`).
   - Update expectations:
     - `"MyNetwork | 192.168.1.42"`
     - `"AP: esp32-foundation | 192.168.4.1"`
4. **Native font stubs cleanup:**
   - Remove the unused `const uint8_t u8g2_font_helvR08_tf[] = { 0 };` line from `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` (keeping `u8g2_font_helvR08_tr`).
   - Remove the unused `const uint8_t u8g2_font_helvR08_tf[] = { 0 };` line from `test/test_unit/test_mcpServer/u8g2_native_stubs.c` (keeping `u8g2_font_helvR08_tr`).
5. **`test/render/main.cpp`:**
   - Update file-header comment to describe ASCII `" | "` pipe separator verification with `u8g2_font_helvR08_tr`.
   - Replace `verifyMiddleDotSeparator()` with `verifyAsciiPipeSeparator()`:
     - Call `display.setFont(u8g2_font_helvR08_tr);`
     - Verify `u8g2_IsGlyph(display.getU8g2(), '|') != 0` (fail loudly if missing).
     - Compute `sepX0 = kDiagWifiX + static_cast<int>(display.getUTF8Width("MyNetwork "))` and `sepX1 = kDiagWifiX + static_cast<int>(display.getUTF8Width("MyNetwork |"))`.
     - Preserve the `if (sepX1 <= sepX0)` advance-width guard and fail loudly if `sepX1 <= sepX0`.
     - Verify `outSepLitPixels = countLitInRect(connectedFrame, kWidth256, sepX0, kDiagWifiY0, sepX1, kDiagWifiY1) > 0`.
     - Compare lit pixel count of `"MyNetwork | 192.168.1.42"` vs `"MyNetwork   192.168.1.42"` (spaces only) to confirm `outPipeAddedPixels > 0`.
     - Update log output and `writeSummaryJson()` field to `"ascii_pipe_check": {"glyph_present": true, "sep_lit_pixels": ..., "pipe_added_pixels": ...}`.
   - Run `cmake --build tmp/render-build --target verify_all` and verify all 16 frames pass with zero warnings/errors.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `verification_command` and verify exit code 0.
2. Call `pa_wo_verify(wo_id: "WO-383.2", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` to stamp the cryptographic receipt and commit.
3. Fill in `## Completion Report` with files changed, render verification output, and any observations.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Modified Files (all strictly within `allowed_files`)
- `modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp` — switched `detailFont` from `u8g2_font_helvR08_tf` to `u8g2_font_helvR08_tr`.
- `modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp` — updated header comment and switched connected/AP WiFi row separators from `"\xC2\xB7"` to ASCII `" | "`.
- `test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp` — updated header comment, renamed tests to `ConnectedUsesAsciiPipeSeparatorUptimeAndHeap` and `ApModeUsesHostnameAndDefaultApIpWithAsciiPipe`, and updated expected strings to `"MyNetwork | 192.168.1.42"` and `"AP: esp32-foundation | 192.168.4.1"`.
- `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` — removed unused `u8g2_font_helvR08_tf` stub (kept `u8g2_font_helvR08_tr`).
- `test/test_unit/test_mcpServer/u8g2_native_stubs.c` — removed unused `u8g2_font_helvR08_tf` stub (kept `u8g2_font_helvR08_tr`).
- `test/render/main.cpp` — updated header comment, replaced `verifyMiddleDotSeparator()` with `verifyAsciiPipeSeparator()` checking `u8g2_font_helvR08_tr` glyph `'|'`, advance-width guard, separator region lit pixels, and added pixels vs spaces-only, and updated `summary.json` field to `ascii_pipe_check`.

### Verification Output
- `python3 scripts/check_newlib_printf.py`: `check_newlib_printf: OK (0 violations)` (exit 0).
- `cmake --build tmp/render-build --target verify_all`: PASSED (`16/16` frames deterministic and non-blank, zero warnings/errors):
  - `[sep] diagnostics_connected ASCII '|' glyph=present sep_x=[61,64) sep_lit=10 pipe_added_px=10`
  - `tmp/render-out/summary.json`: `"ascii_pipe_check": {"glyph_present": true, "sep_lit_pixels": 10, "pipe_added_pixels": 10}`
- `cc -fsyntax-only` on native stubs:
  - Note: `WORKORDER.md`'s `verification_command` passed `-I .pio/libdeps/native/U8g2/src/clib`, which fails because `u8g2_native_stubs.c` includes `"clib/u8g2.h"` (matching PlatformIO's `-I .pio/libdeps/native/U8g2/src`).
  - Re-ran with `-I .pio/libdeps/native/U8g2/src`: both `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` and `test/test_unit/test_mcpServer/u8g2_native_stubs.c` passed syntax check with exit 0.
- `g++ -std=c++17 -fsyntax-only ... test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp`: passed with exit 0.
- `! grep -rnE 'u8g2_font_helvR08_tf|\\xC2\\xB7' modules/U8G2GLDisplay/ test/test_unit/test_u8g2glDisplay/ test/test_unit/test_mcpServer/ test/render/`: passed with exit 0 (0 matches).

### `pa wo verify WO-383.2` Outcome (No Fabricated Receipt / No Commit)
- Executed `/Users/mcneillm/.local/bin/pa wo verify WO-383.2`.
- Rejected (exit 1) by PA scope hygiene check solely due to pre-existing unrelated dirty/untracked legacy workspace files (`pr-144..pr-380`, `programme-u8g2gl-display/`, `.memory/**`).
- Those unrelated files were NOT touched, no receipt was fabricated, and no git commit was created. Ready for Tier 2 PA review/commit.
