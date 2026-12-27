---
schema_version: 1
wo_id: WO-384.2
pr_id: PR-384
title: Fix XML vertical glyph-box clipping, diagnostics dots mode, and render harness
  geometry
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- uidesign/ssd1322-256x64/u8g2gl/**
- sample-app/uidesign/ssd1322-256x64/u8g2gl/**
- test/render/main.cpp
- test/render/shim/WiFi.h
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl && for f in uidesign/ssd1322-256x64/u8g2gl/screens/*.xml;
  do diff -u "$f" "sample-app/$f" || exit 1; done
max_attempts: 5
max_structural_failures: 2
spec_hash: 4906df7e3aa54149fa2d6de7cca02902b0ed7c73f5ba8f7034e9e0ebd4d3b902
completion: null
---

# WO-384.2 — Fix XML vertical glyph-box clipping, diagnostics dots mode, and render harness geometry

## 1. Role & Objective

Eliminate vertical ascender/descender clipping across all U8G2GL XML screens in both the root framework UI (`uidesign/ssd1322-256x64/u8g2gl/`) and `sample-app` (`sample-app/uidesign/ssd1322-256x64/u8g2gl/`) under `setFontRefHeightAll()`, switch `screen_diagnostics.xml` from `long_mode="clip"` to `long_mode="dots"`, deterministically regenerate both `generated/` trees, and update `test/render/main.cpp` + `test/render/shim/WiFi.h` to match the updated diagnostics coordinates and zero-heap octet `IPAddress` indexing.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY `uidesign/ssd1322-256x64/u8g2gl/**`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/**`, `test/render/main.cpp`, and `test/render/shim/WiFi.h`.
- **Forbidden:** Do NOT edit `modules/U8G2GLDisplay/` (handled in WO-384.3) or `sample-app/src/` (handled in WO-384.4). Do NOT use `long_mode="scroll"` anywhere (`u8g2gl_scroll_label.cpp.o` must remain unlinked = `0 B`!). Do NOT add `u8g2_font_helvR08_tf` (`0 B` invariant).
- **Parity rule:** All 8 shared XML screen files under `uidesign/ssd1322-256x64/u8g2gl/screens/` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/` MUST be byte-for-byte identical.
- **Minimum font heights under `setFontRefHeightAll()`:**
  - `u8g2_font_helvB12_tr` (`title_large`, `clock_large`): `>= 17 px`
  - `u8g2_font_helvB10_tr` (`title_medium`, `clock_medium`) / `u8g2_font_helvR10_tr` (`subtitle_medium`): `>= 15 px`
  - `u8g2_font_helvR08_tr` (`body_small`, `body_small_center`, `clock_small`, `weather_cond_style`): `>= 11 px`
  - `u8g2_font_helvB14_tf` (`weather_temp_style`): `>= 23 px`
- Every visible widget MUST satisfy `y + height <= 64` with zero vertical overlap between sibling visible elements.

## 3. Line-Item Instructions

1. **Update all 8 shared XML screens in BOTH `uidesign/ssd1322-256x64/u8g2gl/screens/` AND `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/`:**
   - `screen_sys_boot.xml`:
     - `app_title`: `x="0" y="0" width="256" height="17"` (was `14`; fits `helvB12_tr` `17 px`, zero overlap with `boot_logo` at `y="18"` and `boot_status` at `y="22"`).
     - Keep `boot_logo` (`y="18" h="32"`), `boot_version` (`y="52" h="11"`), `boot_status` (`y="22" h="12"`), `boot_progress` (`y="38" h="14"`).
   - `screen_sys_configuring.xml`:
     - `cfg_title`: change `style="title_large"` → `style="title_medium"` (`helvB10_tr`, `15 px`), `x="0" y="0" width="256" height="15"` (`0..14`).
     - `cfg_row_0`: `x="4" y="15" width="248" height="11"` (`15..25`).
     - `cfg_row_1`: `x="4" y="26" width="248" height="11"` (`26..36`).
     - `cfg_row_2`: `x="4" y="37" width="248" height="11"` (`37..47`).
     - `cfg_progress`: `x="16" y="48" width="224" height="4"` (`48..51`).
     - `cfg_footer`: `x="4" y="53" width="248" height="11"` (`53..63`, `53 + 11 = 64 <= 64`, 1 px gap below progress bar!).
   - `screen_sys_wifi_wizard.xml`:
     - `wifi_title`: `x="0" y="4" width="256" height="15"` (was `14`; `4..18`, `wifi_ssid` at `y="24"`).
   - `screen_sys_ota.xml`:
     - `ota_title`: `x="0" y="2" width="256" height="15"` (was `14`; `2..16`, `ota_progress` at `y="22"`).
   - `screen_sys_error.xml`:
     - `error_title`: `x="0" y="2" width="256" height="15"` (was `14`; `2..16`, `error_message` at `y="22"`).
   - `screen_sys_gate_helper.xml`:
     - `gate_title`: `x="0" y="2" width="256" height="15"` (was `14`; `2..16`, `gate_help` at `y="22"`).
   - `screen_sys_screensaver.xml`:
     - `clock_small`: `width="36" height="12"` (unchanged, `12 >= 11`).
     - `clock_medium`: `width="48" height="15"` (was `14`; matches `helvB10_tr` `15 px`).
     - `clock_large`: `width="56" height="17"` (was `16`; matches `helvB12_tr` `17 px`).
   - `screen_diagnostics.xml`:
     - `diag_hostname`: `x="0" y="0" width="256" height="17" style="title_large" long_mode="dots"` (`0..16`).
     - `diag_wifi`: `x="4" y="19" width="248" height="11" style="body_small" long_mode="dots"` (`19..29`).
     - `diag_uptime`: `x="4" y="33" width="248" height="11" style="body_small" long_mode="dots"` (`33..43`).
     - `diag_heap`: `x="4" y="47" width="248" height="11" style="body_small" long_mode="dots"` (`47..57`).

2. **Update `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_weather.xml`:**
   - `weather_icon`: keep `x="71" y="16" width="32" height="32"`.
   - `weather_temp`: `x="113" y="13" width="120" height="23"` (was `y="15" height="20"`; fits `helvB14_tf` `23 px`, occupies `13..35`).
   - `weather_condition`: `x="113" y="38" width="120" height="12"` (was `y="37"`; 2 px gap below `weather_temp`, occupies `38..49`).

3. **Regenerate both UI projects deterministically:**
   - Run:
     ```bash
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate uidesign/ssd1322-256x64/u8g2gl
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate uidesign/ssd1322-256x64/u8g2gl
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate sample-app/uidesign/ssd1322-256x64/u8g2gl
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate sample-app/uidesign/ssd1322-256x64/u8g2gl
     ```
   - Confirm 0 errors, 0 warnings on both `validate` calls, and confirm `generate --check` passes on both.

4. **Update `test/render/main.cpp` and `test/render/shim/WiFi.h`:**
   - In `test/render/main.cpp` `verifyAsciiPipeSeparator()`: update the comment and `kDiagWifiY0 = 19; kDiagWifiY1 = 30;` to match `screen_diagnostics.xml` (`y="19" height="11"`).
   - In `test/render/shim/WiFi.h`: add `uint8_t operator[](int index) const` on `IPAddress` that parses up to 4 dotted-quad octets from `_text` (returning `0` if out of range or malformed) so `DiagnosticsScreen.cpp`'s zero-heap octet formatting (`ip[0]..ip[3]`) compiles and renders exact IP addresses in the host render harness too. Include `<cstdint>` and `<cstdio>` as needed.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` and verify exit code `0`.
2. Also verify `test/render/` compiles and passes (`16/16` PBM frames) if `tmp/render-build` exists (or configure & run `cmake -S test/render -B tmp/render-build -DU8G2_SOURCE_DIR="$PWD/.pio/libdeps/native/U8g2" -DU8G2GL_SOURCE_DIR="$PWD/.pio/libdeps/native/u8g2gl" && cmake --build tmp/render-build --target verify_all`).
3. Stage and commit ONLY files in `allowed_files`.
4. Run `pa_wo_verify(wo_id: "WO-384.2", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and complete Part II of `WORKORDER.md`.
5. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **8 shared XML screens updated byte-for-byte in BOTH `uidesign/ssd1322-256x64/u8g2gl/screens/` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/`:**
  - `screen_sys_boot.xml`: `app_title` `height="14"` → `height="17"` (`helvB12_tr`).
  - `screen_sys_configuring.xml`: `cfg_title` `style="title_medium"` + `height="15"`, `cfg_row_0/1/2` `y=15/26/37 height="11"`, `cfg_progress` `y="48" height="4"`, `cfg_footer` `y="53" height="11"` (`53 + 11 = 64`).
  - `screen_sys_wifi_wizard.xml`: `wifi_title` `height="14"` → `height="15"`.
  - `screen_sys_ota.xml`: `ota_title` `height="14"` → `height="15"`.
  - `screen_sys_error.xml`: `error_title` `height="14"` → `height="15"`.
  - `screen_sys_gate_helper.xml`: `gate_title` `height="14"` → `height="15"`.
  - `screen_sys_screensaver.xml`: `clock_medium` `height="14"` → `height="15"`, `clock_large` `height="16"` → `height="17"`.
  - `screen_diagnostics.xml`: `diag_hostname` `height="17"`, `diag_wifi` `y="19" height="11"`, `diag_uptime` `y="33" height="11"`, `diag_heap` `y="47" height="11"`, and all 4 labels switched from `long_mode="clip"` → `long_mode="dots"`.
- **`sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_weather.xml`:**
  - `weather_temp`: `y="13" height="23"` (`helvB14_tf`); `weather_condition`: `y="38" height="12"` (2 px gap).
- **Deterministic UI regeneration (`u8g2gl` CLI `0.47.23`):**
  - Regenerated all 15 files in `uidesign/ssd1322-256x64/u8g2gl/generated/` and all 16 files in `sample-app/uidesign/ssd1322-256x64/u8g2gl/generated/`.
  - Confirmed `scrolling labels: not linked` on both projects and 0 references to `long_mode="scroll"` or `u8g2_font_helvR08_tf`.
- **Render harness & shim:**
  - `test/render/main.cpp`: updated `verifyAsciiPipeSeparator()` to `kDiagWifiY0 = 19`, `kDiagWifiY1 = 30`.
  - `test/render/shim/WiFi.h`: included `<cstdint>` and `<cstdio>` and implemented `IPAddress::operator[](int index) const` parsing 4 dotted-quad octets (`[0..255]`, returning `0` if out of range or malformed).

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `validate uidesign/ssd1322-256x64/u8g2gl`: `Validation passed: 0 errors, 0 warnings.`
  - `generate --check uidesign/ssd1322-256x64/u8g2gl`: `Generated files in uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').`
  - `validate sample-app/uidesign/ssd1322-256x64/u8g2gl`: `Validation passed: 0 errors, 0 warnings.`
  - `generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl`: `Generated files in sample-app/uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').`
  - Byte-for-byte `diff -u` across all 8 shared XML screens: 0 diffs.
- **Host render harness (`cmake -S test/render -B tmp/render-build ... && cmake --build tmp/render-build --target verify_all`):** **PASSED (exit code 0)**
  - `Render verification PASSED (16 frames, all deterministic and non-blank).`
  - `[sep] diagnostics_connected ASCII '|' glyph=present sep_x=[61,64) sep_lit=10 pipe_added_px=10`
- **Commit (allowed files):** `a8fc6569d53e9564eb8c0370a53a80da5a81454b` (`fix(uidesign,render): fix XML glyph-box clipping, diagnostics dots mode, and render harness geometry`, `PA-WorkOrder: WO-384.2`; strictly the 50 `allowed_files`).
- **`pa wo verify WO-384.2 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`:**
  - Exited with code 1 solely due to pre-existing unrelated dirty/untracked legacy PA workspace files and `.memory/**` outside `allowed_files`.
  - None of the 50 `WO-384.2` files were flagged; unrelated dirty files were left untouched.
