---
schema_version: 1
wo_id: WO-383.4
pr_id: PR-383
title: Sync U8G2GLDisplay README, ADR, framework-expert skill, and CHANGELOG with
  measured PR-383 flash savings
complexity: standard
depends_on:
- WO-383.3
status: PENDING
allowed_files:
- modules/U8G2GLDisplay/README.md
- docs/developer/adr/adr-u8g2gl-display-integration.md
- .agents/skills/framework-expert/systems/display/u8g2gl-display.md
- CHANGELOG.md
forbidden_files:
- modules/U8G2GLDisplay/U8G2GLDisplay.hpp
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- modules/U8G2GLDisplay/screens/**
- uidesign/**
- sample-app/**
- test/**
- platformio.ini
required_skills:
- framework-expert
verification_command: test -s tmp/pr-383-measurements.md && python3 scripts/doc_lint.py
  && python3 scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest
  scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: 46227ca98b2ebec887b90abd31bf3b959cc32223323ecd610177b134b0c6ec45
completion: null
---

# WO-383.4 — Sync U8G2GLDisplay README, ADR, framework-expert skill, and CHANGELOG with measured PR-383 flash savings

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) synchronizing the four contracted documentation artifacts with the **exact measured post-optimization Flash/RAM footprint** and behavioral details from `PR-383` (`WO-383.1`..`WO-383.3`).

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY:
  - `modules/U8G2GLDisplay/README.md`
  - `docs/developer/adr/adr-u8g2gl-display-integration.md`
  - `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`
  - `CHANGELOG.md`
  (plus Part II of this `WORKORDER.md`).
- **Source of Truth for Measurements:** Read `tmp/pr-383-measurements.md` (written by Tier 2 PA after building all 6 targets and verifying `firmware.map`) and copy the exact measured byte/percentage/RAM values verbatim. Never invent or estimate numbers.
- **Unit Consistency:** Always distinguish binary `KiB` (`÷ 1024`) from decimal `KB` (`÷ 1000`) consistently across all four files.
- **Doc Lint & C++ Sample Gate:** `python3 scripts/doc_lint.py`, `python3 scripts/check_doc_cpp_samples.py`, and `/usr/local/bin/python3 -m pytest scripts/tests/` must all pass cleanly.
- **Forbidden:** Never run `git checkout`, `git push`, `git branch`, `pio`, or modify files outside `allowed_files`.

## 3. Line-Item Instructions

1. **Read `tmp/pr-383-measurements.md`** to obtain the exact verified Flash bytes, `%`, RAM bytes, delta vs `PR-381`/`PR-382` U8G2GL baseline, delta vs Dec 20–23 legacy `U8G2Display` baseline, free headroom on `root esp32dev_ota`, and `firmware.map` proof (`0 B` `u8g2gl_scroll_label.cpp.o`, `0 B` `u8g2_font_helvR08_tf`).
2. **`modules/U8G2GLDisplay/README.md`:**
   - Update the `Measured Flash & RAM Deltas` section & table with the post-`PR-383` measurements (keeping legacy Dec 20–23 baseline and `PR-383` optimized numbers + deltas clearly presented, and noting the `PR-383` quick-win reclamation: `long_mode="dots"` unlinking `u8g2gl_scroll_label.cpp.o`, `u8g2_font_helvR08_tr` + ASCII `" | "` separator, and zero-heap fixed `std::array`/`char[32]` snapshot & control-queue buffers).
   - Update the subject table descriptions for `sys_error_message` and `sys_gate_help` (lines 173 & 176): change `"scrolling message body"` / `"scrolling help text"` to reflect `long_mode="dots"` ellipsis truncation (`"Error: message body (dots truncation)"` / `"Gate Helper: help text (dots truncation)"`).
   - Note the bounded zero-heap snapshot/control arrays (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`) where appropriate.
3. **`docs/developer/adr/adr-u8g2gl-display-integration.md`:**
   - Document the `PR-383` flash optimization pass (`long_mode="dots"` eliminating `u8g2gl_scroll_label`, `u8g2_font_helvR08_tr` + ASCII `" | "` diagnostics separator while preserving `u8g2_font_helvB14_tf` for `°C` in `sample-app`, and fixed zero-heap snapshot/control arrays in `U8G2GLDisplayModule`).
   - Update the Consequences & Measured Footprint table with exact post-`PR-383` bytes, percentages, RAM, deltas vs legacy and vs `PR-381`, and updated `esp32dev_ota` free headroom.
   - Remove the now-completed `entry.isActive` (`!_screensaver.isActive()`) bullet from `Follow-Ups & Gates` (since `WO-383.3` implemented it), and narrow the `"Add unit tests covering display HTTP route handlers"` bullet to note that `/api/display/status`, `/api/display/boards`, and `/api/display/show` are now unit-tested (remaining POST routes `/flip`, `/sleep`, `/interval`, `/clockFontSize` can follow).
4. **`.agents/skills/framework-expert/systems/display/u8g2gl-display.md`:**
   - Update the `Flash Footprint vs Legacy U8G2Display` section and table with exact post-`PR-383` measured numbers and note the 3 optimizations (`dots` mode / zero `scroll_label`, `u8g2_font_helvR08_tr` + ASCII `" | "` separator, fixed zero-heap snapshot/control arrays).
5. **`CHANGELOG.md`:**
   - Under `## [Unreleased]` → `### Performance`: add a concise `PR-383` U8G2GL flash optimization entry reporting the exact bytes reclaimed per target (vs `PR-381`/`PR-382`), the updated post-`PR-383` totals and delta vs legacy `U8G2Display`, `0 B` verification for `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf`, and the 3 optimizations (`dots` mode, `u8g2_font_helvR08_tr` + `" | "` separator, fixed zero-heap snapshot/control arrays).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `verification_command` and verify exit code 0.
2. Call `pa_wo_verify(wo_id: "WO-383.4", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` to stamp the cryptographic receipt and commit.
3. Fill in `## Completion Report` with files changed, verified doc lint/pytest outputs, and confirmation that every figure matches `tmp/pr-383-measurements.md`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

_Pending execution._
