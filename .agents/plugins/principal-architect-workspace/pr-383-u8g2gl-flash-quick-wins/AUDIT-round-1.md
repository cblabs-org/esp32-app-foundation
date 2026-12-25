---
schema_version: 1
pr_id: PR-383
github_pr: null
audit_round: 1
head_sha: 3418b65b247e03669f7134f43e800759bfbe5d8c
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: modules/U8G2GLDisplay/README.md
  line_range: L50-L50
  summary: Cross-checking all 6 built ELF/bin targets shows exact ELF-to-bin parity
    on 5 targets (root esp32dev_ota, root esp32s3nano, sample-app esp32dev, sample-app
    esp32dev_all_on, template-app esp32dev, each reclaiming -3,080 B to -3,252 B),
    and .pio/build/esp32dev/firmware.bin (19:23:10) matches the documented 1,385,632
    B (1,385,227 B flash / -5,128 B vs PR-381, 60,672 B RAM). However, .pio/build/esp32dev/firmware.elf
    was relinked at 19:31:18 after a CMake reconfigure at 1,387,083 B flash (-3,272
    B vs PR-381, +17,808 B vs legacy) and 60,688 B RAM (+1,856 B .flash.text, +16
    B .dram0.bss), right in line with the other 5 targets.
  remediation: 'Optional follow-up: confirm root esp32dev flash/RAM on a clean rebuild
    and, if it settles at 1,387,083 B (-3,272 B / -3.20 KiB), refresh the esp32dev
    row and upper-bound range in README.md, ADR, framework-expert skill, and CHANGELOG.md.'
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L433-L449
  summary: _enqueueControlCommand() logs ESP_LOGW and drops excess commands safely
    when _pendingControlCount >= MAX_PENDING_CONTROL_COMMANDS (16), but returns void
    so HTTP /api/display/* POST routes and MCP display_control still report 200 /
    status ok on overflow.
  remediation: 'Optional future hardening: have _enqueueControlCommand() return bool
    so HTTP/MCP callers can surface 503 or busy status when the 16-slot burst queue
    is full.'
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  line_range: L349-L360
  summary: FixedBoardSnapshotBoundsAndNameTruncation verifies exact string content
    and absence of embedded NUL bytes on boards[0]["name"] (truncated to 31 chars
    = BOARD_NAME_CAPACITY - 1), but does not assert boards[1]["name"] == "board_1"
    (length 7 < 31) to directly regression-test the ArduinoJson v7 static_cast<const
    char*> guard against StringAdapter<const char (&)[32]> NUL-padding.
  remediation: 'Optional follow-up: assert EXPECT_EQ(boards[1]["name"].as<std::string>(),
    "board_1") in FixedBoardSnapshotBoundsAndNameTruncation.'
- id: NON-BLOCKING-4
  axis: scope_hygiene
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L92-L102
  summary: '_copyBoundedString() calls strnlen() and memcpy() relying on transitive
    inclusion of <cstring> via Arduino/stub headers rather than an explicit #include
    <cstring> in U8G2GLDisplay.cpp.'
  remediation: 'Optional polish: add explicit #include <cstring> to modules/U8G2GLDisplay/U8G2GLDisplay.cpp.'
---

<!-- pa:audit pr_id=PR-383 round=1 head_sha=3418b65b247e03669f7134f43e800759bfbe5d8c verdict=APPROVED blocking=0 major=4 minor=0 -->

**Audit Verdict:** APPROVED (0 blocking, 4 non-blocking)

# Cold-Firewall Audit — PR-383 (Round 1)

- **Branch:** `feat/pr-383-u8g2gl-flash-quick-wins`
- **Base Branch:** `feat/pr-382-u8g2gl-input-docs-and-cleanup` (`d52a7ee2a494f2dbd497182fdfa36efca58e26ca`)
- **Audited HEAD:** `3418b65b247e03669f7134f43e800759bfbe5d8c`
- **Verdict:** **APPROVED** (0 blocking, 4 non-blocking)


## 1. Five-Axis Audit Summary

1. **Spec Alignment (`spec_alignment`) — PASS**
   - **Quick-Win 1 (`long_mode="dots"`):** `sys_error_message` (`screen_sys_error.xml`) and `sys_gate_help` (`screen_sys_gate_helper.xml`) switched from `scroll` to `dots` in both `uidesign/ssd1322-256x64/u8g2gl/` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/`, deterministically regenerated with U8G2GL CLI `0.47.18` (schema `0.7`, runtime floor `0.29.8`). Both `validate` and `generate --check` report `0` errors, `0` warnings, and `scrolling labels: not linked`.
   - **Quick-Win 2 (`u8g2_font_helvR08_tr` + ASCII `" | "`):** Replaced `u8g2_font_helvR08_tf` with `u8g2_font_helvR08_tr` across both UI projects (`globals.xml` including `weather_cond_style`, `screen_sys_ota.xml`, `screen_sys_screensaver.xml`) and `modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp:59`, switched `modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp` to ASCII `" | "`, removed `u8g2_font_helvR08_tf` from both native stub files, and updated `test_diagnostics.cpp` and `test/render/main.cpp`. Preserved `u8g2_font_helvB14_tf` (`3,681 B`) in `sample-app` for `°C`.
   - **Quick-Win 3 (Zero-heap fixed snapshot & control arrays):** Replaced `std::vector<BoardSnapshot>` (with `std::string`), `std::string activeBoard`, and `std::vector<PendingControlCommand>` in `modules/U8G2GLDisplay/U8G2GLDisplay.{hpp,cpp}` with `std::array` and fixed `char[32]` buffers (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`), dropped `#include <string>`, and preserved identical `/api/display/*` and MCP JSON contracts.
   - **Docs Sync & Non-Goals:** Synced `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`, and `CHANGELOG.md` with consistent binary `KiB` vs decimal `KB` units. Confirmed `sample-app/sdkconfig.defaults.esp32dev_all_on`, `platformio.ini`, `hardware/`, `u8g2_font_helvB14_tf`, and `PR-380..PR-382` branches are completely untouched.

2. **Invariants (`invariants`) — PASS (1 non-blocking note)**
   - **ELF / `firmware.map` proofs independently verified (`xtensa-esp32-elf-nm`, `xtensa-esp32s3-elf-nm`, linker map parser):**
     - `u8g2gl_scroll_label.cpp.o`: `0` symbols across all 6 built `firmware.elf` files; `0 B` in `.text`/`.rodata`/`.data`/`.bss` in `firmware.map` (only 0-byte `.xtensa.info`).
     - `u8g2_font_helvR08_tf`: `0` symbols across all 6 built `firmware.elf` files; `0` linked sections in `firmware.map`.
     - `u8g2_font_helvR08_tr`: `1,041 B` in all 6 built `firmware.elf` files (`-1,139 B` vs `2,180 B`).
     - `u8g2_font_helvB14_tf`: preserved at `3,681 B` in `sample-app` `esp32dev` and `esp32dev_all_on` ELFs.
     - `std::vector<BoardSnapshot>` and `std::vector<PendingControlCommand>`: `0` symbols in all 6 ELFs and `firmware.map`.
   - **ArduinoJson v7 `static_cast<const char*>` safety:** Verified directly against `.pio/libdeps/native/ArduinoJson/src/ArduinoJson/Strings/Adapters/RamString.hpp` (v7.4.3) — casting `char[32]` to `const char*` prevents matching `StringAdapter<const char (&)[N]>` (which would treat stack-local arrays as static `N-1`-byte literals with dangling pointers/trailing NULs) and routes through `StringAdapter<TChar*>` (`strlen`-bounded copy) at all 3 sites (`U8G2GLDisplay.cpp:1062, 1174, 1294`).
   - **Stack safety & mutex ordering:** Compact `DisplayStatusSnapshot` (~72 B on 32-bit ESP32) separated from `_boardSnapshots` (640 B); `PendingControlCommand` fields packed by descending alignment (~32 B × 16 = 512 B on `tick()` stack). `_statusMutex`, `_pendingEventMutex`, and `_frameSnapshotMutex` are never nested; atomic `_pendingControl` handoff has no lost-wakeup race.
   - **`WITH_U8G2GL_INPUT`-off zero overhead:** `0` input symbols in `.pio/build/esp32dev/firmware.elf`; `g++ -std=c++17 -fsyntax-only -Wall -Wextra` passes cleanly in both `-UWITH_U8G2GL_INPUT` and `-DWITH_U8G2GL_INPUT` modes.
   - `NON-BLOCKING-1` notes the `19:23:10` `.bin` vs `19:31:18` relinked `.elf` delta on `root esp32dev` (`1,385,227 B` vs `1,387,083 B`).

3. **Edge Cases (`edge_cases`) — PASS (1 non-blocking note)**
   - `_copyBoundedString()` safely handles null `dst`, zero `dstSize`, null `src`, null `fallback`, and truncation to `dstSize - 1` with explicit NUL termination.
   - `>16` boards: `_boardSnapshots` caps cleanly at `MAX_SNAPSHOT_BOARDS` (`16`) while `_statusSnapshot.boardCount` retains the full carousel count, keeping `GET /api/display/status`, MCP `display_status`, and `POST /api/display/show` bounds validation accurate (`0..boardCount-1` valid, `<0` / `>=boardCount` return HTTP `400`).
   - Control queue full overflow & recovery: drops excess safely outside the mutex with `ESP_LOGW`, drains cleanly on `tick()`, and accepts subsequent commands.
   - `entry.isActive` checks `!screensaverActive`, matching `visibleScreen()`.
   - `NON-BLOCKING-2` notes fire-and-forget `200`/`"ok"` return on queue overflow.

4. **Test Quality (`test_quality`) — PASS (1 non-blocking note)**
   - `test_lifecycle.cpp` adds `FixedBoardSnapshotBoundsAndNameTruncation` (18 boards, 48-char long name truncated to 31 chars, REST `/api/display/boards` + `/api/display/status`, MCP `display_status`, screensaver `isActive == false`, `POST /api/display/show` valid + out-of-range bounds) and `FixedControlQueueOverflowDropsExcessSafely` (16 valid + 4 dropped + drain + post-drain recovery).
   - `test_diagnostics.cpp` updated for ASCII `" | "` separator across connected and AP modes.
   - `test/render/main.cpp` `verifyAsciiPipeSeparator()` verifies real `u8g2_font_helvR08_tr` glyph `'|'` presence, advance width, `sep_lit=10`, and `pipe_added_px=10` vs spaces-only.
   - `NON-BLOCKING-3` suggests adding a short-name assertion on `boards[1]["name"]`.

5. **Scope Hygiene (`scope_hygiene`) — PASS (1 non-blocking note)**
   - All 59 modified/added files in `git diff --name-status feat/pr-382-u8g2gl-input-docs-and-cleanup..HEAD` fall strictly within `charter.allowed_modules` (54 files) plus `.agents/plugins/principal-architect-workspace/pr-383-u8g2gl-flash-quick-wins/` (5 files).
   - `git diff --check` exits `0`; `54/54` relative markdown links across modified docs resolve cleanly; zero stray artifacts or leaked secrets.
   - `NON-BLOCKING-4` notes adding explicit `#include <cstring>` in `U8G2GLDisplay.cpp`.


## 2. Independent Verification Evidence

- `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
- `python3 scripts/doc_lint.py`: exit `0`
- `python3 scripts/check_doc_cpp_samples.py`: `39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED`
- `/usr/local/bin/python3 -m pytest scripts/tests/`: `377 passed in 1.91s`
- `cli.js validate` & `generate --check` on `uidesign/ssd1322-256x64/u8g2gl` and `sample-app/uidesign/ssd1322-256x64/u8g2gl`: `0 errors, 0 warnings`, up to date, `scrolling labels: not linked`
- `cmake --build tmp/render-build --target verify_all`: `16/16 frames PASSED` (`ASCII '|' glyph=present sep_x=[61,64) sep_lit=10 pipe_added_px=10`)
- `python3 scripts/run_web_tests.py`: `111 passed`
- `g++ -std=c++17 -fsyntax-only -Wall -Wextra` (`-UWITH_U8G2GL_INPUT` and `-DWITH_U8G2GL_INPUT`) on `U8G2GLDisplay.cpp`, `DiagnosticsScreen.cpp`, `U8G2GLFaultScreen.cpp`, `test_lifecycle.cpp`, `test_diagnostics.cpp`, `test_u8g2gl_input.cpp`: `0 errors, 0 warnings`
- `scripts/check_firmware_size.py` across all 6 built `.bin` targets: exact byte match to documented `.bin` sizes and free `KiB`
- `xtensa-esp32-elf-nm` / `xtensa-esp32s3-elf-nm` + `firmware.map` linked-section inspection across all 6 targets: `0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, `std::vector<BoardSnapshot>`, `std::vector<PendingControlCommand>`, and `WITH_U8G2GL_INPUT` handlers; `u8g2_font_helvR08_tr` = `1,041 B`; `u8g2_font_helvB14_tf` = `3,681 B` (preserved in `sample-app`)
- `git diff --check`: exit `0`; markdown links: `54/54` OK
