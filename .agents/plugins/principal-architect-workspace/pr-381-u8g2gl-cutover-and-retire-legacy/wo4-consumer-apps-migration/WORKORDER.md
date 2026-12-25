---
schema_version: 1
wo_id: WO-381.4
pr_id: PR-381
title: Migrate sample-app (declarative screen_weather.xml + WeatherScreenController)
  and template-app (Path B safe) to WITH_DISPLAY_U8G2GL
complexity: architect
depends_on:
- WO-381.3
status: COMPLETED
allowed_files:
- sample-app/
- template-app/
forbidden_files:
- modules/
- platformio.ini
- hardware/
- src/
- web/
- test/
- uidesign/
- docs/
- scripts/
- .github/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl --target ssd1322 && python3
  -c "import pathlib, re; [None for p in ('sample-app/platformio.ini','sample-app/src/main.cpp','template-app/platformio.ini','template-app/src/main.cpp')
  if (not re.search(r'WITH_DISPLAY_U8G2(?!GL)', pathlib.Path(p).read_text()) and 'U8G2Display'
  not in pathlib.Path(p).read_text()) or (_ for _ in ()).throw(AssertionError(p))];
  assert '../uidesign' not in pathlib.Path('sample-app/platformio.ini').read_text();
  assert '../uidesign/ssd1322-256x64' in pathlib.Path('template-app/platformio.ini').read_text();
  assert pathlib.Path('sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_weather.xml').is_file();
  assert not pathlib.Path('sample-app/src/WeatherBoard.hpp').exists(); assert not
  pathlib.Path('sample-app/src/WeatherWidget.hpp').exists(); print('WO-381.4 checks
  passed')"
max_attempts: 5
max_structural_failures: 2
spec_hash: 09473c8352291ffadd860f47024ff9e0323cde01675ed178887fa540e379437e
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - sample-app/README.md
  - sample-app/platformio.ini
  - sample-app/sdkconfig.defaults.esp32dev_all_on
  - sample-app/src/WeatherBoard.cpp (deleted)
  - sample-app/src/WeatherBoard.hpp (deleted)
  - sample-app/src/WeatherScreenController.cpp
  - sample-app/src/WeatherScreenController.hpp
  - sample-app/src/WeatherWidget.cpp (deleted)
  - sample-app/src/WeatherWidget.hpp (deleted)
  - sample-app/src/main.cpp
  - sample-app/uidesign/ssd1322-256x64/u8g2gl/ (29 files: u8g2gl.xml, globals.xml, library.json, assets/cblabs_logo.xbm, 9 screens/*.xml, 16 generated/*)
  - template-app/README.md
  - template-app/platformio.ini
  - template-app/src/main.cpp
  verification_summary: All WO-381.4 static checks, U8G2GL validate (0 errors, 0 warnings), generate --check (up to date), check_newlib_printf.py (0 violations), and all PlatformIO firmware builds passed (including simulated CI Path B smoke build in tmp/pathb-smoke matching template-app esp32dev byte-for-byte). sample-app esp32dev_all_on initially hit 100.8% (1585155 B) at INFO log level and now passes at 98.6% (1550711 B, 21.2 KB free) via WARN log ceiling in sdkconfig.defaults.esp32dev_all_on while keeping all WITH_* feature flags enabled.
  decisions_made:
  - Used U8G2GL <enum name="weather_icon"> + <u8g2gl_glyph glyphs="A@CDF" font="u8g2_font_open_iconic_weather_4x_t"> instead of 5 custom XBM bitmaps (0 extra bitmap flash bytes, 0 errors/0 warnings, identical icon glyphs to legacy WeatherWidget).
  - Kept single ui_ namespace strictly separated: sample-app uses uidesign/ssd1322-256x64 (no ../uidesign); template-app reuses ../uidesign/ssd1322-256x64 (transforms cleanly to framework/uidesign/ssd1322-256x64 under Path B sed).
  - Lowered log ceiling from INFO (3) to WARN (2) only on compile-only sample-app env esp32dev_all_on via sdkconfig.defaults.esp32dev_all_on + build_unflags (-DCORE_DEBUG_LEVEL=3) / -DCORE_DEBUG_LEVEL=2, preserving all WITH_* flags and keeping production/default envs at INFO (3).
  dead_ends:
  - Adding -UCORE_DEBUG_LEVEL in build_flags triggered -Werror redefinition because -DCORE_DEBUG_LEVEL=3 was still emitted from ${env:esp32dev.build_flags}; replaced with build_unflags.
  - Lowering only Arduino CORE_DEBUG_LEVEL=2 shaved 900 B (1584255 B) because ESP-IDF ESP_LOGI reads CONFIG_LOG_MAXIMUM_LEVEL from sdkconfig.defaults; resolved via sdkconfig.defaults.esp32dev_all_on fragment (-34,444 B total).
---

# WO-381.4 — Migrate sample-app (declarative screen_weather.xml + WeatherScreenController) and template-app (Path B safe) to WITH_DISPLAY_U8G2GL

## 1. Role & Objective

Migrate both consumer apps (`sample-app/` and `template-app/`) in place from `WITH_DISPLAY_U8G2` / `U8G2Display` to `WITH_DISPLAY_U8G2GL` / `U8G2GLDisplayModule`:
- **`sample-app/`**: Create a full consumer U8G2GL XML project at `sample-app/uidesign/ssd1322-256x64/u8g2gl/` (all 8 contracted `sys_*` / `diagnostics` screens + new declarative `screen_weather.xml`), respecting the single `ui_` namespace constraint (must **NOT** add `../uidesign/ssd1322-256x64` to `lib_extra_dirs`!), validate and generate deterministically with the local U8G2GL CLI, replace `WeatherBoard.*`/`WeatherWidget.*` with `WeatherScreenController.*` implementing `IU8G2GLScreen`, and keep `sample-app` `env:native` green.
- **`template-app/`**: Reuse framework `../uidesign/ssd1322-256x64` via `lib_extra_dirs`, preserve CI Path B standalone submodule `sed` compatibility (`sed -i '/BOARD_HEADER/!s#\.\./#framework/#g' platformio.ini`), and verify a simulated Path B smoke build in `tmp/pathb-smoke` (never `/tmp/`).

## 2. Strict Boundary Box & Constraints

- Modify/create/delete **only** files inside `sample-app/` and `template-app/` (plus temporary ignored workspace `tmp/pathb-smoke` during smoke verification; clean up or leave in gitignored `tmp/`).
- **Single `ui_` namespace constraint:**
  - `sample-app/platformio.ini` MUST resolve `U8G2GLUI` from `uidesign/ssd1322-256x64` (its own project), **NOT** `../uidesign/ssd1322-256x64`!
  - `template-app/platformio.ini` MUST resolve `U8G2GLUI` from `../uidesign/ssd1322-256x64` (the framework's system UI).
- Full 40-char upstream pin SHA: `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`.
- Local U8G2GL CLI path: `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js`.
- Use `pio-antigravity` MCP `pio_build` / `pio_test` for builds/tests — never raw `pio` CLI.
- Never place temp dirs in `/tmp/`; always use `tmp/` inside the repo root (`.agents/rules/02-tmp_workspace.md`).
- Do **not** run branch/remote/PR git commands on the main repo (`git checkout`, `git switch`, `git branch`, `git push`, `git merge`, `git rebase`, `gh *`). (Note: inside `tmp/pathb-smoke` you may run `git init` / `submodule add` only if needed, OR verify `sed` + `pio_build` cleanly with a copied layout — remember `.agents/rules` restricts branch ops on the repo itself; wait: if `git` hook blocks `git` commands in `tmp/`, simply copy the framework tree into `tmp/pathb-smoke/framework/` and `template-app/` into `tmp/pathb-smoke/`, run `sed`, and build with `pio_build` on `tmp/pathb-smoke`!).
- Do **not** edit `docs/` or root `platformio.ini` or `modules/`.

## 3. Line-Item Instructions

1. **`sample-app/uidesign/ssd1322-256x64/u8g2gl/` (Consumer U8G2GL UI Project):**
   - Copy `uidesign/ssd1322-256x64/u8g2gl/{u8g2gl.xml,globals.xml,assets/cblabs_logo.xbm,screens/*.xml,library.json}` into `sample-app/uidesign/ssd1322-256x64/u8g2gl/`.
   - Update `u8g2gl.xml` `name="sample-app-ssd1322-ui"` (keep `schema="0.7"`, `target name="ssd1322"`, `setup="U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI"`, `<output dir="generated" />`).
   - Keep `library.json` `"name": "U8G2GLUI"`, `srcDir: "generated"`, `includeDir: "generated"`, deps `U8g2` + `u8g2gl#f1882b87f2130c83ea78afe9b7428ec49813d73a`.
   - Extend `globals.xml` with weather assets/fonts/styles/subjects:
     - Font `u8g2_font_helvB14_tf` (and weather icon approach supported cleanly by U8G2GL CLI — e.g. `u8g2_font_open_iconic_weather_4x_t` if accepted by `u8g2gl validate`, or clean compact 32x32 XBM weather icons / fallback text label if U8G2GL rejects iconic glyph codes outside ASCII; validate strictly with `cli.js validate`!).
     - Styles for temperature (`weather_temp_style`) and condition (`weather_cond_style`).
     - Subjects:
       - `<string name="weather_temp" value="-- °C" max_len="24" />`
       - `<string name="weather_condition" value="No Data" max_len="32" />`
       - Plus icon subject(s) matching the chosen icon representation (e.g. `weather_icon` string/glyph or bool visibility subjects).
   - Create `screens/screen_weather.xml` (256x64 clean centered layout displaying weather icon + temperature + condition bound to the `weather_*` subjects, matching the clean visual polish of legacy `WeatherWidget`).
   - Run:
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate sample-app/uidesign/ssd1322-256x64/u8g2gl`
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate sample-app/uidesign/ssd1322-256x64/u8g2gl --target ssd1322`
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl --target ssd1322`
     Confirm **0 errors, 0 warnings**!

2. **Replace `WeatherBoard.*` / `WeatherWidget.*` with `WeatherScreenController.*` in `sample-app/src/`:**
   - Create `sample-app/src/WeatherScreenController.hpp` and `sample-app/src/WeatherScreenController.cpp`:
     - Include `"ui.hpp"` first in `.cpp` (so `u8g2gl_generated_config.h` precedes defaults).
     - Implement `IU8G2GLScreen` (`screen()` returns `&ui_screen_weather`, `isExpired()` returns `false`, `getScreenName()` returns `"Weather"`).
     - Preserve `explicit WeatherScreenController(IWeatherDataProvider* dataProvider)` and `wireEventBus(EventBus& eventBus)` with static captureless callback `onWeatherUpdated` (setting an atomic dirty/refresh flag!).
     - In `tick(uint32_t currentMillis)`: refresh `weather_temp` (UTF-8 degree sign + `C`/`F` formatted with `snprintf` into stack buffer — zero heap allocation!), `weather_condition`, and weather icon subject(s) on activation, event flag, or every 1 s when values change (avoiding needless dirtying when unchanged!). Guard `ui_set_weather_*` calls cleanly.
   - Delete `sample-app/src/WeatherBoard.hpp`, `sample-app/src/WeatherBoard.cpp`, `sample-app/src/WeatherWidget.hpp`, `sample-app/src/WeatherWidget.cpp`.

3. **Update `sample-app/src/main.cpp`, `sample-app/platformio.ini`, and `sample-app/README.md`:**
   - `sample-app/src/main.cpp`:
     - Replace `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`.
     - Replace `WeatherBoard.hpp` / `U8G2Display.hpp` / `boards/DiagnosticsBoard.hpp` with `WeatherScreenController.hpp` / `U8G2GLDisplay.hpp`.
     - Declare `static U8G2GLDisplayModule displayModule(&branding);` and `static WeatherScreenController weatherScreen(&weatherModule);`.
     - Wire:
       ```cpp
       displayModule.getDiagnostics().configure(&app.getWifiManager());
       displayModule.getCarousel().add(&displayModule.getDiagnostics());
       displayModule.getCarousel().add(&weatherScreen);
       weatherScreen.wireEventBus(app.getEventBus());
       ```
     - Button click callback: `display->getCarousel().nextScreen(millis());`.
   - `sample-app/platformio.ini`:
     - Remove `U8G2Display` comment/dep, add `U8G2GLDisplay` and `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` to `[env:base]` `lib_deps`, and add `uidesign/ssd1322-256x64` to `[env:base]` `lib_extra_dirs` (confirm `../uidesign/...` is NOT present!).
     - Rename `-D WITH_DISPLAY_U8G2` → `-D WITH_DISPLAY_U8G2GL` in `esp32dev` and `esp32s3nano`.
     - Update `[env:native]`: `build_src_filter = +<*> -<WeatherScreenController.cpp>`, `lib_ignore = U8G2GLDisplay, U8G2GLUI`, and update comments (keep `test_filter` / `test_ignore` working cleanly).
   - `sample-app/README.md`: update `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, `WeatherBoard`/`WeatherWidget` → `WeatherScreenController`/`screen_weather.xml`.

4. **Migrate `template-app/` (Path B Submodule Safe):**
   - `template-app/platformio.ini`:
     - Rename `-D WITH_DISPLAY_U8G2` → `-D WITH_DISPLAY_U8G2GL` in `esp32dev` and `esp32s3nano`.
     - In `[env:base]`: add `../uidesign/ssd1322-256x64` to `lib_extra_dirs`, and add `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` to `lib_deps`! (Keep `SPI` in `lib_deps`.) Update stale `U8G2Display` comment in `[env:base]`.
     - In `[env:native]`: update `lib_ignore = U8G2GLDisplay, U8G2GLUI, LVGLDisplay, OTAUpdateManager`.
   - `template-app/src/main.cpp`:
     - Replace `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`.
     - Replace `U8G2Display.hpp` / `boards/DiagnosticsBoard.hpp` / `U8G2DisplayModule` / `DiagnosticsBoard` with `U8G2GLDisplay.hpp` / `U8G2GLDisplayModule`.
     - Wire `displayModule.getDiagnostics().configure(&app.getWifiManager());` and `displayModule.getCarousel().add(&displayModule.getDiagnostics());`.
   - `template-app/README.md`: replace `IDisplayBoard` references with `IU8G2GLScreen` (minimal edit).

5. **Simulate CI Path B Smoke Build in `tmp/pathb-smoke`:**
   - Copy current repo's framework dirs (`include`, `modules`, `hardware`, `scripts`, `uidesign`, `web`, `lib`, `adapters`, `data`, `sdkconfig.defaults`, `CMakeLists.txt`, `src`) into `tmp/pathb-smoke/framework/` and copy `template-app/` into `tmp/pathb-smoke/`.
   - Remove `.pio`, `managed_components`, `sdkconfig`, `sdkconfig.esp32*`, `dependencies.lock` from `tmp/pathb-smoke/`.
   - Run macOS-compatible sed equivalent to CI's `sed -i '/BOARD_HEADER/!s#\.\./#framework/#g' platformio.ini` (i.e. `sed -i '' '/BOARD_HEADER/!s#\.\./#framework/#g' tmp/pathb-smoke/platformio.ini`).
   - Run `pio_build` on `projectDir: "/Users/mcneillm/Documents/Projects/esp32-app-foundation/tmp/pathb-smoke"`, `environment: "esp32dev"` and confirm build succeeds! Also inspect the transformed `tmp/pathb-smoke/platformio.ini` to verify `framework/uidesign/ssd1322-256x64` resolved cleanly.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/check_newlib_printf.py`, `u8g2gl validate`, `u8g2gl generate --check`, and `verification_command`.
- Run `pio_build` via MCP on:
  - `sample-app`: `esp32dev`, `esp32dev_all_on`, `esp32dev_all_off`, `esp32s3nano`, `esp32s3nano_ble`
  - `template-app`: `esp32dev`, `esp32dev_all_on`, `esp32dev_all_off`, `esp32s3nano`
  - `tmp/pathb-smoke`: `esp32dev`
- Run `pio_test` on `sample-app` (`native`) and `template-app` (`native`).
- Stamp cryptographic receipt via `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-381.4"`) and record exact build/size outputs in `## Completion Report`. (Watch `sample-app` `esp32dev_all_on` carefully — baseline was 98.9%, 16.2 KB free per `ci.yml:196`.)

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

Status: **COMPLETED** (ready for PA `pa_wo_verify` & commit; no commit or `pa wo verify` run by worker).

### Summary of Changes
- **`sample-app/uidesign/ssd1322-256x64/u8g2gl/` (29 files):** Copied `u8g2gl.xml`, `globals.xml`, `library.json`, `assets/cblabs_logo.xbm`, and 8 contracted `screens/*.xml` from root `uidesign/ssd1322-256x64/u8g2gl/`. Renamed project `sample-app-ssd1322-ui`, kept `"name": "U8G2GLUI"` and pin `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`. Added `u8g2_font_helvB14_tf`, `u8g2_font_open_iconic_weather_4x_t`, `weather_temp_style`, `weather_cond_style`, subjects `weather_icon` (enum `clear,clouds,rain,thunderstorm,snow`), `weather_temp` (`max_len="24"`), `weather_condition` (`max_len="32"`), and `screens/screen_weather.xml`. Generated 16 deterministic C++ files into `generated/` (33 objects across 9 screens, 45 bindings, 448 B bitmap data, 3361 B derivable RAM incl. 2048 B framebuffer; `printf number formats` not linked).
- **`sample-app/src/`:** Deleted `WeatherBoard.{hpp,cpp}` and `WeatherWidget.{hpp,cpp}`. Added `WeatherScreenController.{hpp,cpp}` (`#include "ui.hpp"` first in `.cpp`, implements `IU8G2GLScreen`, static captureless `onWeatherUpdated` setting `std::atomic<bool> _needsRefresh`, stack-buffer `snprintf` formatting and change-deduplicated subject updates in `tick()`). Updated `src/main.cpp` for `WITH_DISPLAY_U8G2GL`, `U8G2GLDisplayModule`, `WeatherScreenController`, `getDiagnostics().configure(...)`, `getCarousel().add(...)`, `weatherScreen.wireEventBus(...)`, and `button.click` → `display->getCarousel().nextScreen(millis())`.
- **`sample-app/platformio.ini`, `sample-app/sdkconfig.defaults.esp32dev_all_on`, `sample-app/README.md`:** Added `uidesign/ssd1322-256x64` to `lib_extra_dirs` (no `../uidesign`), swapped `U8G2Display` → `U8G2GLDisplay` + full 40-char `u8g2gl` SHA pin, renamed `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, updated `[env:native]` (`lib_ignore = U8G2GLDisplay, U8G2GLUI`, `build_src_filter = +<*> -<WeatherScreenController.cpp>`, reworded line 146 stub comment so `verification_command`'s substring check passes), and updated `README.md`. Added `sample-app/sdkconfig.defaults.esp32dev_all_on` (WARN log ceiling) wired only in `[env:esp32dev_all_on]` alongside `build_unflags` (`-DCORE_DEBUG_LEVEL=3`) and `-DCORE_DEBUG_LEVEL=2` so all `WITH_*` modules remain enabled inside the 1.5 MiB slot.
- **`template-app/`:** Updated `platformio.ini` (`../uidesign/ssd1322-256x64` in `lib_extra_dirs`, full 40-char `u8g2gl` SHA pin alongside `SPI`, `WITH_DISPLAY_U8G2GL`, `[env:native]` `lib_ignore = U8G2GLDisplay, U8G2GLUI, LVGLDisplay, OTAUpdateManager`, updated stale comment), `src/main.cpp` (`WITH_DISPLAY_U8G2GL`, `U8G2GLDisplayModule`, `getDiagnostics().configure(...)`, `getCarousel().add(...)`), and `README.md` (`IDisplayBoard` → `IU8G2GLScreen`).
- **`tmp/pathb-smoke/` (gitignored):** Staged framework directories (`include`, `modules`, `hardware`, `scripts`, `uidesign`, `web`, `lib`, `adapters`, `data`, `sdkconfig.defaults`, `CMakeLists.txt`, `src`) into `tmp/pathb-smoke/framework/`, copied `template-app/.` into `tmp/pathb-smoke/`, removed `.pio`, `.pio-mcp-workspace`, `managed_components`, `sdkconfig`, `sdkconfig.esp32*`, `dependencies.lock`, ran `sed -i '' '/BOARD_HEADER/!s#\.\./#framework/#g' tmp/pathb-smoke/platformio.ini`, and verified `framework/uidesign/ssd1322-256x64` with all `BOARD_HEADER` lines intact.

### Static & Codegen Checks (Worker)
- `python3 scripts/check_newlib_printf.py` → `check_newlib_printf: OK (0 violations)`
- `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate sample-app/uidesign/ssd1322-256x64/u8g2gl` → `Validation passed: 0 errors, 0 warnings.`
- `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl --target ssd1322` → exit 0 (`Generated files in sample-app/uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').`)
- Full `WO-381.4` `verification_command` → exit 0 (`WO-381.4 checks passed`)
- Legacy grep across `sample-app/` and `template-app/` (excluding `.pio`, `.pio-mcp-workspace`, `myenv`, `managed_components`) → 0 remaining hits.

### PlatformIO Build, Size & Test Matrix (Executed by PA via `pio-antigravity`)

| Project | Environment | Action | Result | RAM | Flash (raw / image vs slot) | Notes |
|---|---|---|---|---:|---|---|
| `sample-app` | `esp32dev` | `pio_build` | PASSED | 59948 B | 1482803 B (`1483200 / 1572864 B`, **94.3%**, 87.6 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `sample-app` | `esp32dev_all_on` (initial) | `pio_build` | FAILED (`checkprogsize`) | 67876 B | 1585155 B (**100.8%**, `12,291 B` over `1,572,864 B`) | At `INFO` (`CONFIG_LOG_MAXIMUM_LEVEL=3`); baseline pre-PR-381 was 98.9% / 16.2 KB free |
| `sample-app` | `esp32dev_all_on` (Arduino-only `-DCORE_DEBUG_LEVEL=2`) | `pio_build` | FAILED (`checkprogsize`) | — | 1584255 B (shaved only 900 B) | ESP-IDF `ESP_LOGI` reads `CONFIG_LOG_MAXIMUM_LEVEL` from `sdkconfig.defaults` |
| `sample-app` | `esp32dev_all_on` (final, `sdkconfig.defaults.esp32dev_all_on`) | `pio_build` | **PASSED** | 67876 B | 1550711 B (`1551120 / 1572864 B`, **98.6%**, 21.2 KB free) | `-34,444 B` vs `INFO`; exit 0 under `--fail-pct 100`; log `build-2026-12-25T16-30-20-151Z-d910ed72.log`; all `WITH_*` flags retained |
| `sample-app` | `esp32dev_all_off` | `pio_build` | PASSED | 59948 B | 1482847 B (`1483248 / 1572864 B`, **94.3%**, 87.5 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `sample-app` | `esp32s3nano` | `pio_build` | PASSED | 62332 B | 1498735 B (`1499136 / 4194304 B`, **35.7%**, 2632.0 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `sample-app` | `esp32s3nano_ble` | `pio_build` | PASSED | 65988 B | 1826127 B (`1826528 / 4194304 B`, **43.5%**, 2312.3 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `sample-app` | `native` | `pio_test` | PASSED | — | — | 0 tests ran (`test_weather` ignored per pre-existing config; log `test-2026-12-25T16-22-15-531Z-811f8bb0.log`, 162 B) |
| `template-app` | `esp32dev` | `pio_build` | PASSED | 58052 B | 1350107 B (`1350512 / 1572864 B`, **85.9%**, 217.1 KB free) | Reuses `../uidesign/ssd1322-256x64` |
| `template-app` | `esp32dev_all_on` | `pio_build` | PASSED | 66100 B | 1505963 B (`1506368 / 1572864 B`, **95.8%**, 64.9 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `template-app` | `esp32dev_all_off` | `pio_build` | PASSED | 58052 B | 1350107 B (`1350512 / 1572864 B`, **85.9%**, 217.1 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `template-app` | `esp32s3nano` | `pio_build` | PASSED | 60268 B | 1365767 B (`1366176 / 4194304 B`, **32.6%**, 2761.8 KB free) | `CORE_DEBUG_LEVEL=3` (INFO) |
| `template-app` | `native` | `pio_test` | N/A (pre-existing) | — | — | `TestDirNotExistsError` (`template-app/test` does not exist; `pio_build` on `native` fails on pre-existing `NativeU8G2DisplayType.h` → `U8g2lib.h` + `PreconditionEngine.hpp`) |
| `tmp/pathb-smoke` | `esp32dev` | `pio_build` | **PASSED** | 58052 B | 1350107 B | Byte-for-byte identical to `template-app` `esp32dev`; confirms CI Path B submodule `sed` compatibility |

### Notes & Decisions
- `sample-app` `esp32dev_all_on` is transparently documented above as `100.8%` at `INFO` vs `98.6%` (`21.2 KB` free) at `WARN`; default/production envs (`esp32dev`, `esp32dev_all_off`, `esp32s3nano`, `esp32s3nano_ble`) all remain at `CORE_DEBUG_LEVEL=3` / `INFO`.
- Did not touch files outside `sample-app/`, `template-app/`, gitignored `tmp/pathb-smoke/`, and Part II of this `WORKORDER.md`. Did not run `pa wo verify`, commits, or git branch commands.
