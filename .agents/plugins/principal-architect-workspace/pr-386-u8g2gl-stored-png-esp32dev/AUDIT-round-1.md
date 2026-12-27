---
schema_version: 1
pr_id: PR-386
github_pr: null
audit_round: 1
head_sha: b9396d8a4c1ae85094903c548e7afbf9720aeaa2
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L823-L826
  summary: 'Comments and synced docs state ~40 B stack and 0 B heap for captureStoredPNG().
    Independent inspection of .pio/build/esp32dev/firmware.elf via xtensa-esp32-elf-objdump
    shows actual Xtensa stack frames of 32 B (captureStoredPNG: entry a1, 32) plus
    64 B (PngWriter::writeGrayscale1bppFromTiles: entry a1, 64) = 96 B combined (still
    well under the 8 KiB BOARD_HTTP_STACK_SIZE httpd stack). In addition, while captureStoredPNG()
    and PngWriter perform 0 B heap allocation, DisplayServiceHelper''s BufferStream::grow()
    still allocates a 16 KiB PSRAM-first / DRAM-fallback buffer on first write.'
  remediation: 'Optional doc polish: clarify ''~40 B locals / ~96 B Xtensa call frames''
    and note that DisplayServiceHelper''s BufferStream allocates a 16 KiB output buffer
    (PSRAM-first, DRAM fallback on zero-PSRAM esp32dev) outside captureStoredPNG().'
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L827-L832
  summary: captureStoredPNG() holds _frameSnapshotMutex across PngWriter::writeGrayscale1bppFromTiles(sink,
    ...). This is safe and non-blocking for DisplayServiceHelper::capturePNGToStream()'s
    in-memory BufferStream (~1-2 ms for a 2,112 B 256x64 stored block), and no lock-order
    inversion exists, though BufferStream::grow() invokes ESP_LOGI while the mutex
    is held. If a future caller of IDisplayModule::captureStoredPNG(Print& sink) passes
    a blocking I/O sink (e.g., socket or Serial), _updateFrameSnapshot() on the main
    loop would block during I/O.
  remediation: 'Optional doc/contract polish: document the in-memory sink expectation
    in U8G2GLDisplayModule::captureStoredPNG() / README.md.'
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
  line_range: L82-L91
  summary: Because PngWriter is listed in env:native lib_ignore, the UNIT_TEST branch
    of captureStoredPNG() validates !_frameSnapshot.empty() rather than calling PngWriter::writeGrayscale1bppFromTiles().
    CaptureStoredPngValidatesSnapshotAvailability properly verifies false before begin(),
    2048 B snapshot size, and true after begin(), but does not verify encoded PNG
    bytes on host.
  remediation: 'Optional follow-up: add a host test target without PngWriter in lib_ignore
    if end-to-end stored-PNG byte validation (signature, IHDR, stored IDAT, CRC32,
    Adler32, IEND) is desired in CI.'
---

<!-- pa:audit pr_id=PR-386 round=1 head_sha=b9396d8a4c1ae85094903c548e7afbf9720aeaa2 verdict=APPROVED blocking=0 major=3 minor=0 -->

**Audit Verdict:** APPROVED (0 blocking, 3 non-blocking)

# Cold-Firewall Audit — PR-386 (Round 1)

- **Branch:** `feat/pr-386-u8g2gl-stored-png-esp32dev`
- **Base Branch:** `feat/pr-384-u8g2gl-exemplar-fixes` (`4670db91297a61a90c08f05ccf0758608cb43dc3`)
- **Code Commit:** `63df34b64b03f06d6d5fc9606d0ff94736fe10a2`
- **Audited HEAD:** `b9396d8a4c1ae85094903c548e7afbf9720aeaa2`
- **Verdict:** **APPROVED** (0 blocking, 3 non-blocking)


## 1. Five-Axis Audit Summary

1. **Spec Alignment (`spec_alignment`) — PASS**
   - `U8G2GLDisplayModule::captureStoredPNG(Print& sink)` matches Part I of `PROJECT.md` and `WO-386.1`: acquires `_frameSnapshotMutex`, returns `false` when `_frameSnapshot.empty()`, and calls `PngWriter::writeGrayscale1bppFromTiles(sink, _displayWidth, _displayHeight, _frameSnapshot.data())` under `#ifndef UNIT_TEST` (and returns `!_frameSnapshot.empty()` under `#ifdef UNIT_TEST`).
   - `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp` updates the file header comment and replaces `CaptureStoredPngReturnsFalse` with `CaptureStoredPngValidatesSnapshotAvailability` verifying `false` before `begin()`, `getFrameSnapshotSize() == 2048U`, and `true` after `begin()`.
   - All three documentation files (`modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`) are updated consistently, with zero stale references to `intentionally returns false` or `Intentionally unsupported` remaining in `modules/`, `docs/`, `.agents/skills/`, `include/`, `lib/`, or `test/`.
   - All explicit non-goals honored: `capturePNG()`, `lib/PngWriter/`, `lib/DeepStackExecutor/`, `lib/DisplayServiceHelper/`, `U8G2GLDisplay.hpp`, `platformio.ini`, and `PR-380..PR-384` are untouched.

2. **Invariants (`invariants`) — PASS (1 non-blocking note)**
   - **Zero heap in streaming path:** Independently verified `lib/PngWriter/PngWriter.cpp` (`writeGrayscale1bppFromTiles`, `writeIHDR`, `writeChunk`, `write32`, `crc32_le`, `adler32`) performs 0 B heap allocation and streams byte-by-byte.
   - **Stack safety verified via disassembly:** `xtensa-esp32-elf-objdump -d .pio/build/esp32dev/firmware.elf` confirms `captureStoredPNG` `entry a1, 32` (32 B) and `writeGrayscale1bppFromTiles` `entry a1, 64` (64 B) — 96 B combined, safely within the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack (`modules/WebServer/WebServer.hpp:67`). See `NON-BLOCKING-1` regarding doc wording and `BufferStream`'s 16 KiB output buffer.
   - **PR-384 link-time parity verified via `xtensa-esp32-elf-nm`:** Both `.pio/build/esp32dev/firmware.elf` and `sample-app/.pio/build/esp32dev/firmware.elf` contain **0 symbols** for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` (the sole `u8g2gl_scroll_label.cpp.o` entry in `firmware.map` is a `0x0`-byte `.xtensa.info` section). Both ELFs link `U8G2GLDisplayModule::captureStoredPNG(Print&)` and `PngWriter::writeGrayscale1bppFromTiles(...)`.
   - **Verification floor independently re-run:** `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` exited 0 (`check_newlib_printf: OK (0 violations)`; `doc_lint.py`: exit 0; `check_doc_cpp_samples.py`: 39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED).
   - **Firmware size gates independently re-run:** `python3 scripts/check_firmware_size.py` exits 0 for both root `esp32dev` (`1391792 / 1572864 bytes`, `88.5% used`, `176.8 KB free`, warn > 85%) and `sample-app esp32dev` (`1484208 / 1572864 bytes`, `94.4% used`, `86.6 KB free`, warn > 85%).
   - **Mutex discipline:** `_frameSnapshotMutex` is consistently held across all `_frameSnapshot` reads/writes with no lock-order inversion.

3. **Edge Cases (`edge_cases`) — PASS (1 non-blocking note)**
   - Empty/uninitialized snapshot returns `false` before dereferencing `_frameSnapshot.data()`.
   - `PngWriter::writeGrayscale1bppFromTiles()` guards `dataLen > 65535` (for 256x64 SSD1322, `dataLen = 2112`, max tile index `7*256+255 = 2047 < 2048`).
   - On `BufferStream` OOM (first `heap_caps_malloc` returns `nullptr`), `BufferStream::write()` drops bytes and returns `size`, leaving `stream.buffer.empty() == true`; `DisplayServiceHelper` checks `!ok || stream.buffer.empty()` and safely returns HTTP 500 / MCP error.
   - See `NON-BLOCKING-2` regarding holding `_frameSnapshotMutex` across generic `Print& sink` writes.

4. **Test Quality (`test_quality`) — PASS (1 non-blocking note)**
   - `CaptureStoredPngValidatesSnapshotAvailability` directly checks the uninitialized (`false`) -> initialized (`getFrameSnapshotSize() == 2048U`, `true`) state transition with non-vacuous assertions.
   - See `NON-BLOCKING-3` regarding `PngWriter` exclusion under `env:native` `lib_ignore`.

5. **Scope Hygiene (`scope_hygiene`) — PASS**
   - Cumulative diff `4670db91297a61a90c08f05ccf0758608cb43dc3..b9396d8a4c1ae85094903c548e7afbf9720aeaa2` touches exactly the 5 `allowed_files` in code commit `63df34b64b03f06d6d5fc9606d0ff94736fe10a2` plus the 2 PR-386 PA records (`PROJECT.md`, `WORKORDER.md`).
   - Zero forbidden files touched, zero stray artifacts, zero personal/internal identifiers, and clean working tree across all scoped directories.
   - `WO-386.1` `receipt_id: null` is noted as pre-existing PA bug `#30` (dirty legacy workspace / `.memory/` files unrelated to `PR-386`).
   - Note: `PROJECT.md` §2 lists `esp32dev_ota` and `esp32s3nano` alongside `esp32dev`; only zero-PSRAM `esp32dev` (root and `sample-app`) ELFs were present/checked, matching the verification matrix in §3/§4.
