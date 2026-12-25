---
schema_version: 1
wo_id: WO-383.1
pr_id: PR-383
title: Switch U8G2GL XML screens to dots mode and u8g2_font_helvR08_tr and regenerate
  both UI projects
complexity: standard
depends_on: []
status: PENDING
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

_Pending execution._
