---
schema_version: 1
charter:
  pr_id: PR-386
  programme_id: prog-u8g2gl-display
  slug: pr-386-u8g2gl-stored-png-esp32dev
  title: 'fix(U8G2GLDisplay): implement zero-heap captureStoredPNG() for zero-PSRAM
    esp32dev screenshots'
  branch: feat/pr-386-u8g2gl-stored-png-esp32dev
  base_branch: feat/pr-384-u8g2gl-exemplar-fixes
  depends_on:
  - PR-384
  allowed_modules:
  - modules/U8G2GLDisplay/
  - test/test_unit/test_u8g2glDisplay/
  - docs/developer/adr/
  - .agents/skills/framework-expert/systems/display/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3
    scripts/check_doc_cpp_samples.py
  charter_locked: true
  charter_hash: 9c2a3c7110e82bfc152b1636ee20bd70787cb705ef40f36ec2f7c69dd9fefc83
status: STAGED_FOR_AUDIT
approved_at: '2026-12-27T21:30:50.578162Z'
github_pr: null
work_orders:
- id: WO-386.1
  slug: wo1-zero-heap-stored-png
  title: Implement zero-heap captureStoredPNG() with unit test and doc sync
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 63df34b64b03f06d6d5fc9606d0ff94736fe10a2
---

# PR-386 — fix(U8G2GLDisplay): implement zero-heap captureStoredPNG() for zero-PSRAM esp32dev screenshots

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-06`** (stacked on `PR-384` @ `4670db91297a61a90c08f05ccf0758608cb43dc3`, post-restack onto `main` @ `0e3923ea`).
> Leaves `PR-380..PR-384` untouched.

### Scope & Goals
1. **Zero-Heap `captureStoredPNG(Print& sink)`:**
   - Implement `U8G2GLDisplayModule::captureStoredPNG(Print& sink)` streaming `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack — safe on the 8 KiB `httpd` stack when PSRAM-only `DeepStackExecutor` is unavailable on zero-PSRAM `esp32dev`).
   - Validate snapshot availability cleanly before streaming.
2. **Unit Tests:**
   - Update `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp` (`CaptureStoredPngValidatesSnapshotAvailability` and related assertions).
3. **Documentation & Skill Sync:**
   - Sync `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, and `.agents/skills/framework-expert/systems/display/u8g2gl-display.md` to document the zero-heap stored-PNG path for zero-PSRAM `esp32dev` screenshots.

### Explicit Non-Goals
- **DO NOT** touch `PR-380..PR-384` branches/commits or unrelated `programme-*/PROGRAM.md` files.
- **DO NOT** modify `lib/PngWriter` or `DeepStackExecutor` or add duplicate PlatformIO environments.
- **DO NOT** flash hardware, tag, push, or merge inside `PR-386`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Contracts (from `PR-384` @ `4670db91297a61a90c08f05ccf0758608cb43dc3`)
- Must preserve thread safety around `_frameSnapshotMutex`, zero heap allocation on the streaming path, and minimal stack usage (~40 B) safe inside the 8 KiB `httpd` task.
- Must preserve `WITH_U8G2GL_INPUT`-off zero-overhead parity and keep `u8g2gl_scroll_label.cpp.o`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` absent from firmware maps.

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_test`, `pio_build`) — never raw `pio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`
  - Plus `pio_test` (`native`: `test_u8g2glDisplay`) and `pio_build` on `esp32dev` / `esp32dev_ota` / `esp32s3nano`.

## 3. Implementation Plan & Work Order Breakdown

Single atomic Work Order (`WO-386.1`, Wave 1) implements the zero-heap stored-PNG fallback path in `U8G2GLDisplayModule::captureStoredPNG(Print& sink)`, updates the unit test contract in `test_snapshot.cpp`, and synchronizes all three display documentation files.

| Wave | WO ID | Slug | Complexity | Allowed Files | Depends On |
|---|---|---|---|---|---|
| 1 | `WO-386.1` | `wo1-zero-heap-stored-png` | `standard` | `modules/U8G2GLDisplay/U8G2GLDisplay.cpp`, `modules/U8G2GLDisplay/README.md`, `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md` | — |

### Rationale
- On zero-PSRAM boards (`esp32dev`), `DeepStackExecutor::begin()` (`MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT`) always fails, so `DisplayServiceHelper::capturePNGToStream()` falls back to `_display->captureStoredPNG(stream)`.
- `PngWriter::writeGrayscale1bppFromTiles()` streams an uncompressed stored DEFLATE block byte-by-byte with **0 B heap** and **~40 B stack** (safe on the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack).
- Streaming directly from `_frameSnapshot.data()` under `_frameSnapshotMutex` avoids the 2 KiB local vector copy used by `capturePNG()`. Because `DisplayServiceHelper::capturePNGToStream()` passes an in-memory `BufferStream`, holding `_frameSnapshotMutex` during encoding does not block on network I/O.
- Under `#ifdef UNIT_TEST`, `PngWriter` is excluded via `env:native` `lib_ignore`, so `captureStoredPNG()` validates snapshot availability (`return !_frameSnapshot.empty()`) under `_frameSnapshotMutex`.

### Verification Matrix (Executed Post-WO Before Cold-Firewall Audit)
- Static checks: `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`
- Host unit tests: `pio_test` (`native` and `native_ha`)
- Firmware builds: `pio_build` (`forceExecution: true`) for root `esp32dev` and `sample-app esp32dev`
- Size gate: `python3 scripts/check_firmware_size.py`
- Audit: Cold-Firewall `pa-auditor` Round 1 → `AUDIT-round-1.md` via `pa_pr_post_audit`

## 4. Outcome & Session Log

- **2026-12-27 (PA Claim):** Claimed `PR-386` on `feat/pr-386-u8g2gl-stored-png-esp32dev` (stacked on `feat/pr-384-u8g2gl-exemplar-fixes` @ `4670db91297a61a90c08f05ccf0758608cb43dc3`, locked `charter_hash: 9c2a3c7110e82bfc152b1636ee20bd70787cb705ef40f36ec2f7c69dd9fefc83`). Authored `WO-386.1`.
- **2026-12-27 (WO-386.1 Completed):** `pa-engineer` implemented `captureStoredPNG()`, updated `test_snapshot.cpp`, and synced `README.md`, `adr-u8g2gl-display-integration.md`, and `u8g2gl-display.md`. Committed at `63df34b64b03f06d6d5fc9606d0ff94736fe10a2` (`PA-WorkOrder: WO-386.1`). PA verified:
  - `check_newlib_printf.py`, `doc_lint.py`, `check_doc_cpp_samples.py`: PASS (0 violations / 0 failed)
  - `pio_test` (`native`): PASS (1m11s)
  - `pio_test` (`native_ha`): PASS (1m28s)
  - `pio_build` root `esp32dev`: PASS (`RAM: 61504 B | Flash: 1391395 B`)
  - `pio_build` `sample-app esp32dev`: PASS (`RAM: 61868 B | Flash: 1483811 B`)
  - `check_firmware_size.py`: root `esp32dev` `1391792 / 1572864 B` (`88.5%`, `176.8 KB free`, exit 0, warn >85%); `sample-app esp32dev` `1484208 / 1572864 B` (`94.4%`, `86.6 KB free`, exit 0, warn >85%).
  - `pa wo verify WO-386.1`: exit 1 (`receipt_id: null`, known PA bug #30 due to pre-existing dirty legacy PA/`.memory/` files; zero files outside `allowed_files` modified).
