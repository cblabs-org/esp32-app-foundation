---
schema_version: 1
wo_id: WO-383.3
pr_id: PR-383
title: Replace std::vector/std::string snapshot and control-queue buffers with zero-heap
  fixed arrays in U8G2GLDisplay
complexity: standard
depends_on:
- WO-383.2
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/U8G2GLDisplay.hpp
- modules/U8G2GLDisplay/U8G2GLDisplay.cpp
- test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
forbidden_files:
- modules/U8G2GLDisplay/README.md
- modules/U8G2GLDisplay/screens/**
- uidesign/**
- sample-app/**
- platformio.ini
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && git diff --check &&
  ! grep -n '#include <string>' modules/U8G2GLDisplay/U8G2GLDisplay.hpp && ! grep
  -nE 'std::string|std::vector<(BoardSnapshot|PendingControlCommand)>' modules/U8G2GLDisplay/U8G2GLDisplay.hpp
  modules/U8G2GLDisplay/U8G2GLDisplay.cpp && for flag in -UWITH_U8G2GL_INPUT -DWITH_U8G2GL_INPUT;
  do g++ -std=c++17 -fsyntax-only $flag -DUNIT_TEST -DWITH_OTA -DWITH_TIME -DWITH_AUDIT
  -DWITH_BLE -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE -DWITH_DISPLAY_U8G2GL
  -DBUILD_VERSION=\"0.0.0-native\" -DBOARD_ID=\"native\" -DBOARD_HEADER=\"hardware/native/board.h\"
  -DARDUINO=100 -I test/stubs/platform -I .pio/libdeps/native/googletest/googletest/include
  -I .pio/libdeps/native/U8g2/src -I .pio/libdeps/native/U8g2/src/clib -I .pio/libdeps/native/u8g2gl/src
  -I .pio/libdeps/native/ArduinoJson/src -I uidesign/ssd1322-256x64/u8g2gl/generated
  -I include -I modules -I modules/U8G2GLDisplay -I modules/Application -I modules/ConfigManager
  -I modules/EventBus -I modules/MCPServer -I modules/WifiManager -I modules/AuthManager
  -I modules/KeyManager -I modules/DataManager -I modules/PreconditionEngine -I modules/WebServer
  -I lib/LogPipeline -I lib/Redactor -I lib/ConfigManifest -I lib/DeviceCrypto -I
  lib/OtaBootState -I test/test_unit/test_u8g2glDisplay -I hardware -I hardware/_common
  -I . modules/U8G2GLDisplay/U8G2GLDisplay.cpp test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  || exit 1; done
max_attempts: 5
max_structural_failures: 2
spec_hash: 639e2666521bc2363785cfaa2ce4e333cab9e3c01c8733733266f45f1649e6e0
completion: null
---

# WO-383.3 — Replace std::vector/std::string snapshot and control-queue buffers with zero-heap fixed arrays in U8G2GLDisplay

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing **Quick-Win 3** (target `~-1.5 to -2.0 KB` flash reclamation): eliminate `std::vector<BoardSnapshot>`, `std::string` (`BoardSnapshot::name`, `DisplayStatusSnapshot::activeBoard`), and `std::vector<PendingControlCommand>` in `modules/U8G2GLDisplay/U8G2GLDisplay.{hpp,cpp}` in favor of zero-heap fixed `std::array` and fixed `char[]` buffers, while preserving exact `/api/display/*` & MCP JSON responses, mutex ordering, `WITH_U8G2GL_INPUT`-off zero overhead, and adding comprehensive boundary/overflow unit tests in `test_lifecycle.cpp`.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `modules/U8G2GLDisplay/U8G2GLDisplay.cpp`, `test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp` ONLY (plus Part II of this `WORKORDER.md`).
- **Preserve exact REST & MCP contracts:** Identical JSON keys, types, values, and HTTP status codes for `/api/display/status`, `/api/display/boards`, `/api/display/show`, `/api/display/flip`, `/api/display/sleep`, `/api/display/interval`, `/api/display/clockFontSize`, `display_status`, and `display_control`.
- **Preserve stack safety & mutex ordering:** Never nest `_statusMutex`, `_pendingEventMutex`, or `_frameSnapshotMutex`. Keep `DisplayStatusSnapshot` compact (without the 16-entry board array embedded inside it) so `/api/display/status` and MCP `display_status` copy only scalar fields + `activeBoard[32]` (~72 B) onto HTTP/MCP task stacks.
- **Preserve `WITH_U8G2GL_INPUT`-off zero overhead:** Keep all input members, subscriptions, and `u8g2gl_dispatch()` strictly inside `#ifdef WITH_U8G2GL_INPUT`.
- **Remove `#include <string>` from `U8G2GLDisplay.hpp`** and make `#include <array>` unconditional in `U8G2GLDisplay.hpp`.
- **Forbidden:** Never run `git checkout`, `git push`, `git branch`, `pio`, or modify files outside `allowed_files`.

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/U8G2GLDisplay.hpp`:**
   - Remove `#include <string>`.
   - Move `#include <array>` outside `#ifdef WITH_U8G2GL_INPUT` so it is included unconditionally.
   - Add public `static constexpr` bounds on `U8G2GLDisplayModule`:
     ```cpp
     static constexpr size_t MAX_SNAPSHOT_BOARDS = 16;
     static constexpr size_t BOARD_NAME_CAPACITY = 32;
     static constexpr size_t MAX_PENDING_CONTROL_COMMANDS = 16;
     ```
   - Pack `PendingControlCommand` cleanly (`unsigned long` fields first, then `int showIndex`, then `ControlAction`, `uint8_t`, and `bool` fields) preserving all default initializers.
   - Update `BoardSnapshot`:
     ```cpp
     struct BoardSnapshot {
         int index = 0;
         char name[BOARD_NAME_CAPACITY] = {};
         bool isActive = false;
         bool isExpired = false;
     };
     ```
   - Update `DisplayStatusSnapshot`:
     - Replace `std::string activeBoard = "none";` with `char activeBoard[BOARD_NAME_CAPACITY] = "none";`.
     - Remove `std::vector<BoardSnapshot> boards;` from `DisplayStatusSnapshot`; store board snapshots separately alongside `_statusSnapshot` under the same `_statusMutex`:
       ```cpp
       mutable std::mutex _statusMutex;
       DisplayStatusSnapshot _statusSnapshot;
       std::array<BoardSnapshot, MAX_SNAPSHOT_BOARDS> _boardSnapshots{};
       size_t _boardSnapshotCount = 0;
       ```
   - Replace `std::vector<PendingControlCommand> _pendingControlQueue;` with:
     ```cpp
     std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS> _pendingControlQueue{};
     size_t _pendingControlCount = 0;
     ```
   - Declare private helper:
     `static void _copyBoundedString(char* dst, size_t dstSize, const char* src, const char* fallback = "");`

2. **`modules/U8G2GLDisplay/U8G2GLDisplay.cpp`:**
   - Remove the duplicate `#include <array>` inside `#ifdef WITH_U8G2GL_INPUT` (now unconditionally provided by `U8G2GLDisplay.hpp`). Note `#include <algorithm>` remains inside `#ifdef WITH_U8G2GL_INPUT`, so use a ternary bound (not `std::min`) in `_drainPendingEvents()` so the default `-UWITH_U8G2GL_INPUT` build compiles cleanly.
   - Implement `_copyBoundedString()`: guard `if (dst == nullptr || dstSize == 0) { return; }`, resolve `effective = (src != nullptr) ? src : ((fallback != nullptr) ? fallback : "")`, and copy using `strnlen(effective, dstSize - 1)` + `memcpy(dst, effective, len)` + `dst[len] = '\0'` (avoiding Xtensa GCC `-Wstringop-truncation` warnings).
   - Update `_enqueueControlCommand(const PendingControlCommand& cmd)`:
     - Under `_pendingEventMutex`, set `bool dropped = false;`; if `_pendingControlCount >= MAX_PENDING_CONTROL_COMMANDS`, set `dropped = true;` else store `_pendingControlQueue[_pendingControlCount++] = cmd;`.
     - **Release `_pendingEventMutex` BEFORE logging or setting the atomic:** if `dropped`, call `ESP_LOGW(TAG, "Pending control command queue full (%u) — dropping command", static_cast<unsigned>(MAX_PENDING_CONTROL_COMMANDS));` and return; otherwise call `_pendingControl.store(true, std::memory_order_release);`.
   - Update `_drainPendingEvents()` control-queue drain:
     - Copy up to `MAX_PENDING_CONTROL_COMMANDS` entries from `_pendingControlQueue` into a stack `std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS> commands{};` with `size_t count = (_pendingControlCount < MAX_PENDING_CONTROL_COMMANDS) ? _pendingControlCount : MAX_PENDING_CONTROL_COMMANDS;`, reset `_pendingControlCount = 0`, release `_pendingEventMutex`, then process `0..count-1` preserving all existing semantics and persistence logic.
   - Update `_syncStatusSnapshot()`:
     - Populate `_statusSnapshot.activeBoard` using `_copyBoundedString(_statusSnapshot.activeBoard, sizeof(_statusSnapshot.activeBoard), activeName, "none");`.
     - Populate `_boardSnapshots[0..outIdx-1]` for non-null screens up to `MAX_SNAPSHOT_BOARDS` (if `count > static_cast<int>(MAX_SNAPSHOT_BOARDS)`, stop filling `_boardSnapshots` once `outIdx == MAX_SNAPSHOT_BOARDS`; keep `_statusSnapshot.boardCount = count` for carousel count parity).
     - Copy each screen name via `_copyBoundedString(entry.name, sizeof(entry.name), name, "");`.
     - Compute `entry.isActive = (i == activeIdx && _modal == nullptr && _baseScreen == nullptr && !_screensaver.isActive());` so `isActive` stays consistent with `visibleScreen()` when screensaver is active.
     - Set `_boardSnapshotCount = outIdx;`.
   - Update HTTP routes and MCP `display_status` (**CRITICAL ArduinoJson v7 safety:** ALWAYS cast `char[N]` fields with `static_cast<const char*>(...)` when assigning to `JsonDocument`/`JsonObject`! ArduinoJson v7's `StringAdapter<const char(&)[N]>` treats array references as `isStatic = true` zero-copy pointers of length `N-1`, which would dangle on stack-local copies and include trailing NULs; `static_cast<const char*>` forces a safe `strlen` copy):
     - `GET /api/display/status`: copy `_statusSnapshot` under `_statusMutex`, set `doc["activeBoard"] = static_cast<const char*>(snap.activeBoard);`.
     - `GET /api/display/boards`: under `_statusMutex`, read `boardCount = (_boardSnapshotCount < MAX_SNAPSHOT_BOARDS) ? _boardSnapshotCount : MAX_SNAPSHOT_BOARDS;` and copy only entries `0..boardCount-1` into local `std::array<BoardSnapshot, MAX_SNAPSHOT_BOARDS> boards{};`, release `_statusMutex`, iterate `0..boardCount-1`, and set `entry["name"] = static_cast<const char*>(boards[i].name);`.
     - `POST /api/display/show`: read `int boardCount = 0;` from `_statusSnapshot.boardCount` under `_statusMutex`; reject `idx < 0 || idx >= boardCount` with HTTP 400 `{"error":"Index out of range"}`.
     - MCP `display_status`: copy `_statusSnapshot` under `_statusMutex`, set `result["activeBoard"] = static_cast<const char*>(snap.activeBoard);`.

3. **`test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp`:**
   - Add unit tests (using `PsychicHttpServer` stub from `PsychicHttp.h` and `MCPToolRegistry`; stack-allocate any local `PsychicRequest` subclass since `PsychicRequest` has no virtual destructor in the stub) verifying:
     1. **`FixedBoardSnapshotBoundsAndNameTruncation`**: register `MAX_SNAPSHOT_BOARDS + 2` fake screens with the 48-char long name on **screen index 0** (so both `boards[0].name` and `activeBoard` truncation are exercised), clear boot modal, tick, invoke `GET /api/display/boards`, `GET /api/display/status`, and MCP `display_status`. Assert `/api/display/boards` returns exactly `MAX_SNAPSHOT_BOARDS` entries, `boards[0].name` and `activeBoard` are safely truncated to `BOARD_NAME_CAPACITY - 1` characters with exact length `31` (no embedded NULs), `boardCount == MAX_SNAPSHOT_BOARDS + 2`, `isActive` is `true` only for index 0 (and `false` when screensaver is active), and `POST /api/display/show` accepts `0` and `MAX_SNAPSHOT_BOARDS + 1` (HTTP 200) and rejects `-1` and `MAX_SNAPSHOT_BOARDS + 2` (HTTP 400).
     2. **`FixedControlQueueOverflowDropsExcessSafely`**: enqueue `MAX_PENDING_CONTROL_COMMANDS + 4` commands via MCP `display_control` before calling `tick()` (e.g., setting brightness `1..16` for the first `MAX_PENDING_CONTROL_COMMANDS` commands and `200..203` for the 4 overflow commands). Assert on `tick()` that the first `MAX_PENDING_CONTROL_COMMANDS` commands executed (final brightness == `16`, overflow `200..203` dropped cleanly), and a subsequent command after drain (brightness `123`) executes normally on the next `tick()`.
   - Ensure `#include <PsychicHttp.h>` is included cleanly in `test_lifecycle.cpp` and no new warnings are introduced.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `verification_command` and verify exit code 0. (Note: Tier 2 PA will run `pio_test` (`native`, `native_ha`) and host `g++ -DWITH_U8G2GL_INPUT` immediately upon completion.)
2. Call `pa_wo_verify(wo_id: "WO-383.3", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` to stamp the cryptographic receipt and commit.
3. Fill in `## Completion Report` with files changed, design details, and any observations.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Files Modified (strictly within `allowed_files`)
- `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`:
  - Removed `#include <string>`; moved `#include <array>` outside `#ifdef WITH_U8G2GL_INPUT` so it is unconditional.
  - Added public `static constexpr` bounds: `MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`.
  - Packed `PendingControlCommand` (`unsigned long` fields first, then `int showIndex`, then `ControlAction`, `uint8_t`, and `bool` fields) preserving all default initializers.
  - Replaced `std::string` in `BoardSnapshot::name` and `DisplayStatusSnapshot::activeBoard` with fixed `char[BOARD_NAME_CAPACITY]`.
  - Removed `std::vector<BoardSnapshot> boards` from `DisplayStatusSnapshot` and stored `std::array<BoardSnapshot, MAX_SNAPSHOT_BOARDS> _boardSnapshots{}` + `size_t _boardSnapshotCount = 0` separately under `_statusMutex`.
  - Replaced `std::vector<PendingControlCommand> _pendingControlQueue` with `std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS> _pendingControlQueue{}` + `size_t _pendingControlCount = 0`.
  - Declared private static helper `_copyBoundedString()`.
- `modules/U8G2GLDisplay/U8G2GLDisplay.cpp`:
  - Removed duplicate `#include <array>` inside `#ifdef WITH_U8G2GL_INPUT`.
  - Implemented `_copyBoundedString()` using `strnlen` + `memcpy` + explicit `'\0'` terminator.
  - Updated `_enqueueControlCommand()` to bound writes to `MAX_PENDING_CONTROL_COMMANDS` and release `_pendingEventMutex` before calling `ESP_LOGW(...)` on queue overflow or setting `_pendingControl`.
  - Updated `_drainPendingEvents()` to drain into a stack `std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS>` using a ternary bound (no `std::min` dependency under `-UWITH_U8G2GL_INPUT`) and reset `_pendingControlCount = 0`.
  - Updated `_syncStatusSnapshot()` to fill `_statusSnapshot.activeBoard` and `_boardSnapshots[0..outIdx-1]` via `_copyBoundedString()`, preserve `_statusSnapshot.boardCount = count`, and gate `entry.isActive` on `!_screensaver.isActive()`.
  - Updated `GET /api/display/status`, `GET /api/display/boards`, `POST /api/display/show`, and MCP `display_status` to use fixed arrays, read `_statusSnapshot.boardCount` for `/api/display/show` bounds, and cast all `char[N]` fields with `static_cast<const char*>(...)` for ArduinoJson v7 copy safety.
- `test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp`:
  - Included `<PsychicHttp.h>` and added stack-allocated `LocalBodyPsychicRequest` and `FakeNamedScreen` helpers.
  - Added `LifecycleTest.FixedBoardSnapshotBoundsAndNameTruncation` (18 screens, 48-char name on index 0 truncated to 31 chars with no embedded NULs across `/api/display/boards`, `/api/display/status`, and MCP `display_status`; `boards.size() == 16`; `boardCount == 18`; `isActive` parity including screensaver-active; `/api/display/show` boundary validation for `0`, `17`, `-1`, `18`).
  - Added `LifecycleTest.FixedControlQueueOverflowDropsExcessSafely` (16 valid brightness updates + 4 overflow commands dropped cleanly, draining to brightness `16`, followed by post-drain brightness `123`).

### Verification Results
- **`verification_command` (exit code `0`):**
  - `python3 scripts/check_newlib_printf.py`: `check_newlib_printf: OK (0 violations)`
  - `git diff --check`: clean (0 errors)
  - `! grep -n '#include <string>' modules/U8G2GLDisplay/U8G2GLDisplay.hpp`: passed
  - `! grep -nE 'std::string|std::vector<(BoardSnapshot|PendingControlCommand)>' modules/U8G2GLDisplay/U8G2GLDisplay.hpp modules/U8G2GLDisplay/U8G2GLDisplay.cpp`: passed
  - Dual `g++ -std=c++17 -fsyntax-only` (`-UWITH_U8G2GL_INPUT` and `-DWITH_U8G2GL_INPUT`) on `U8G2GLDisplay.cpp` and `test_lifecycle.cpp`: passed (exit code `0`, 0 new warnings).
- **Direct host GTest execution (`test_lifecycle.cpp`):**
  - Compiled and ran all 7 tests in `LifecycleTest`: `[  PASSED  ] 7 tests.` (including `FixedBoardSnapshotBoundsAndNameTruncation` and `FixedControlQueueOverflowDropsExcessSafely`; temporary binary removed after run).

### Receipt & Commit Status
- `/Users/mcneillm/.local/bin/pa wo verify WO-383.3` exited with code `1` solely due to pre-existing unrelated dirty/untracked files outside `allowed_files` (`pr-144..pr-380`, `programme-u8g2gl-display/PROGRAM.md`, and `.memory/**`).
- No pre-existing unrelated files were touched, no receipt was fabricated, and no git commit was created; changes remain cleanly applied to the 3 `allowed_files` plus this `Completion Report` for Tier 2 PA review and commit.
