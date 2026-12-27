---
schema_version: 1
wo_id: WO-386.1
pr_id: PR-386
title: Implement zero-heap captureStoredPNG() with unit test and doc sync
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- modules/U8G2GLDisplay/README.md
- test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
- docs/developer/adr/adr-u8g2gl-display-integration.md
- .agents/skills/framework-expert/systems/display/u8g2gl-display.md
forbidden_files:
- lib/PngWriter/PngWriter.cpp
- lib/PngWriter/PngWriter.h
- lib/DeepStackExecutor/DeepStackExecutor.cpp
- lib/DisplayServiceHelper/DisplayServiceHelper.cpp
- modules/U8G2GLDisplay/U8G2GLDisplay.hpp
- platformio.ini
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py
  && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 45b5785fe9448dd7d0265fd95c07c82d9385327d313df6648d828a4be723e607
completion:
  receipt_id: null
  commit_sha: 63df34b64b03f06d6d5fc9606d0ff94736fe10a2
  files_modified:
  - modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  - modules/U8G2GLDisplay/README.md
  - test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  verification_summary: 'check_newlib_printf.py: OK (0 violations); doc_lint.py: OK (exit 0); check_doc_cpp_samples.py: 39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED (exit 0). pa wo verify WO-386.1 exited 1 (receipt_id: null) due to pre-existing dirty legacy .agents/plugins/principal-architect-workspace/ and .memory/ files plus untracked PR-386 PROJECT.md (known PA bug #30); zero files outside allowed_files modified by this WO.'
---

# WO-386.1 — Implement zero-heap captureStoredPNG() with unit test and doc sync

## 1. Role & Objective

You are a **Tier 3 Execution Worker (`pa-engineer`)** executing `WO-386.1` for `PR-386` (`fix(U8G2GLDisplay): implement zero-heap captureStoredPNG() for zero-PSRAM esp32dev screenshots`).

On zero-PSRAM boards (`esp32dev`), `DeepStackExecutor::begin()` fails because it allocates its worker stack with `MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT` (`lib/DeepStackExecutor/DeepStackExecutor.cpp:87`). `DisplayServiceHelper::capturePNGToStream()` falls back to `_display->captureStoredPNG(stream)`, which currently returns `false` unconditionally (`modules/U8G2GLDisplay/U8G2GLDisplay.cpp:821`). Because `PngWriter::writeGrayscale1bppFromTiles()` (`lib/PngWriter/PngWriter.cpp:179`) streams an uncompressed stored DEFLATE block byte-by-byte with **0 B heap** and **~40 B stack**, calling it directly under `_frameSnapshotMutex` safely enables tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards.

## 2. Strict Boundary Box & Constraints

- **Allowed files (read/write):** ONLY the 5 files listed in `allowed_files` plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files:** Do NOT modify `lib/PngWriter/`, `lib/DeepStackExecutor/`, `lib/DisplayServiceHelper/`, `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `platformio.ini`, `PROJECT.md`, any `PROGRAM.md`, or any unrelated dirty legacy files in `.agents/plugins/principal-architect-workspace/` or `.memory/`.
- **Git constraints (Rule R4):** Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr *`, or `gh issue *`. Do NOT stage or commit files (the PA handles commits with `PA-WorkOrder:` trailers, or leave changes cleanly on disk for PA review and commit).
- **PlatformIO CLI constraint:** Do NOT run raw `pio`, `platformio`, or `esptool` CLI commands (enforced by hook). The PA runs `pio_test`, `pio_build`, and `check_firmware_size.py` via MCP tools after this Work Order completes.

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/U8G2GLDisplay.cpp` (`captureStoredPNG`, around line 821):**
   Replace the body of `U8G2GLDisplayModule::captureStoredPNG(Print& sink)` with:
   ```cpp
   bool U8G2GLDisplayModule::captureStoredPNG(Print& sink) {
   #ifndef UNIT_TEST
       // PngWriter::writeGrayscale1bppFromTiles() writes an uncompressed stored
       // DEFLATE block byte-by-byte (~40 B stack, 0 B heap). Streaming directly
       // under _frameSnapshotMutex avoids a 2 KiB copy and is safe on the
       // 8 KiB BOARD_HTTP_STACK_SIZE httpd stack for zero-PSRAM boards (esp32dev).
       std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
       if (_frameSnapshot.empty()) {
           return false;
       }
       return PngWriter::writeGrayscale1bppFromTiles(
           sink, _displayWidth, _displayHeight, _frameSnapshot.data());
   #else
       // PngWriter is in env:native lib_ignore; validate snapshot availability
       // so unit tests verify the uninitialized vs initialized contract.
       (void)sink;
       std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
       return !_frameSnapshot.empty();
   #endif
   }
   ```
   Do not modify `capturePNG()` or any other function in `U8G2GLDisplay.cpp`.

2. **`test/test_unit/test_u8g2glDisplay/test_snapshot.cpp`:**
   - Update the file header comment (line 11) so it accurately states that `captureStoredPNG()` validates snapshot availability (false before `begin()`, true after `begin()`).
   - Replace `TEST_F(SnapshotTest, CaptureStoredPngReturnsFalse)` with `TEST_F(SnapshotTest, CaptureStoredPngValidatesSnapshotAvailability)`:
     - Construct `U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);` and `NullPrint sink;`.
     - Assert `EXPECT_FALSE(display.captureStoredPNG(sink));` **before** `display.begin()` (empty snapshot).
     - Call `display.begin();`.
     - Assert `EXPECT_EQ(display.getFrameSnapshotSize(), 2048U);` and `EXPECT_TRUE(display.captureStoredPNG(sink));` (populated 2,048 B snapshot).

3. **`modules/U8G2GLDisplay/README.md` (around line 262):**
   Replace bullet `3.` under `## Tear-Free Screenshot Capture` so it accurately states that `captureStoredPNG()` streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, avoiding the 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when `DeepStackExecutor` is unavailable (safe on the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack). Note that under `UNIT_TEST` (where `PngWriter` is in `env:native` `lib_ignore`), it returns `!_frameSnapshot.empty()`.

4. **`docs/developer/adr/adr-u8g2gl-display-integration.md` (around line 52):**
   Update the sentence about `captureStoredPNG()` in bullet `Tear-free 2 KiB snapshot capture:` to state that `captureStoredPNG()` streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, no 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when PSRAM-only `DeepStackExecutor` is unavailable, while remaining safe on the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack.

5. **`.agents/skills/framework-expert/systems/display/u8g2gl-display.md` (around line 102):**
   Update the sentence about `captureStoredPNG()` under `## Tear-Free Screenshot Capture` to match the updated behavior: streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, no 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when `DeepStackExecutor` is unavailable.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `verification_command`:
   ```bash
   python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
   ```
   Confirm exit code 0 across all three checks.
2. Review `git diff -- modules/U8G2GLDisplay/ test/test_unit/test_u8g2glDisplay/ docs/developer/adr/adr-u8g2gl-display-integration.md .agents/skills/framework-expert/systems/display/u8g2gl-display.md` to confirm minimal, exact changes with zero unintended edits.
3. Call `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-386.1"`). Note: known PA bug `#30` may return `receipt_id: null` due to pre-existing dirty legacy PA/`.memory/` files — do NOT fabricate a receipt ID; record the exact tool result in `## Completion Report`.
4. Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion`, and `## Completion Report`). Do not leave `status: PENDING`.
5. Send your concise completion report back to the PA.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (left uncommitted on disk for PA commit/build/test per instructions).
- **Files Modified (5/5 `allowed_files`, 0 `forbidden_files`):**
  1. `modules/U8G2GLDisplay/U8G2GLDisplay.cpp` — Replaced `captureStoredPNG(Print& sink)` body to stream `PngWriter::writeGrayscale1bppFromTiles(sink, _displayWidth, _displayHeight, _frameSnapshot.data())` directly under `_frameSnapshotMutex` (returns `false` if `_frameSnapshot.empty()`); under `#ifdef UNIT_TEST`, returns `!_frameSnapshot.empty()` under `_frameSnapshotMutex`. `capturePNG()` and all other functions untouched.
  2. `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp` — Updated file header comment and replaced `CaptureStoredPngReturnsFalse` with `CaptureStoredPngValidatesSnapshotAvailability` verifying `EXPECT_FALSE` before `begin()`, `EXPECT_EQ(getFrameSnapshotSize(), 2048U)`, and `EXPECT_TRUE` after `begin()`.
  3. `modules/U8G2GLDisplay/README.md` — Updated bullet `3.` under `## Tear-Free Screenshot Capture` to document zero-heap direct streaming and `UNIT_TEST` contract.
  4. `docs/developer/adr/adr-u8g2gl-display-integration.md` — Updated `Tear-free 2 KiB snapshot capture:` bullet to document zero-heap direct streaming on zero-PSRAM boards (`esp32dev`).
  5. `.agents/skills/framework-expert/systems/display/u8g2gl-display.md` — Updated `## Tear-Free Snapshot Capture` to match the new `captureStoredPNG()` behavior.
- **Verification Results:**
  - `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`: **EXIT 0**
    - `check_newlib_printf: OK (0 violations)`
    - `doc_lint.py`: OK (exit 0)
    - `check_doc_cpp_samples.py`: `Scanned files: 39`, `Total C++ blocks: 220`, `Contracts verified: 47 PASSED`, `Samples verified: 40 PASSED`, `Skipped blocks: 133 SKIPPED`, `Failed blocks: 0 FAILED`, `Elapsed time: 11.19s`
  - `pa wo verify WO-386.1 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation` (CLI fallback; `pa-daemon_pa` MCP server is not mounted in this subagent session): **EXIT 1** (`receipt_id: null` — not fabricated). Error: `Scope hygiene check failed for WO-386.1; modified or untracked files outside allowed_files:` listing only pre-existing dirty legacy `.agents/plugins/principal-architect-workspace/` files, `.memory/` files, and untracked `.agents/plugins/principal-architect-workspace/pr-386-u8g2gl-stored-png-esp32dev/PROJECT.md` (known PA bug #30). None of the 5 `allowed_files` were flagged.
- **Notes for PA:**
  - No `pio`, `platformio`, `esptool`, or git mutation commands were run.
  - Ready for PA `pio_test` (`native`, `native_ha`), `pio_build` (`esp32dev`, `sample-app esp32dev`), `check_firmware_size.py`, commit with `PA-WorkOrder: WO-386.1`, and Cold-Firewall audit.
