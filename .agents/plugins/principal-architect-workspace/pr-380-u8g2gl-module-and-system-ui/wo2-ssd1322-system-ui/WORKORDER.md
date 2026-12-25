---
schema_version: 1
wo_id: WO-380.2
pr_id: PR-380
title: Create uidesign/ssd1322-256x64/u8g2gl with all 8 contracted screens, samples,
  logo XBM, and committed generated/
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- uidesign/ssd1322-256x64/u8g2gl/
forbidden_files:
- modules/
- hardware/
- src/
- sample-app/
- template-app/
- platformio.ini
- test/
required_skills:
- embedded-systems
- framework-expert
verification_command: node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check uidesign/ssd1322-256x64/u8g2gl && python3 -c "import pathlib, json;
  root = pathlib.Path('uidesign/ssd1322-256x64/u8g2gl'); gen = root / 'generated';
  names = ['screen_sys_boot','screen_sys_configuring','screen_sys_wifi_wizard','screen_sys_ota','screen_sys_error','screen_sys_gate_helper','screen_sys_screensaver','screen_diagnostics'];
  assert all((root / 'screens' / f'{n}.xml').is_file() for n in names); assert all((gen
  / f'ui_{n}.cpp').is_file() for n in names); lib = json.loads((root / 'library.json').read_text());
  assert lib['name'] == 'U8G2GLUI' and 'f1882b87' in json.dumps(lib.get('dependencies',
  [])); hdrs = '\n'.join(p.read_text() for p in gen.glob('*.h*')); assert 'U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0,
  29, 8)' in hdrs; assert 'U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)' in hdrs; assert 'u8g2gl_set_binding_pool('
  in (gen / 'ui.cpp').read_text(); assert (root / 'assets' / 'cblabs_logo.xbm').is_file();
  samples = list((root / 'samples').glob('*.json')); assert len(samples) >= 8, f'expected
  >=8 samples, got {len(samples)}'"
max_attempts: 5
max_structural_failures: 2
spec_hash: 1b7310fd40405265f0c95667200c8e57f3961fd3c8ef9b13b1115fe5706ce891
completion:
  status: COMPLETED
  receipt_id: null
  commit_sha: 0ab8cfde5a000db3a3b2e45a6cc0f21f55fc1dc5
  files_modified:
  - uidesign/ssd1322-256x64/u8g2gl/
  verification_summary: "Exact verification_command exited 0 after PA rebuilt /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist (runtime-version.json 0.29.8): validate passed (0 errors, 0 warnings), generate --check passed (up to date for target 'ssd1322'), U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8) and U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7) present in generated/u8g2gl_generated_config.h, u8g2gl_set_binding_pool( present in generated/ui.cpp, all 8 screens and 9 samples verified. Escalation esc_e318f7cbca23 resolved. pa wo verify WO-380.2 remains blocked by pre-existing dirty/untracked .agents/plugins/principal-architect-workspace/ files."
---

# WO-380.2 — Create uidesign/ssd1322-256x64/u8g2gl with all 8 contracted screens, samples, logo XBM, and committed generated/

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.2` for `PR-380` (`prog-u8g2gl-display`).
Author the complete reference U8G2GL XML UI project at `uidesign/ssd1322-256x64/u8g2gl/` (`schema="0.7"`, target `ssd1322`, `256x64`, `library.json` name `U8G2GLUI`), containing all 8 contracted screens, `assets/cblabs_logo.xbm`, `samples/*.json`, and deterministic committed `generated/` output built with the local U8G2GL CLI (`/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `uidesign/ssd1322-256x64/u8g2gl/` only.
- **Forbidden:** Do NOT touch `modules/`, `hardware/`, `src/`, `sample-app/`, `template-app/`, `platformio.ini`, or `test/`.
- **Pin & Schema Compatibility:**
  - `schema="0.7"`, target `name="ssd1322"`, `<display setup="U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI" />`.
  - NO pin attributes (`cs`, `dc`, `reset`, `address`) or `<bus>` (`[D-22]`).
  - Generated output MUST contain `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)`, `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)`, and `u8g2gl_set_binding_pool(`.
- **Font / Unicode Safety:** Keep all static XML text pure ASCII (compatible with `U8G2_WITHOUT_UNICODE`). Use `u8g2_font_helvR08_tf` for `diag_wifi` (so runtime UTF-8 middle dot `\xC2\xB7` renders cleanly as a dot, not an 8px gap!).
- Reference docs (read as needed):
  - `/Users/mcneillm/Documents/Projects/U8G2GL/docs/reference/project-files.md`
  - `/Users/mcneillm/Documents/Projects/U8G2GL/docs/reference/elements/*.md`
  - `/Users/mcneillm/Documents/Projects/esp32-app-foundation/modules/U8G2Display/gfx/cblabs_logo.h`

## 3. Line-Item Instructions

1. **`library.json`:**
   - `"name": "U8G2GLUI"`, `"version": "0.1.0"`, `"description": "Generated U8G2GL system UI for 256x64 SSD1322 displays"`, `"license": "Apache-2.0"`, `"frameworks": "*"`, `"platforms": "*"`, canonical array `"dependencies": [{"name": "U8g2", "owner": "olikraus", "version": "^2.36.18"}, {"name": "u8g2gl", "version": "https://github.com/cblabs-org/u8g2gl.git#f1882b87"}]`, `"build": { "srcDir": "generated", "includeDir": "generated" }`.
2. **`u8g2gl.xml`:**
   - `<u8g2gl schema="0.7" name="ssd1322-system-ui" version="0.1.0">`
   - `<targets><target name="ssd1322"><display setup="U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI" /></target></targets>`
   - `<output dir="generated" />`
3. **`assets/cblabs_logo.xbm`:**
   - Valid XBM file converted byte-for-byte from `modules/U8G2Display/gfx/cblabs_logo.h` (`#define cblabs_logo_width 110`, `#define cblabs_logo_height 32`, `static unsigned char cblabs_logo_bits[] = { ... };`).
4. **`globals.xml`:**
   - `<fonts>`: `<builtin>` declarations for `u8g2_font_helvR08_tf`, `u8g2_font_helvR10_tr`, `u8g2_font_helvB10_tr`, `u8g2_font_helvB12_tr`.
   - `<images>`: `<xbm name="cblabs_logo" src="assets/cblabs_logo.xbm" />`.
   - `<styles>`: reusable clean styles (e.g. `title_large`, `title_medium`, `body_small`, `body_small_center`).
   - `<subjects>` (exact contracted names & capacities for `WO-380.3`!):
     - Boot: `sys_app_title` (`string`, `"ESP32 App Foundation"`, `max_len="48"`), `sys_boot_version` (`string`, `"v0.0.0"`, `max_len="32"`), `sys_boot_status` (`string`, `"Starting..."`, `max_len="64"`), `sys_boot_progress` (`int`, `0`), `sys_boot_loading` (`bool`, `false`).
     - Configuring: `sys_cfg_title` (`string`, `"Configuring..."`, `max_len="32"`), `sys_cfg_row_0` (`string`, `"Waiting..."`, `max_len="64"`), `sys_cfg_row_1` (`string`, `""`, `max_len="64"`), `sys_cfg_row_2` (`string`, `""`, `max_len="64"`), `sys_cfg_progress` (`int`, `0`), `sys_cfg_footer` (`string`, `""`, `max_len="48"`).
     - Wi-Fi Wizard: `sys_wifi_title` (`string`, `"Connect to WiFi:"`, `max_len="32"`), `sys_wifi_ssid` (`string`, `""`, `max_len="48"`), `sys_wifi_url` (`string`, `"visit: http://192.168.4.1"`, `max_len="48"`).
     - OTA: `sys_ota_title` (`string`, `"Firmware Update"`, `max_len="32"`), `sys_ota_progress` (`int`, `0`), `sys_ota_status` (`string`, `"Checking for updates..."`, `max_len="64"`).
     - Error: `sys_error_title` (`string`, `"ERROR"`, `max_len="32"`), `sys_error_message` (`string`, `""`, `max_len="128"`), `sys_error_code` (`string`, `""`, `max_len="32"`).
     - Gate Helper: `sys_gate_title` (`string`, `"Configuration"`, `max_len="48"`), `sys_gate_help` (`string`, `""`, `max_len="96"`), `sys_gate_url` (`string`, `""`, `max_len="48"`).
     - Screensaver: `sys_clock_time` (`time`), `sys_clock_x` (`int`, `96`), `sys_clock_y` (`int`, `24`), `sys_clock_size` (`int`, `2`).
     - Diagnostics: `diag_hostname` (`string`, `""`, `max_len="64"`), `diag_wifi` (`string`, `"WiFi: Not connected"`, `max_len="64"`), `diag_uptime` (`string`, `"Up: 0h 0m 0s"`, `max_len="32"`), `diag_heap` (`string`, `"Heap: 0KB  v0.0.0"`, `max_len="48"`).
5. **All 8 Screen XML Files under `screens/` (256×64 layout, zero clipping/overlap):**
   - `screen_sys_boot.xml` (`<screen name="sys_boot">`): persistent centered `sys_app_title` (`y=0`, `h=14`, `helvB12_tr`); splash elements hidden when `sys_boot_loading == true` (`cblabs_logo` centered at `x=73 y=18 w=110 h=32`, `sys_boot_version` centered at `y=52 h=11`); loading elements hidden when `sys_boot_loading == false` (`sys_boot_status` centered `y=22 h=12` `long_mode="dots"` or `"scroll"`, `u8g2gl_progress_bar` `x=16 y=38 w=224 h=14` bound to `sys_boot_progress`).
   - `screen_sys_configuring.xml` (`<screen name="sys_configuring">`): `sys_cfg_title` (`y=0 h=14` centered `helvB12_tr`), 3 rows `sys_cfg_row_0..2` (`x=4 y=15/25/35 w=248 h=10` `helvR08_tf`), compact `u8g2gl_progress_bar` (`x=16 y=46 w=224 h=6` bound to `sys_cfg_progress`), footer `sys_cfg_footer` (`x=4 y=53 w=248 h=10` centered `helvR08_tf`).
   - `screen_sys_wifi_wizard.xml` (`<screen name="sys_wifi_wizard">`): `sys_wifi_title` (`y=4 h=14` centered `helvR10_tr`), `sys_wifi_ssid` (`x=8 y=24 w=240 h=12` centered `helvR08_tf`, `long_mode="dots"`), `sys_wifi_url` (`x=8 y=40 w=240 h=12` centered `helvR08_tf`, `long_mode="dots"`).
   - `screen_sys_ota.xml` (`<screen name="sys_ota">`): `sys_ota_title` (`y=2 h=14` centered `helvR10_tr`), `u8g2gl_progress_bar` (`x=16 y=22 w=224 h=16` `show_percent_text="true"` `font="u8g2_font_helvR08_tf"` bound to `sys_ota_progress`), `sys_ota_status` (`x=8 y=44 w=240 h=12` centered `helvR08_tf`, `long_mode="dots"`).
   - `screen_sys_error.xml` (`<screen name="sys_error">`): `sys_error_title` (`y=2 h=14` centered `helvB10_tr`), `sys_error_message` (`x=8 y=22 w=240 h=18` centered `helvR08_tf`, `long_mode="scroll"`), `sys_error_code` (`x=8 y=46 w=240 h=12` centered `helvR08_tf`).
   - `screen_sys_gate_helper.xml` (`<screen name="sys_gate_helper">`): `sys_gate_title` (`y=2 h=14` centered `helvB10_tr`), `sys_gate_help` (`x=8 y=22 w=240 h=16` centered `helvR08_tf`, `long_mode="scroll"`), `sys_gate_url` (`x=8 y=44 w=240 h=12` centered `helvR08_tf`, `long_mode="dots"`).
   - `screen_sys_screensaver.xml` (`<screen name="sys_screensaver">`): 3 `<u8g2gl_clock>` instances sharing `bind_time="sys_clock_time"`, `bind_x="sys_clock_x"`, `bind_y="sys_clock_y"`, `format="hh_mm"`, `blink="true"`, sized explicitly to fit `"00:00"` cleanly without clipping: small (`u8g2_font_helvR08_tf`, `width="36" height="12"`, hidden when `sys_clock_size != 1`), medium (`u8g2_font_helvB10_tr`, `width="48" height="14"`, hidden when `sys_clock_size != 2`), large (`u8g2_font_helvB12_tr`, `width="56" height="16"`, hidden when `sys_clock_size != 3`). Verify with `cli.js validate` that `<bind_flag_if_not_eq>` works cleanly on `<u8g2gl_clock>` and note exact clock bounding widths/heights in `## Completion Report` so `WO-380.3` matches bounce clamping bounds!
   - `screen_diagnostics.xml` (`<screen name="diagnostics">`): mirrors legacy `DiagnosticsBoard` geometry — `diag_hostname` (`x=0 y=0 w=256 h=14`, `helvB12_tr`, centered, `clip`), `diag_wifi` (`x=4 y=16 w=248 h=11`, `helvR08_tf`, left, `clip`), `diag_uptime` (`x=4 y=30 w=248 h=11`, `helvR08_tf`, left, `clip`), `diag_heap` (`x=4 y=44 w=248 h=11`, `helvR08_tf`, left, `clip`).
   - Note: check for zero `u8g2gl validate` warnings (not just errors!) wherever practical.
6. **`samples/`:**
   - Add representative `"u8g2gl_samples": 1` JSON files covering all 8 screens (`boot.json`, `boot_loading.json`, `configuring.json`, `wifi_wizard.json`, `ota.json`, `error.json`, `gate_helper.json`, `screensaver.json`, `diagnostics.json`).
7. **Generate & verify determinism:**
   - Run:
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate uidesign/ssd1322-256x64/u8g2gl`
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate uidesign/ssd1322-256x64/u8g2gl --target ssd1322`
     - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check uidesign/ssd1322-256x64/u8g2gl`
   - Confirm generated headers contain `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)` and `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)`, and `generated/ui.cpp` calls `u8g2gl_set_binding_pool(`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `pa_wo_verify(wo_id="WO-380.2", path="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` after generation succeeds.
- Record receipt ID, commit SHA, exact generated subject/screen symbol list (for `WO-380.3`), and CLI validation output in `## Completion Report`.
- Do NOT touch or stage sibling untracked PA workspace directories.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (escalation `esc_e318f7cbca23` resolved after PA rebuilt `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist` to `runtime-version.json` `0.29.8`; all files under `uidesign/ssd1322-256x64/u8g2gl/` verified and left cleanly in place).
- **Files created (all under `allowed_files`):**
  - `uidesign/ssd1322-256x64/u8g2gl/library.json` (`name: "U8G2GLUI"`, `U8g2 ^2.36.18`, `https://github.com/cblabs-org/u8g2gl.git#f1882b87`, `build: { srcDir: "generated", includeDir: "generated" }`)
  - `uidesign/ssd1322-256x64/u8g2gl/u8g2gl.xml` (`schema="0.7"`, target `ssd1322`, `U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI`, no pins/`<bus>`)
  - `uidesign/ssd1322-256x64/u8g2gl/globals.xml` (4 builtin fonts, `cblabs_logo` XBM, 5 styles, 31 contracted subjects: 23 string + 6 int + 1 bool + 1 time)
  - `uidesign/ssd1322-256x64/u8g2gl/assets/cblabs_logo.xbm` (110x32, 448 bytes, verified byte-for-byte identical to `modules/U8G2Display/gfx/cblabs_logo.h` and `generated/ui_images.cpp`)
  - `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_boot.xml`, `screen_sys_configuring.xml`, `screen_sys_wifi_wizard.xml`, `screen_sys_ota.xml`, `screen_sys_error.xml`, `screen_sys_gate_helper.xml`, `screen_sys_screensaver.xml`, `screen_diagnostics.xml`
  - `uidesign/ssd1322-256x64/u8g2gl/samples/{boot,boot_loading,configuring,wifi_wizard,ota,error,gate_helper,screensaver,diagnostics}.json` (9 files, all `u8g2gl_samples: 1`, pure ASCII)
  - `uidesign/ssd1322-256x64/u8g2gl/generated/` (15 generated files from `u8g2gl 0.47.14` / runtime floor `0.29.8` for target `ssd1322`)
- **CLI Regeneration & Validation Output (post-rebuild):**
  - `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate uidesign/ssd1322-256x64/u8g2gl --target ssd1322` → exit `0`: `updated: u8g2gl_generated_config.h`; all other 14 generated files `unchanged` (30 objects, 0 draw-call elements, 42 total bindings, max 6 objects/screen on `sys_configuring`, max 4 bindings/obj on `clock_small`, 448 bytes bitmap flash, 3303 bytes derivable static RAM including 2048 B framebuffer + 1255 B string subject storage).
  - Exact `verification_command` → exit `0` (`VERIFICATION_COMMAND_EXIT=0`):
    - `validate`: `Validation passed: 0 errors, 0 warnings.`
    - `generate --check`: `Generated files in uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').`
    - Python assertions: all passed, including `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8);` (`generated/u8g2gl_generated_config.h:38`), `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7);` (`generated/u8g2gl_generated_config.h:27`), `u8g2gl_set_binding_pool(` (`generated/ui.cpp:25`), all 8 screen XMLs + `ui_screen_*.cpp`, `library.json` (`U8G2GLUI` + `f1882b87`), `assets/cblabs_logo.xbm`, and 9 `samples/*.json`.
- **Additional Checks Passed:**
  - `cblabs_logo` byte-for-byte parity across `cblabs_logo.h`, `cblabs_logo.xbm`, and `generated/ui_images.cpp` (448 bytes).
  - Pure ASCII verified across all `*.xml`, `*.json`, and `*.xbm` files.
  - All 9 sample JSON files parse cleanly with `u8g2gl_samples == 1` and valid `screens` paths.
- **Escalation Resolution (`esc_e318f7cbca23`):**
  - Previously, stale `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/data/runtime-version.json` (`0.29.7`) caused `u8g2gl_generated_config.h:38` to emit `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 7);`. After PA rebuilt `cli/dist`, regeneration updated only `u8g2gl_generated_config.h` to `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8);` and `#error "... runtime 0.29.8 or newer ..."`.
- **`pa wo verify WO-380.2` Output:**
  - First run (before escalation): exited `1` — `Error: Scope hygiene check failed for WO-380.2; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-144-ci-workflows/PROJECT.md, ..., .agents/plugins/principal-architect-workspace/pr-381-u8g2gl-cutover-and-retire-legacy/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-382-u8g2gl-input-docs-and-cleanup/PROJECT.md, .agents/plugins/principal-architect-workspace/programme-u8g2gl-display/PROGRAM.md` (63 pre-existing modified/untracked PA workspace files; untouched).
  - Post-rebuild run (while `WORKORDER.md` had `status: ESCALATED_TO_PA`): exited `1` — `Error: Work Order 'WO-380.2' not found in /Users/mcneillm/Documents/Projects/esp32-app-foundation/.agents/plugins/principal-architect-workspace` (receipt/commit remains blocked solely by the pre-existing dirty/untracked PA workspace files once PA transitions/verifies cleanly).
- **Generated Symbols & Bounds (for `WO-380.3`):**
  - Display contract: `U8G2GL_TARGET_WIDTH 256`, `U8G2GL_TARGET_HEIGHT 64`, `U8G2GL_TARGET_ROTATION U8G2_R0`, `U8G2GL_TARGET_SETUP "U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI"`, `ui_display_matches(U8G2&)`.
  - Top-level lifecycle: `ui_init()`, `ui_subjects_init()`, `ui_styles_init()`.
  - Screens (`u8g2gl_screen` + `_init/_activate/_deactivate/_tick/_render`): `ui_screen_diagnostics`, `ui_screen_sys_boot`, `ui_screen_sys_configuring`, `ui_screen_sys_error`, `ui_screen_sys_gate_helper`, `ui_screen_sys_ota`, `ui_screen_sys_screensaver`, `ui_screen_sys_wifi_wizard`.
  - Clock bounding boxes (`screen_sys_screensaver.xml`, `format="hh_mm"`, `blink="true"`, `align="center"`, `valign="center"`, `bind_time="sys_clock_time"`, `bind_x="sys_clock_x"`, `bind_y="sys_clock_y"`):
    - `clock_small` (`ui_sys_screensaver_clock_small`, `sys_clock_size == 1`): `u8g2_font_helvR08_tf`, `width=36`, `height=12` (font `asc=8 desc=-2`, `h=10`).
    - `clock_medium` (`ui_sys_screensaver_clock_medium`, `sys_clock_size == 2`): `u8g2_font_helvB10_tr`, `width=48`, `height=14` (font `asc=11 desc=-3`, `h=14`).
    - `clock_large` (`ui_sys_screensaver_clock_large`, `sys_clock_size == 3`): `u8g2_font_helvB12_tr`, `width=56`, `height=16` (font `asc=12 desc=-4/-3`, `h=15..16`).
  - Subject setters (`ui_set_<name>(...)`, subject vars `ui_subject_<name>`):
    - Boot: `sys_app_title` (`string<48>`), `sys_boot_version` (`string<32>`), `sys_boot_status` (`string<64>`), `sys_boot_progress` (`int`), `sys_boot_loading` (`bool`).
    - Configuring: `sys_cfg_title` (`string<32>`), `sys_cfg_row_0` (`string<64>`), `sys_cfg_row_1` (`string<64>`), `sys_cfg_row_2` (`string<64>`), `sys_cfg_progress` (`int`), `sys_cfg_footer` (`string<48>`).
    - Wi-Fi Wizard: `sys_wifi_title` (`string<32>`), `sys_wifi_ssid` (`string<48>`), `sys_wifi_url` (`string<48>`).
    - OTA: `sys_ota_title` (`string<32>`), `sys_ota_progress` (`int`), `sys_ota_status` (`string<64>`).
    - Error: `sys_error_title` (`string<32>`), `sys_error_message` (`string<128>`), `sys_error_code` (`string<32>`).
    - Gate Helper: `sys_gate_title` (`string<48>`), `sys_gate_help` (`string<96>`), `sys_gate_url` (`string<48>`).
    - Screensaver: `sys_clock_time` (`time`, `uint32_t`), `sys_clock_x` (`int`), `sys_clock_y` (`int`), `sys_clock_size` (`int`).
    - Diagnostics: `diag_hostname` (`string<64>`), `diag_wifi` (`string<64>`), `diag_uptime` (`string<32>`), `diag_heap` (`string<48>`).
  - Named object handles: `ui_diagnostics_{diag_hostname,diag_wifi,diag_uptime,diag_heap}`, `ui_sys_boot_{app_title,boot_logo,boot_version,boot_status,boot_progress}`, `ui_sys_configuring_{cfg_title,cfg_row_0,cfg_row_1,cfg_row_2,cfg_progress,cfg_footer}`, `ui_sys_error_{error_title,error_message,error_code}`, `ui_sys_gate_helper_{gate_title,gate_help,gate_url}`, `ui_sys_ota_{ota_title,ota_progress,ota_status}`, `ui_sys_screensaver_{clock_small,clock_medium,clock_large}`, `ui_sys_wifi_wizard_{wifi_title,wifi_ssid,wifi_url}`.
  - Styles/Fonts/Images: `ui_style_{title_large,title_medium,subtitle_medium,body_small,body_small_center}`, `ui_font_{u8g2_font_helvR08_tf,u8g2_font_helvR10_tr,u8g2_font_helvB10_tr,u8g2_font_helvB12_tr}`, `ui_image_cblabs_logo[]`.
