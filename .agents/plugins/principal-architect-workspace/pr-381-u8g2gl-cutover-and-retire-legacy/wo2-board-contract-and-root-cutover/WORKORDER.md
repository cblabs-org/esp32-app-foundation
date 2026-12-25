---
schema_version: 1
wo_id: WO-381.2
pr_id: PR-381
title: Flip WITH_DISPLAY_U8G2 -> WITH_DISPLAY_U8G2GL in board_contract, hardware/,
  platformio.ini, src/main.cpp, and test/stubs/
complexity: standard
depends_on:
- WO-381.1
status: PENDING
allowed_files:
- hardware/
- platformio.ini
- src/main.cpp
- test/stubs/
forbidden_files:
- modules/
- sample-app/
- template-app/
- web/
- test/test_unit/
- docs/
- scripts/
- .github/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 -c "import
  pathlib, re; bc = pathlib.Path('hardware/_common/board_contract.h').read_text();
  assert '#error' in bc and 'WITH_DISPLAY_U8G2 has been removed' in bc and 'mutually
  exclusive' in bc; pi = pathlib.Path('platformio.ini').read_text(); assert 'WITH_DISPLAY_U8G2GL'
  in pi and not re.search(r'WITH_DISPLAY_U8G2(?!GL)', pi); assert 'U8G2Display' not
  in pi; assert '_u8g2gl]' not in pi; sm = pathlib.Path('src/main.cpp').read_text();
  assert 'U8G2GLDisplayModule' in sm and 'WITH_DISPLAY_U8G2GL' in sm and 'U8G2Display'
  not in sm; print('WO-381.2 checks passed')"
max_attempts: 5
max_structural_failures: 2
spec_hash: 45c14c65e6b0608fe9b17613c742f3d45ee7cc91137807a110157d057b5d3acd
completion: null
---

# WO-381.2 — Flip WITH_DISPLAY_U8G2 -> WITH_DISPLAY_U8G2GL in board_contract, hardware/, platformio.ini, src/main.cpp, and test/stubs/

## 1. Role & Objective

Perform the atomic in-place build-flag cut-over from `WITH_DISPLAY_U8G2` to `WITH_DISPLAY_U8G2GL` across `hardware/`, root `platformio.ini`, `src/main.cpp`, and `test/stubs/` comments, with fail-loud `#error` guards (removed flag + LVGL mutual exclusion) in `hardware/_common/board_contract.h`, `U8G2GLUI` resolution via `lib_extra_dirs`, and zero duplicate `*_u8g2gl` `[env:*]` targets.

## 2. Strict Boundary Box & Constraints

- Modify **only** files inside `hardware/`, `platformio.ini`, `src/main.cpp`, and `test/stubs/`.
- Do **not** create any duplicate `*_u8g2gl` `[env:*]` environments in `platformio.ini`.
- Do **not** use raw `pio` / `platformio` / `esptool` CLI commands — use `pio-antigravity` MCP tools (`pio_build`) if build-checking here (passing `env: {"SKIP_WEB_TESTS": "1"}` is not exposed, or remember `pio_build` runs `scripts/run_web_tests.py` automatically on ESP32 targets).
- Do **not** run branch/remote/PR git commands (`git checkout`, `git switch`, `git branch`, `git push`, `git merge`, `git rebase`, `gh *`).
- Preserve the full 40-char upstream pin SHA `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` in `[u8g2gl]`.

## 3. Line-Item Instructions

1. **`hardware/_common/board_contract.h`:**
   - Before the display contract block, add fail-loud guards:
     ```cpp
     #ifdef WITH_DISPLAY_U8G2
     #error "WITH_DISPLAY_U8G2 has been removed; replace with WITH_DISPLAY_U8G2GL (and migrate custom boards to U8G2GL XML + IU8G2GLScreen)."
     #endif

     #if defined(WITH_DISPLAY_U8G2GL) && defined(WITH_DISPLAY_LVGL)
     #error "WITH_DISPLAY_U8G2GL and WITH_DISPLAY_LVGL are mutually exclusive; enable only one display driver per environment."
     #endif
     ```
   - Rename `#ifdef WITH_DISPLAY_U8G2` → `#ifdef WITH_DISPLAY_U8G2GL` and update all `#error` strings and closing comment to `WITH_DISPLAY_U8G2GL`, keeping all required `PIN_DISPLAY_*`, `U8G2_DISPLAY_TYPE`, and `static_assert` GPIO range checks intact.

2. **Board Headers (`hardware/esp32dev/board.h`, `hardware/esp32s3nano/board.h`, `hardware/native/board.h`, `hardware/_TEMPLATE/board.h`):**
   - Rename `#ifdef WITH_DISPLAY_U8G2` → `#ifdef WITH_DISPLAY_U8G2GL` in `esp32dev/board.h`, `esp32s3nano/board.h`, and `_TEMPLATE/board.h`.
   - Update comments in `hardware/native/board.h` (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`) and `hardware/_TEMPLATE/board.h` (`U8G2 Display Option` → `U8G2GL Display Option`, `U8G2DisplayModule` → `U8G2GLDisplayModule`, `U8G2BootLogo` → `U8G2GLBootLogo`, remove stale `#include "U8G2Display/U8G2BootLogo.h"`).

3. **`platformio.ini` (zero duplicate `[env:*]` targets):**
   - `[env:base_esp32]`: rename `-D WITH_DISPLAY_U8G2` → `-D WITH_DISPLAY_U8G2GL`. Keep `lib_extra_dirs = modules` on base so `crowpanel-128-rotary` doesn't scan `uidesign/ssd1322-256x64`.
   - `[esp32dev_common]` and `[esp32s3nano_common]`: rename `-D WITH_DISPLAY_U8G2` → `-D WITH_DISPLAY_U8G2GL`.
   - `[env:esp32dev]` and `[env:esp32s3nano]`: add `lib_extra_dirs = modules, uidesign/ssd1322-256x64` and add `${u8g2gl.lib_deps}` to `lib_deps`! (Keep `esp32dev_ha`, `esp32dev_ota`, `esp32s3nano_ble`, `esp32s3nano_ble_ota` inheriting cleanly.)
   - Update `[u8g2gl]` comment to note it is wired for `WITH_DISPLAY_U8G2GL` envs (keep full 40-char SHA `f1882b87f2130c83ea78afe9b7428ec49813d73a`).
   - `[env:crowpanel-128-rotary]`: change `build_unflags = -DWITH_DISPLAY_U8G2` → `-DWITH_DISPLAY_U8G2GL`, and `lib_ignore = U8G2Display` → `U8G2GLDisplay`.
   - `[env:native]`:
     - Rename `-DWITH_DISPLAY_U8G2` → `-DWITH_DISPLAY_U8G2GL`.
     - Add `uidesign/ssd1322-256x64` to `lib_extra_dirs = modules, adapters, uidesign/ssd1322-256x64`.
     - Remove hardcoded `-I uidesign/ssd1322-256x64/u8g2gl/generated` (now provided by `U8G2GLUI` via `modules/U8G2GLDisplay/library.json` and `lib_extra_dirs`).
     - Keep `U8G2GLUI` discoverable (add `U8G2GLUI` to `[env:native]` `lib_deps` only if PlatformIO LDF doesn't automatically resolve it from `U8G2GLDisplay`; we will verify in `WO-381.3`).

4. **`src/main.cpp`:**
   - Replace all `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`.
   - Replace `#include "U8G2Display.hpp"` and `#include "boards/DiagnosticsBoard.hpp"` with `#include "U8G2GLDisplay.hpp"`.
   - Replace `static U8G2DisplayModule displayModule(&branding);` and `static DiagnosticsBoard diagnosticsBoard{256, 64};` with `static U8G2GLDisplayModule displayModule(&branding);`.
   - In `setup()` under `#ifdef WITH_DISPLAY_U8G2GL`:
     ```cpp
     displayModule.getDiagnostics().configure(&app.getWifiManager());
     displayModule.getCarousel().add(&displayModule.getDiagnostics());
     ```
     (Remove `configuringStatus.setEngine(...)` — `Application` publishes `PRECONDITION_HEALTH` automatically.)

5. **`test/stubs/platform/NativeU8G2DisplayType.h`:**
   - Update header comments only (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, `U8G2Display.hpp` → `U8G2GLDisplay.hpp`). Do not change class/macro behavior.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/check_newlib_printf.py` (0 violations).
- Run `verification_command` and verify exit 0.
- Run `pio_build` on `esp32dev` (and `crowpanel-128-rotary`) via MCP to verify `U8G2GLDisplay` + `U8G2GLUI` link cleanly with zero duplicate symbols and `crowpanel-128-rotary` ignores `U8G2GLDisplay` cleanly! (If `esp32dev` fails solely because `modules/U8G2GLDisplay` needs an extra include, stop and report cleanly in Completion Report without editing outside `allowed_files`.)
- Stamp cryptographic receipt via `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-381.2"`) and fill `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

_Pending execution._
