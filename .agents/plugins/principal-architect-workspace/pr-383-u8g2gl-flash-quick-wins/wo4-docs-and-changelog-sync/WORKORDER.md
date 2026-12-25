---
schema_version: 1
wo_id: WO-383.4
pr_id: PR-383
title: Sync U8G2GLDisplay README, ADR, framework-expert skill, and CHANGELOG with
  measured PR-383 flash savings
complexity: standard
depends_on:
- WO-383.3
status: COMPLETED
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
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  && /usr/local/bin/python3 -m pytest scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: be7363530198a1693d4ef2d74951a18ecc8fae98bed54d66c2f9df2fd28e9dad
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
- **Source of Truth for Measurements:** Use the exact verified PA 6-Target Measurement Gate table embedded below (and recorded verbatim in `.agents/plugins/principal-architect-workspace/pr-383-u8g2gl-flash-quick-wins/PROJECT.md` Section 4). Never invent or estimate numbers.
- **Unit Consistency:** Always distinguish binary `KiB` (`÷ 1024`) from decimal `KB` (`÷ 1000`) consistently across all four files.
- **Doc Lint & C++ Sample Gate:** `python3 scripts/doc_lint.py`, `python3 scripts/check_doc_cpp_samples.py`, and `/usr/local/bin/python3 -m pytest scripts/tests/` must all pass cleanly.
- **Forbidden:** Never run `git checkout`, `git push`, `git branch`, `pio`, or modify files outside `allowed_files`.

## 3. Line-Item Instructions

1. **Verified `PR-383` 6-Target Measurements (Copy Verbatim):**

   | Project / Environment | Legacy `U8G2Display` Flash (RAM) | `PR-381` U8G2GL Flash (RAM) | `PR-383` Flash (RAM) | Delta vs `PR-381` | Delta vs Legacy | `.bin` (`check_firmware_size.py`) |
   |---|---|---|---|---|---|---|
   | root `esp32dev` | 1,369,275 B / 87.1% (59,424 B) | 1,390,355 B / 88.4% (59,576 B) | **1,385,227 B / 88.1% (60,672 B)** | **-5,128 B** (-5.01 KiB / -5.13 KB) | +15,952 B (+15.6 KiB / +16.0 KB) | 1,385,632 B (88.1%, 182.8 KiB free) |
   | root `esp32dev_ota` | 1,463,971 B / 93.1% (66,280 B) | 1,485,979 B / 94.5% (66,512 B) | **1,482,899 B / 94.3% (67,608 B)** | **-3,080 B** (-3.01 KiB / -3.08 KB) | +18,928 B (+18.5 KiB / +18.9 KB) | 1,483,296 B (94.3%, 87.5 KiB free; ELF free 89,965 B = 87.9 KiB / 90.0 KB) |
   | root `esp32s3nano` | 1,399,931 B / 33.4% (61,676 B) | 1,420,279 B / 33.9% (61,844 B) | **1,417,139 B / 33.8% (62,932 B)** | **-3,140 B** (-3.07 KiB / -3.14 KB) | +17,208 B (+16.8 KiB / +17.2 KB) | 1,417,536 B (33.8%, 2,711.7 KiB free) |
   | `sample-app esp32dev` | 1,462,463 B / 93.0% (59,668 B) | 1,482,803 B / 94.3% (59,948 B) | **1,479,599 B / 94.1% (61,060 B)** | **-3,204 B** (-3.13 KiB / -3.20 KB) | +17,136 B (+16.7 KiB / +17.1 KB) | 1,480,000 B (94.1%, 90.7 KiB free) |
   | `sample-app esp32dev_all_on` | 1,553,719 B / 98.8% (65,020 B) | 1,550,711 B / 98.6% (67,876 B) | **1,547,535 B / 98.4% (68,988 B)** | **-3,176 B** (-3.10 KiB / -3.18 KB) | -6,184 B (-6.04 KiB / -6.18 KB) | 1,547,936 B (98.4%, 24.3 KiB free; `WARN` ceiling unchanged) |
   | `template-app esp32dev` | 1,329,039 B / 84.5% (57,908 B) | 1,350,107 B / 85.8% (58,052 B) | **1,346,855 B / 85.6% (59,164 B)** | **-3,252 B** (-3.18 KiB / -3.25 KB) | +17,816 B (+17.4 KiB / +17.8 KB) | 1,347,264 B (85.7%, 220.3 KiB free) |

   - **Reclamation across the 6 rebuilt targets:** `-3,080 B` to `-5,128 B` (`-3.01 to -5.01 KiB` binary / `-3.08 to -5.13 KB` decimal); static `.bss` RAM `+1,088 B` to `+1,112 B` (zero-heap fixed `std::array`/`char[32]` snapshot and control-queue buffers eliminating dynamic heap fragmentation).
   - **Updated delta vs legacy `U8G2Display` (INFO-level rebuilt U8G2GL targets):** `+15,952 B` (`root esp32dev`) to `+18,928 B` (`root esp32dev_ota`) = **`+15.6–18.5 KiB`** binary (`+16.0–18.9 KB` decimal). (Targets not rebuilt in `PR-383` — `root esp32dev_ha`, `root esp32s3nano_ble_ota`, `sample-app esp32s3nano_ble`, `crowpanel-128-rotary`, `tmp/pathb-smoke` — retain their `PR-381` baseline rows clearly labelled.)
   - **ELF / `firmware.map` proofs:** `u8g2gl_scroll_label.cpp.o` = `0 B` in `.text`/`.rodata`/`.data`/`.bss` (`0` symbols in `firmware.elf`), `u8g2_font_helvR08_tf` = `0 B` (`0` symbols in `firmware.elf` / `0` linked sections in `firmware.map`), `u8g2_font_helvR08_tr` = `1,041 B` (`-1,139 B` vs `2,180 B` `_tf`), `u8g2_font_helvB14_tf` preserved in `sample-app` (`3,681 B` for `°C`), and `std::vector<BoardSnapshot>` / `std::vector<PendingControlCommand>` = `0` symbols.
   - **Generator CLI version note:** Local CLI `0.47.18` used to regenerate checked-in `generated/` in `PR-383` (runtime floor `0.29.8`, schema `0.7`, zero `runtime/` diff from pinned upstream `#f1882b87`).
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
3. Fill in `## Completion Report` with files changed, verified doc lint/pytest outputs, and confirmation that every figure matches the verified PA Measurement Gate table above.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Modified Files (Strict Boundary Box)
- `modules/U8G2GLDisplay/README.md`: Updated `Measured Flash & RAM Deltas (PR-381 → PR-383)` with the exact 6-target PA Measurement Gate figures (distinguishing binary `KiB` vs decimal `KB`), preserved the 5 non-rebuilt targets clearly labelled as `PR-381` baseline, documented the 3 `PR-383` optimizations & ELF/`firmware.map` proofs, updated `sys_error_message` / `sys_gate_help` subject descriptions to `(dots truncation)`, updated local CLI version note (`0.47.14` → `0.47.18`), aligned `2 KiB (2,048 B)` snapshot terminology, and noted bounded zero-heap snapshot/control arrays (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`).
- `docs/developer/adr/adr-u8g2gl-display-integration.md`: Updated generator CLI note (`0.47.14` → `0.47.18`), added Decision Section `8. Flash Optimization Pass (PR-383)` detailing all 3 optimizations and ELF/`firmware.map` proofs, aligned `2 KiB` snapshot wording, updated `Consequences` and `Measured Footprint (PR-381 → PR-383)` tables with verbatim 6-target measurements and clearly labelled `PR-381` baseline rows, removed the completed `entry.isActive` (`!_screensaver.isActive()`) follow-up item, narrowed the HTTP route unit-test follow-up to remaining POST handlers (`/flip`, `/sleep`, `/interval`, `/clockFontSize`), and updated the stale CI comment reference to `98.4%` (`24.3 KiB` free, post-`PR-383`).
- `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`: Updated upstream CLI note to record local CLI `0.47.18` regeneration in `PR-383`, aligned `2 KiB` snapshot wording, and updated `Flash Footprint vs Legacy U8G2Display` with the 3 `PR-383` optimizations, exact 6-target measurements, and clearly labelled `PR-381` baseline rows for targets not rebuilt in `PR-383`.
- `CHANGELOG.md`: Added `PR-383` U8G2GL flash quick-wins entry under `## [Unreleased]` → `### Performance` with verbatim per-target bytes reclaimed (`-3,080 B` to `-5,128 B` = `-3.01 to -5.01 KiB` / `-3.08 to -5.13 KB`), updated post-`PR-383` totals and delta vs legacy (`+15,952 B` to `+18,928 B` = `+15.6–18.5 KiB` / `+16.0–18.9 KB`), `0 B` ELF/`firmware.map` proofs for `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf`, and clearly labelled `PR-381` baselines for non-rebuilt targets.

All footprint figures match the verified PA 6-Target Measurement Gate table in `PROJECT.md` Section 4 and `WO-383.4/WORKORDER.md` verbatim.

### Verification Command Results
Command: `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/`
- Exit code: `0`
- `scripts/doc_lint.py`: PASS (0 errors)
- `scripts/check_doc_cpp_samples.py`: Scanned 39 files, 220 C++ blocks — 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED (7.54s)
- `pytest scripts/tests/`: `377 passed in 1.99s`

### `pa wo verify WO-383.4` Outcome & Receipt / Commit Status
- Executed `/Users/mcneillm/.local/bin/pa wo verify WO-383.4` → **exit code 1** (`Scope hygiene check failed for WO-383.4`) **solely due to pre-existing unrelated dirty legacy PA workspace files** (`.agents/plugins/principal-architect-workspace/pr-144..pr-380`, `programme-u8g2gl-display/PROGRAM.md`, and `.memory/**`).
- Zero files modified by this worker were outside `allowed_files`.
- Unrelated dirty files were left untouched; no receipt was fabricated and no commit was created. Ready for PA handling/commit.
