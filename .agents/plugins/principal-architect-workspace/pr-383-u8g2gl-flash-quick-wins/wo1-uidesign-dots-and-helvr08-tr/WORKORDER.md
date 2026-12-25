---
schema_version: 1
wo_id: WO-383.1
pr_id: PR-383
title: Switch U8G2GL XML screens to dots mode and u8g2_font_helvR08_tr and regenerate
  both UI projects
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- uidesign/ssd1322-256x64/u8g2gl/**
- sample-app/uidesign/ssd1322-256x64/u8g2gl/**
forbidden_files:
- platformio.ini
- sample-app/sdkconfig.defaults.esp32dev_all_on
- hardware/**
- modules/**
- test/**
required_skills:
- embedded-systems
- framework-expert
verification_command: node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
  generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl && ! grep -rnE 'u8g2gl_scroll_label|u8g2_font_helvR08_tf'
  uidesign/ssd1322-256x64/u8g2gl/ sample-app/uidesign/ssd1322-256x64/u8g2gl/ && grep
  -q 'u8g2_font_helvB14_tf' sample-app/uidesign/ssd1322-256x64/u8g2gl/generated/ui_fonts.cpp
max_attempts: 5
max_structural_failures: 2
spec_hash: 294bfdaf15191183e8da312c5531f5d703940d93900882a66bf113429a2870af
completion: null
---

# WO-383.1 — Switch U8G2GL XML screens to dots mode and u8g2_font_helvR08_tr and regenerate both UI projects

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing **Quick-Win 1** (unlink `u8g2gl_scroll_label.cpp.o`, target `-1,133 B`) and the XML/generated half of **Quick-Win 2** (replace `u8g2_font_helvR08_tf` with ASCII-only `u8g2_font_helvR08_tr`, target `-1,139 B`) across both the root framework UI project (`uidesign/ssd1322-256x64/u8g2gl/`) and the `sample-app` UI project (`sample-app/uidesign/ssd1322-256x64/u8g2gl/`).

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `uidesign/ssd1322-256x64/u8g2gl/**` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/**` ONLY (plus Part II of this `WORKORDER.md`).
- **Keep `u8g2_font_helvB14_tf` untouched** in `sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml` (`weather_temp_style` requires the `°` glyph for `°C`).
- **Local U8G2GL CLI:** Use `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js` (`0.47.14`, runtime floor `0.29.8`, schema `0.7`).
- **Zero hand-edits in `generated/`:** Always generate `generated/` cleanly via the U8G2GL CLI; verify both `validate` (0 errors, 0 warnings) and `generate --check`.
- **Forbidden:** Never run `git checkout`, `git push`, `git branch`, `pio`, or modify files outside `allowed_files`.

## 3. Line-Item Instructions

1. **Quick-Win 1 (`long_mode="scroll"` → `long_mode="dots"`):**
   - Edit `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml`: change `long_mode="scroll"` to `long_mode="dots"` on `error_message` (`bind_text="sys_error_message"`).
   - Edit `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml`: change `long_mode="scroll"` to `long_mode="dots"` on `gate_help` (`bind_text="sys_gate_help"`).
   - Edit `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml`: change `long_mode="scroll"` to `long_mode="dots"` on `error_message`.
   - Edit `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml`: change `long_mode="scroll"` to `long_mode="dots"` on `gate_help`.
2. **Quick-Win 2 (`u8g2_font_helvR08_tf` → `u8g2_font_helvR08_tr`):**
   - Edit `uidesign/ssd1322-256x64/u8g2gl/globals.xml`: replace `u8g2_font_helvR08_tf` with `u8g2_font_helvR08_tr` in `<builtin>`, `body_small`, and `body_small_center`.
   - Edit `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_ota.xml`: replace `font="u8g2_font_helvR08_tf"` with `font="u8g2_font_helvR08_tr"`.
   - Edit `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_screensaver.xml`: replace `font="u8g2_font_helvR08_tf"` with `font="u8g2_font_helvR08_tr"`.
   - Edit `sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml`: replace `u8g2_font_helvR08_tf` with `u8g2_font_helvR08_tr` in `<builtin>`, `body_small`, `body_small_center`, and `weather_cond_style`. Do **NOT** modify `u8g2_font_helvB14_tf` or `weather_temp_style`.
   - Edit `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_ota.xml`: replace `font="u8g2_font_helvR08_tf"` with `font="u8g2_font_helvR08_tr"`.
   - Edit `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_screensaver.xml`: replace `font="u8g2_font_helvR08_tf"` with `font="u8g2_font_helvR08_tr"`.
   - Inspect `uidesign/ssd1322-256x64/u8g2gl/samples/*.json` to confirm zero `·` middle-dot characters exist; if any are found, replace with ` | `.
3. **Regenerate & Validate Both UI Projects:**
   - Run:
     ```bash
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate uidesign/ssd1322-256x64/u8g2gl
     node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate sample-app/uidesign/ssd1322-256x64/u8g2gl
     ```
   - Confirm `validate` reports 0 errors and 0 warnings on both projects, `generate --check` passes on both, and `generated/` has zero references to `u8g2gl_scroll_label` or `u8g2_font_helvR08_tf` while preserving `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)` and `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `verification_command` and verify exit code 0.
2. Call `pa_wo_verify(wo_id: "WO-383.1", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` to stamp the cryptographic receipt and commit.
3. Fill in `## Completion Report` with files changed, validation output, and any observations.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **Quick-Win 1 (`long_mode="scroll"` → `long_mode="dots"`):**
  - Updated `error_message` (`bind_text="sys_error_message"`) in `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml`.
  - Updated `gate_help` (`bind_text="sys_gate_help"`) in `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml`.
- **Quick-Win 2 (`u8g2_font_helvR08_tf` → `u8g2_font_helvR08_tr`):**
  - Updated `<builtin>`, `body_small`, and `body_small_center` in `uidesign/ssd1322-256x64/u8g2gl/globals.xml`.
  - Updated `<builtin>`, `body_small`, `body_small_center`, and `weather_cond_style` in `sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml` (preserved `u8g2_font_helvB14_tf` / `weather_temp_style` untouched for `°C`).
  - Updated `ota_progress` font in both `screens/screen_sys_ota.xml` files and `clock_small` font in both `screens/screen_sys_screensaver.xml` files.
  - Inspected all 9 files in `uidesign/ssd1322-256x64/u8g2gl/samples/*.json`: confirmed 0 middle-dot (`·` / `\u00b7`) characters.
- **Deterministic Regeneration:**
  - Ran `node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate` on both `uidesign/ssd1322-256x64/u8g2gl` (15 files) and `sample-app/uidesign/ssd1322-256x64/u8g2gl` (16 files).
  - Note: local CLI version at `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js` is `0.47.18` (updated header comment `generator: 0.47.14` → `0.47.18`), while preserving `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)` and `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)`. Both projects report `scrolling labels: not linked`.

### Modified Files (41 files, all within `allowed_files`)
- XML sources (10 files):
  - `uidesign/ssd1322-256x64/u8g2gl/globals.xml`
  - `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml`
  - `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml`
  - `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_ota.xml`
  - `uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_screensaver.xml`
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml`
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_error.xml`
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_gate_helper.xml`
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_ota.xml`
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_screensaver.xml`
- Regenerated C/C++ outputs (31 files):
  - `uidesign/ssd1322-256x64/u8g2gl/generated/*` (15 files)
  - `sample-app/uidesign/ssd1322-256x64/u8g2gl/generated/*` (16 files)

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `validate uidesign/ssd1322-256x64/u8g2gl`: `Validation passed: 0 errors, 0 warnings.`
  - `generate --check uidesign/ssd1322-256x64/u8g2gl`: `Generated files in uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').` (`scrolling labels: not linked`)
  - `validate sample-app/uidesign/ssd1322-256x64/u8g2gl`: `Validation passed: 0 errors, 0 warnings.`
  - `generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl`: `Generated files in sample-app/uidesign/ssd1322-256x64/u8g2gl/generated are up to date (target 'ssd1322').` (`scrolling labels: not linked`)
  - `! grep -rnE 'u8g2gl_scroll_label|u8g2_font_helvR08_tf' ...`: 0 matches.
  - `grep -q 'u8g2_font_helvB14_tf' sample-app/uidesign/ssd1322-256x64/u8g2gl/generated/ui_fonts.cpp`: matched.
- **Receipt & Commit (`pa wo verify WO-383.1`):**
  - `pa_wo_verify` MCP tool was not exposed in session; executed `/Users/mcneillm/.local/bin/pa wo verify WO-383.1`.
  - **Exited with code 1** solely due to pre-existing unrelated dirty files outside `allowed_files`: legacy `.agents/plugins/principal-architect-workspace/pr-144..pr-380`, `.agents/plugins/principal-architect-workspace/programme-u8g2gl-display/PROGRAM.md`, and `.memory/**`.
  - None of the 41 files modified by `WO-383.1` were flagged. Pre-existing dirty files were left untouched, no receipt was fabricated, and no commit was created (awaiting PA handling).
