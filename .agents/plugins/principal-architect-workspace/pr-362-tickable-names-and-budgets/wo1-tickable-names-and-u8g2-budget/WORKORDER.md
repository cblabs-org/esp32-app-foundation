---
schema_version: 1
wo_id: WO-362.1
pr_id: PR-362
title: Add ITickable::getTickName(), override core tickables, and tune U8G2 budget
  (#362)
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- include/interfaces/ITickable.hpp
- modules/U8G2Display/U8G2Display.hpp
- modules/TimeManager/TimeManager.hpp
- modules/WifiManager/WifiManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/WebServer/WebServer.hpp
- test/test_unit/test_u8g2Display/test_module.cpp
forbidden_files:
- modules/Application/Application.hpp
- modules/Application/Application.cpp
- test/test_unit/test_application/test_application.cpp
- modules/WifiManager/WifiManager.cpp
- modules/WebServer/WebServer.cpp
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3.13 -m pytest
  scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 8543f40c8456f3bc02ab12fcd2815737b8208f4908da4f847deef9c417664f43
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - include/interfaces/ITickable.hpp
  - modules/U8G2Display/U8G2Display.hpp
  - modules/TimeManager/TimeManager.hpp
  - modules/WifiManager/WifiManager.hpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/WebServer/WebServer.hpp
  - test/test_unit/test_u8g2Display/test_module.cpp
  verification_summary: "check_newlib_printf: OK (0 violations); pytest scripts/tests/: 251 passed in 2.10s; doc_lint.py: exit 0; check_doc_cpp_samples.py: 38 files, 224 blocks, 50 contracts PASSED, 42 samples PASSED, 132 SKIPPED, 0 FAILED (9.47s). pa wo verify WO-362.1 exited 1 due to untracked sibling PA workspace files (left untouched)."
---

# WO-362.1 — Add ITickable::getTickName(), override core tickables, and tune U8G2 budget (#362)

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-362.1` inside `PR-362` (`prog-esp32dev-hardening`).

Your objective is to:
1. Add an optional, backwards-compatible `virtual const char* getTickName() const { return nullptr; }` method to `ITickable`.
2. Override `getTickName()` on all five core framework tickables in the Charter scope (`U8G2DisplayModule`, `TimeManager`, `WifiManager`, `OTAUpdateManager`, `WebServerManager`).
3. Raise the default `U8G2DisplayModule::getTickBudgetMs()` from `33` ms to `66` ms via a `#ifndef U8G2_TICK_BUDGET_MS` macro with a comment documenting the measured `esp32dev` hardware data from `stress3_pr358.json`.
4. Document the measured 224 ms one-time WiFi init tick in `WifiManager.hpp` comments (do NOT touch `WifiManager.cpp` or rewrite its state machine).
5. Update `test/test_unit/test_u8g2Display/test_module.cpp` to verify the new default budget (`66u`) and `getTickName()` (`"U8G2Display"`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit ONLY these):**
  - `include/interfaces/ITickable.hpp`
  - `modules/U8G2Display/U8G2Display.hpp`
  - `modules/TimeManager/TimeManager.hpp`
  - `modules/WifiManager/WifiManager.hpp`
  - `modules/OTAUpdateManager/OTAUpdateManager.hpp`
  - `modules/WebServer/WebServer.hpp`
  - `test/test_unit/test_u8g2Display/test_module.cpp`
- **Forbidden:** Do NOT edit `modules/Application/*`, `modules/WifiManager/WifiManager.cpp`, `modules/WebServer/WebServer.cpp`, or any file outside `allowed_files`.
- **Backwards compatibility:** `getTickName()` MUST remain non-pure virtual with inline default `return nullptr;`. Do NOT break downstream `ITickable` subclasses.
- **No raw `pio` CLI:** Do NOT invoke `pio`, `platformio`, or `esptool` commands (`04-mcp-tooling.md`). The PA will run `pio_test` and `pio_build` via MCP after your completion.
- **No branch/remote/PR git commands (`Rule R4`).** Leave untracked sibling PA workspace files and `.memory/` untouched.

## 3. Line-Item Instructions

1. **`include/interfaces/ITickable.hpp`:**
   - Update the file header `Exported Classes` bullet list to include `getTickName()`.
   - Add right after `getTickBudgetMs()`:
     ```cpp
     /**
      * @brief Optional human-readable name for diagnostics and budget warnings.
      *
      * Defaults to nullptr for backwards compatibility with existing ITickable
      * implementations. When nullptr (or empty), Application::tick() falls back
      * to printing the registration index and pointer address.
      *
      * @return Static null-terminated module name, or nullptr if unnamed.
      */
     virtual const char* getTickName() const { return nullptr; }
     ```
2. **`modules/U8G2Display/U8G2Display.hpp`:**
   - Directly below the `#ifndef U8G2_DISPLAY_TYPE` block (around line 185), add:
     ```cpp
     // ---------------------------------------------------------------------------
     // Default tick budget in ms — apps override this via build_flags
     // e.g. -DU8G2_TICK_BUDGET_MS=50
     // Measured on 160 MHz esp32dev (stress3_pr358.json, httpd isolated on CPU 0):
     // full-frame 256x64 SPI renders routinely take 34-64 ms (max 64 ms) under
     // HTTP load, causing 1,194 warnings in 4 min against a 33 ms budget. Default
     // of 66 ms (2x target frame interval) suppresses normal jitter while keeping
     // immediate 2x severe-spike visibility above 132 ms.
     // ---------------------------------------------------------------------------
     #ifndef U8G2_TICK_BUDGET_MS
     #define U8G2_TICK_BUDGET_MS 66 ///< Default tick budget (ms) for full-frame SPI renders
     #endif
     ```
   - Update `getTickBudgetMs()` to:
     ```cpp
     uint32_t getTickBudgetMs() const override { return U8G2_TICK_BUDGET_MS; } ///< Tuned for full-frame 256x64 SPI at 160 MHz (see U8G2_TICK_BUDGET_MS)
     const char* getTickName() const override { return "U8G2Display"; }
     ```
3. **`modules/TimeManager/TimeManager.hpp`:**
   - Directly below `void tick(uint32_t currentMillis) override;`, add:
     ```cpp
     const char* getTickName() const override { return "TimeManager"; }
     ```
4. **`modules/WifiManager/WifiManager.hpp`:**
   - Directly below `void tick(uint32_t currentMillis) override;`, add a brief doc comment noting the measured one-time 224 ms WiFi init tick from `stress3_pr358.json` (no AP state-machine rewrite per PR-362 scope), and add:
     ```cpp
     const char* getTickName() const override { return "WifiManager"; }
     ```
5. **`modules/OTAUpdateManager/OTAUpdateManager.hpp`:**
   - Directly below `void tick(uint32_t currentMillis) override;`, add:
     ```cpp
     const char* getTickName() const override { return "OTAUpdateManager"; }
     ```
6. **`modules/WebServer/WebServer.hpp`:**
   - Locate `void tick(uint32_t currentMillis) override;` in `WebServerManager` and directly below it add:
     ```cpp
     const char* getTickName() const override { return "WebServerManager"; }
     ```
7. **`test/test_unit/test_u8g2Display/test_module.cpp`:**
   - Update Test 6 (`GetTickBudgetMs_Returns33` -> `GetTickBudgetMs_Returns66`) to expect `66u` (and update its doc comment to explain the 66 ms full-frame 256×64 SPI budget default).
   - Add Test 7 (`GetTickName_ReturnsU8G2Display`) asserting `EXPECT_STREQ(display.getTickName(), "U8G2Display");`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command`:
   ```bash
   python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
   ```
2. Verify all edits are strictly inside `allowed_files` via `git status --short` and `git diff --stat`.
3. Do NOT run raw `pio` CLI. The PA will execute `pio_test` (`test_unit/test_u8g2Display`) and `pio_build` (`esp32dev`) via MCP tools after you report back.
4. Run `~/.local/bin/pa wo verify WO-362.1` to attempt verification receipt stamping and commit.
   - **Note on known `pa` quirks:** If `pa wo verify` flags untracked sibling PA workspace files (`pr-363-*/wo*`, `programme-esp32dev-hardening/`), do NOT touch or delete them — commit your changes cleanly with only `allowed_files` and this `WORKORDER.md`, and record `receipt_id: null` honestly in Part II. Also report the real commit SHA from `git log -n 1 --format=%H` (not `pa`'s off-by-one parent SHA).
5. Fill out Part II (`status`, `completion`, and `## Completion Report`) honestly and report back to the PA.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (host verification passed; `pio_test`/`pio_build` deferred to Tier 2 PA via MCP per `04-mcp-tooling.md`).
- **Receipt ID:** `null` (`~/.local/bin/pa wo verify WO-362.1` exited 1 solely because of untracked sibling PA workspace files: `.agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo1-precondition-log-dedup/WORKORDER.md`, `.agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo2-read-boot-log-reset-modes/WORKORDER.md`, `.agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md` — left untouched).
- **Files modified (all 7 `allowed_files`):**
  - `include/interfaces/ITickable.hpp`: Added `getTickName()` to header `Exported Classes` list and added non-pure virtual `virtual const char* getTickName() const { return nullptr; }` with Doxygen comment.
  - `modules/U8G2Display/U8G2Display.hpp`: Added `#ifndef U8G2_TICK_BUDGET_MS` defaulting to `66` with `stress3_pr358.json` rationale comment; updated `getTickBudgetMs()` to return `U8G2_TICK_BUDGET_MS`; added `getTickName()` returning `"U8G2Display"`.
  - `modules/TimeManager/TimeManager.hpp`: Added `getTickName()` returning `"TimeManager"`.
  - `modules/WifiManager/WifiManager.hpp`: Added doc comment noting the one-time 224 ms startup tick from `stress3_pr358.json` and added `getTickName()` returning `"WifiManager"`.
  - `modules/OTAUpdateManager/OTAUpdateManager.hpp`: Added `getTickName()` returning `"OTAUpdateManager"`.
  - `modules/WebServer/WebServer.hpp`: Added `getTickName()` returning `"WebServerManager"`.
  - `test/test_unit/test_u8g2Display/test_module.cpp`: Renamed Test 6 to `GetTickBudgetMs_Returns66` asserting `66u` and added Test 7 `GetTickName_ReturnsU8G2Display` asserting `"U8G2Display"`.
- **Verification output:**
  - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
  - `python3.13 -m pytest scripts/tests/`: `251 passed in 2.10s`
  - `python3 scripts/doc_lint.py`: exit 0
  - `python3 scripts/check_doc_cpp_samples.py`: `38` files, `224` blocks, `50 PASSED` contracts, `42 PASSED` samples, `132 SKIPPED`, `0 FAILED` (`9.47s`)
- **Commit SHA:** Reported in PA handoff message from `git log -n 1 --format=%H` (not self-referential inside the commit).
- **Pending PA MCP verification:** `pio_test(environment: "native", filter: "test_unit/test_u8g2Display")` and `pio_build(environment: "esp32dev")`.
