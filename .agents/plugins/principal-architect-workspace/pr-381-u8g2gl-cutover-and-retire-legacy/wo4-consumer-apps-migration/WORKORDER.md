---
schema_version: 1
wo_id: WO-381.4
pr_id: PR-381
title: Migrate sample-app (declarative screen_weather.xml + WeatherScreenController)
  and template-app (Path B safe) to WITH_DISPLAY_U8G2GL
complexity: architect
depends_on:
- WO-381.3
status: PENDING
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
completion: null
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

_Pending execution._
