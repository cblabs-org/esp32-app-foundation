---
schema_version: 1
charter:
  pr_id: PR-383
  programme_id: prog-u8g2gl-display
  slug: pr-383-u8g2gl-flash-quick-wins
  title: 'perf(display): reclaim ~4 KB flash in U8G2GLDisplay (dots mode, helvR08_tr,
    fixed snapshot/control arrays)'
  branch: feat/pr-383-u8g2gl-flash-quick-wins
  base_branch: feat/pr-382-u8g2gl-input-docs-and-cleanup
  depends_on:
  - PR-382
  allowed_modules:
  - uidesign/ssd1322-256x64/u8g2gl/
  - sample-app/uidesign/ssd1322-256x64/u8g2gl/
  - modules/U8G2GLDisplay/
  - test/test_unit/test_u8g2glDisplay/
  - test/test_unit/test_mcpServer/
  - test/render/
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3
    scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/
    && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate
    uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl
  charter_locked: true
  charter_hash: 2379111d4cc8fb4ca5238879b7325b2b0666f4e6e134b479f59d817824844051
status: APPROVED
approved_at: '2026-12-25T19:00:16.101110Z'
github_pr: null
work_orders:
- id: WO-383.1
  slug: wo1-uidesign-dots-and-helvr08-tr
  title: Switch U8G2GL XML screens to dots mode and u8g2_font_helvR08_tr and regenerate
    both UI projects
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-383.2
  slug: wo2-screens-render-and-stubs
  title: Switch FaultScreen to helvR08_tr, DiagnosticsScreen to ASCII pipe separator,
    update stubs and render harness
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-383.3
  slug: wo3-fixed-snapshot-and-control-arrays
  title: Replace std::vector/std::string snapshot and control-queue buffers with zero-heap
    fixed arrays in U8G2GLDisplay
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-383.4
  slug: wo4-docs-and-changelog-sync
  title: Sync U8G2GLDisplay README, ADR, framework-expert skill, and CHANGELOG with
    measured PR-383 flash savings
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
---

# PR-383 — perf(display): reclaim ~4 KB flash in U8G2GLDisplay (dots mode, helvR08_tr, fixed snapshot/control arrays)

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-04`** (follow-on flash optimization PR stacked on `PR-382` @ `d52a7ee2`, user-approved).
> Leaves `PR-380`, `PR-381`, and `PR-382` untouched at `AUDIT_APPROVED`.

### Scope & Goals (3 Framework-Side Flash Quick-Wins, `~3.8–4.5 KB` Target Reclamation)
1. **Unlink `u8g2gl_scroll_label.cpp.o` (`-1,133 B`):**
   - Change `long_mode="scroll"` → `long_mode="dots"` on `sys_error_message` (`screen_sys_error.xml`) and `sys_gate_help` (`screen_sys_gate_helper.xml`) in **both** `uidesign/ssd1322-256x64/u8g2gl/` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/`.
   - Regenerate committed `generated/` deterministically for both UI projects.
2. **Switch `u8g2_font_helvR08_tf` → `u8g2_font_helvR08_tr` (`-1,139 B`):**
   - Update `globals.xml` (including `weather_cond_style` in `sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml`), `screen_sys_ota.xml`, and `screen_sys_screensaver.xml` in both root and `sample-app` `uidesign/`, keeping `u8g2_font_helvB14_tf` in `sample-app` for `°C`.
   - Update `modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp:59` to `u8g2_font_helvR08_tr`.
   - Update `modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp` separator from UTF-8 middle dot `"\xC2\xB7"` to ASCII `" | "` (plus its file-header comment).
   - Update `test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp`, native stubs (`test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c` and `test/test_unit/test_mcpServer/u8g2_native_stubs.c`), and `test/render/main.cpp` (replacing middle-dot glyph/pixel check with ASCII `" | "` separator check).
   - Regenerate committed `generated/` deterministically for both UI projects.
3. **Eliminate `std::vector`/`std::string` Snapshot & Control-Queue Bloat (`~-1.5 to -2.0 KB`):**
   - In `modules/U8G2GLDisplay/U8G2GLDisplay.{hpp,cpp}`, replace `std::vector<BoardSnapshot>` (with `std::string`), `std::string activeBoard`, and `std::vector<PendingControlCommand>` with fixed zero-heap `std::array` + fixed `char[]` buffers (sized cleanly to `U8G2GLCarouselEngine::MAX_SCREENS` / `16`).
   - Preserve identical `/api/display/*` and MCP JSON contracts and `WITH_U8G2GL_INPUT`-off zero-overhead discipline.
4. **Verify Exact Flash Savings & Sync Docs:**
   - Rebuild `esp32dev`, `esp32dev_ota`, `esp32s3nano`, `sample-app` (`esp32dev`, `esp32dev_all_on`), and `template-app` (`esp32dev`).
   - Confirm `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf` are completely absent from `.pio/build/esp32dev/firmware.map`.
   - Run `pio_test` (`native`, `native_ha`) + `test/render/` (`verify_all`) + `python3 scripts/run_web_tests.py`.
   - Update exact post-optimization footprint figures and font/separator details in `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`, and `CHANGELOG.md`.

### Explicit Non-Goals
- **DO NOT** modify `sample-app/sdkconfig.defaults.esp32dev_all_on`.
- **DO NOT** add duplicate PlatformIO `[env:*]` targets.
- **DO NOT** flash hardware (`.agents/rules/03-versioning.md` gate remains with the human).
- **DO NOT** modify `PR-380`, `PR-381`, or `PR-382` branches or commits.
- **DO NOT** touch `u8g2_font_helvB14_tf` in `sample-app`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Contracts (from `PR-382` @ `d52a7ee2`)
- Preserves all 6 `U8G2GLDisplayModule` interfaces, `IConfigurable` `"display"` schema v3 parity, `WITH_U8G2GL_INPUT` opt-in guard (zero overhead when off), and all `/api/display/*` and MCP JSON schemas (bounded fixed buffers must truncate safely with null termination and return deterministic behavior on queue full).
- Preserves `cblabs-org/u8g2gl#f1882b87f2130c83ea78afe9b7428ec49813d73a` pin and schema `0.7` / runtime `0.29.8` compatibility.

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_build`, `pio_test`, `pio_size_report`) — never raw `pio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/ && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl`
  - Plus `pio_test` (`native`, `native_ha`), `test/render/` (`verify_all`), `python3 scripts/run_web_tests.py`, the 6 firmware builds above, and `.pio/build/esp32dev/firmware.map` absence check for `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf`.

## 3. Implementation Plan & Work Order Breakdown

### Execution Strategy & Single-Writer Partition

`PR-383` decomposes into four strictly disjoint, sequentially stacked Work Orders with a mandatory Tier 2 PA hardware-target build/measurement gate between `WO-383.3` and `WO-383.4`:

| WO ID | Slug | Complexity | Dependencies | Exclusive `allowed_files` | Purpose |
|---|---|---|---|---|---|
| `WO-383.1` | `wo1-uidesign-dots-and-helvr08-tr` | `standard` | `[]` | `uidesign/ssd1322-256x64/u8g2gl/**`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/**` | Quick-Win 1 (`long_mode="dots"` on `sys_error_message` and `sys_gate_help`) + Quick-Win 2 (`u8g2_font_helvR08_tf` → `u8g2_font_helvR08_tr`, keeping `u8g2_font_helvB14_tf` in `sample-app`) + deterministic regeneration and `--check`. |
| `WO-383.2` | `wo2-screens-render-and-stubs` | `standard` | `[WO-383.1]` | `modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp`, `modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp`, `test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp`, `test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c`, `test/test_unit/test_mcpServer/u8g2_native_stubs.c`, `test/render/main.cpp` | Quick-Win 2 C++/test/render updates: `U8G2GLFaultScreen` font switch, `DiagnosticsScreen` ASCII `" | "` separator, native stub cleanup, unit test updates, and `test/render/main.cpp` ASCII pipe pixel verification (`verify_all`). |
| `WO-383.3` | `wo3-fixed-snapshot-and-control-arrays` | `standard` | `[WO-383.2]` | `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `modules/U8G2GLDisplay/U8G2GLDisplay.cpp`, `test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp` | Quick-Win 3: replace `std::vector<BoardSnapshot>` (with `std::string`), `std::string activeBoard`, and `std::vector<PendingControlCommand>` with zero-heap `std::array` + fixed `char[32]` buffers; split compact `DisplayStatusSnapshot` from `_boardSnapshots` to save HTTP/MCP task stack; drop `#include <string>`; add bounds/overflow/HTTP contract unit tests. |
| *(PA Gate)* | *6-Target Build & Measurement Gate* | *(PA)* | *after `WO-383.3`* | *(read-only measurements written to `tmp/pr-383-measurements.md`)* | Run `pio_build` on all 6 required targets, `scripts/check_firmware_size.py`, `.pio/build/esp32dev/firmware.map` absence check (`0 B` `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf`), `pio_test` (`native`, `native_ha`), host `g++ -DWITH_U8G2GL_INPUT`, `verify_all`, and `scripts/run_web_tests.py`. |
| `WO-383.4` | `wo4-docs-and-changelog-sync` | `standard` | `[WO-383.3]` | `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`, `CHANGELOG.md` | Sync exact measured post-optimization Flash/RAM numbers (binary `KiB` and decimal `KB`), `u8g2_font_helvR08_tr`, `" | "` separator, `dots` mode (zero `scroll_label`), and zero-heap fixed snapshot/control arrays from `tmp/pr-383-measurements.md`. |

### Architectural Invariants Enforced by Plan
1. **Stack-Safe Snapshot Separation:** Keeping scalar status fields + `char activeBoard[32]` in `DisplayStatusSnapshot` (~72 B) and storing `std::array<BoardSnapshot, 16> _boardSnapshots` + `size_t _boardSnapshotCount` as separate `_statusMutex`-guarded members ensures `GET /api/display/status` and MCP `display_status` copy only ~72 B onto HTTP/MCP stacks while `GET /api/display/boards` copies only the 16-entry board array (640 B).
2. **Exact JSON & Mutex Parity:** All `/api/display/*` and MCP JSON keys and HTTP status codes remain unchanged. `_statusMutex`, `_pendingEventMutex`, and `_frameSnapshotMutex` are never nested. `entry.isActive` also checks `!_screensaver.isActive()` to stay consistent with `visibleScreen()`.
3. **Zero Overhead When `WITH_U8G2GL_INPUT` Is Off:** `#include <array>` becomes unconditional in `U8G2GLDisplay.hpp`; `#include <string>` is removed; all input members, subscriptions, and `u8g2gl_dispatch()` remain strictly `#ifdef WITH_U8G2GL_INPUT`.
4. **No Untouched Target/Config Drift:** `sample-app/sdkconfig.defaults.esp32dev_all_on`, `platformio.ini`, `hardware/`, `u8g2_font_helvB14_tf` (`°C`), and `PR-380..PR-382` remain untouched.

## 4. Outcome & Session Log
