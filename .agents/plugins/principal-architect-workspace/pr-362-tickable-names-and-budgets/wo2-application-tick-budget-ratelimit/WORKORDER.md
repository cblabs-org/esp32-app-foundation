---
schema_version: 1
wo_id: WO-362.2
pr_id: PR-362
title: Name and rate-limit Application::tick() budget warnings with spike bypass (#362)
complexity: standard
depends_on:
- WO-362.1
status: COMPLETED
allowed_files:
- modules/Application/Application.hpp
- modules/Application/Application.cpp
- test/test_unit/test_application/test_application.cpp
forbidden_files:
- include/interfaces/ITickable.hpp
- modules/U8G2Display/U8G2Display.hpp
- modules/TimeManager/TimeManager.hpp
- modules/WifiManager/WifiManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/WebServer/WebServer.hpp
- test/test_unit/test_u8g2Display/test_module.cpp
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3.13 -m pytest
  scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 44512d8fffab78101b8c52578639854445b83d7f61a1a4555630390f1ac2b3ba
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - test/test_unit/test_application/test_application.cpp
  verification_summary: 'check_newlib_printf: OK (0 violations); pytest scripts/tests/: 251 passed in 2.19s; doc_lint.py: exit 0; check_doc_cpp_samples.py: 38 scanned, 224 blocks, 50 contracts PASSED, 42 samples PASSED, 132 SKIPPED, 0 FAILED (9.67s). pa wo verify WO-362.2 exited 1 due to untracked sibling PA workspace files (left untouched). pio_test/pio_build deferred to Tier 2 PA via MCP.'
---

# WO-362.2 — Name and rate-limit Application::tick() budget warnings with spike bypass (#362)

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-362.2` inside `PR-362` (`prog-esp32dev-hardening`), building on `WO-362.1` (`ITickable::getTickName()`).

Your objective is to:
1. Update `Application::tick()` budget-overrun warnings (`#ifndef NDEBUG`) to print `Module [<name>]` when `module->getTickName()` is non-null and non-empty, falling back to `Module [<i>] (<ptr>)` otherwise.
2. Rate-limit repeated budget-overrun warnings per module to at most once per `10000` ms (`TICK_BUDGET_LOG_INTERVAL_MS`), using wrap-around-safe unsigned subtraction, tracking suppressed occurrences, and printing `, <N> suppressed` on the next emitted warning when `N > 0`.
3. Bypass rate-limiting immediately for severe spikes when either:
   - `elapsedMs > 2 * budgetMs` (overflow-safe), OR
   - `state.hasLogged && elapsedMs > state.maxElapsedMs` (new all-time max overrun for that module).
   When bypassing rate-limiting, drain and include any accumulated `suppressedCount` and reset `lastLogMs` and `suppressedCount`.
4. Add thorough native unit tests in `test/test_unit/test_application/test_application.cpp`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit ONLY these):**
  - `modules/Application/Application.hpp`
  - `modules/Application/Application.cpp`
  - `test/test_unit/test_application/test_application.cpp`
- **Forbidden:** Do NOT edit any file outside `allowed_files`.
- **Zero heap allocation inside `tick()`:** Maintain `_tickBudgetStates` 1:1 with `_tickables` by pushing in `registerTickable()` and calling `shrink_to_fit()` in `_compactAndLock()`. Guard `TickBudgetLogState`, `TICK_BUDGET_LOG_INTERVAL_MS`, `_tickBudgetStates`, and their maintenance with `#ifndef NDEBUG` so release builds carry zero RAM/code overhead.
- **Newlib-nano printf safety:** Use `PRIu32`, `%s`, and `%p` only (no `%zu` or `%llu`).
- **Wrap-around safety:** Compute elapsed interval as `static_cast<uint32_t>(endMs - state.lastLogMs) >= TICK_BUDGET_LOG_INTERVAL_MS`.
- **Overflow safety:** Check `2 * budgetMs` as `(budgetMs <= (UINT32_MAX / 2u)) && (elapsedMs > (budgetMs * 2u))` (ensure `<cstdint>` is included if needed).
- **No raw `pio` CLI:** Do NOT invoke `pio`, `platformio`, or `esptool` commands (`04-mcp-tooling.md`). The PA will run `pio_test` and `pio_build` via MCP after your completion.
- **No branch/remote/PR git commands (`Rule R4`).** Leave untracked sibling PA workspace files and `.memory/` untouched.

## 3. Line-Item Instructions

1. **`modules/Application/Application.hpp`:**
   - Directly alongside `std::vector<ITickable*> _tickables;`, add (under `#ifndef NDEBUG`):
     ```cpp
     #ifndef NDEBUG
         struct TickBudgetLogState {
             bool     hasLogged       = false;
             uint32_t lastLogMs       = 0;
             uint32_t suppressedCount = 0;
             uint32_t maxElapsedMs    = 0;
         };
         static constexpr uint32_t TICK_BUDGET_LOG_INTERVAL_MS = 10000;
         std::vector<TickBudgetLogState> _tickBudgetStates; ///< Per-tickable budget warning rate-limit state (#362)
     #endif
     ```
2. **`modules/Application/Application.cpp`:**
   - Ensure `#include <cstdint>` is present for `UINT32_MAX` (if not already included transitively — add explicitly near the other standard headers).
   - In `Application::registerTickable(ITickable* module)`, right after `_tickables.push_back(module);`:
     ```cpp
     #ifndef NDEBUG
         _tickBudgetStates.push_back(TickBudgetLogState{});
     #endif
     ```
   - In `Application::_compactAndLock()`, right after `_tickables.shrink_to_fit();`:
     ```cpp
     #ifndef NDEBUG
         _tickBudgetStates.shrink_to_fit();
     #endif
     ```
   - In `Application::tick()`, replace the `#ifndef NDEBUG` tick loop body with:
     ```cpp
     #ifndef NDEBUG
         for (size_t i = 0; i < _tickables.size(); ++i) {
             auto* module = _tickables[i];
             uint32_t startMs = millis();
             module->tick(currentMillis);
             uint32_t endMs = millis();
             uint32_t elapsedMs = endMs - startMs;
             uint32_t budgetMs = module->getTickBudgetMs();
             if (elapsedMs > budgetMs) {
                 auto& state = _tickBudgetStates[i];
                 const bool intervalElapsed = !state.hasLogged ||
                     (static_cast<uint32_t>(endMs - state.lastLogMs) >= TICK_BUDGET_LOG_INTERVAL_MS);
                 const bool isDoubleBudget = (budgetMs <= (UINT32_MAX / 2u)) && (elapsedMs > (budgetMs * 2u));
                 const bool isNewMax = state.hasLogged && (elapsedMs > state.maxElapsedMs);
                 if (intervalElapsed || isDoubleBudget || isNewMax) {
                     const char* name = module->getTickName();
                     const uint32_t suppressed = state.suppressedCount;
                     if (name != nullptr && name[0] != '\0') {
                         if (suppressed > 0) {
                             ESP_LOGW(TAG, "Module [%s] tick budget exceeded: %" PRIu32 " ms (budget: %" PRIu32 " ms, %" PRIu32 " suppressed)",
                                      name, elapsedMs, budgetMs, suppressed);
                         } else {
                             ESP_LOGW(TAG, "Module [%s] tick budget exceeded: %" PRIu32 " ms (budget: %" PRIu32 " ms)",
                                      name, elapsedMs, budgetMs);
                         }
                     } else {
                         if (suppressed > 0) {
                             ESP_LOGW(TAG, "Module [%" PRIu32 "] (%p) tick budget exceeded: %" PRIu32 " ms (budget: %" PRIu32 " ms, %" PRIu32 " suppressed)",
                                      static_cast<uint32_t>(i), static_cast<const void*>(module), elapsedMs, budgetMs, suppressed);
                         } else {
                             ESP_LOGW(TAG, "Module [%" PRIu32 "] (%p) tick budget exceeded: %" PRIu32 " ms (budget: %" PRIu32 " ms)",
                                      static_cast<uint32_t>(i), static_cast<const void*>(module), elapsedMs, budgetMs);
                         }
                     }
                     state.hasLogged = true;
                     state.lastLogMs = endMs;
                     state.suppressedCount = 0;
                     if (elapsedMs > state.maxElapsedMs) {
                         state.maxElapsedMs = elapsedMs;
                     }
                 } else {
                     ++state.suppressedCount;
                 }
             }
         }
     #else
         for (auto* module : _tickables) {
             module->tick(currentMillis);
         }
     #endif
     ```
3. **`test/test_unit/test_application/test_application.cpp`:**
   - Reuse the existing `testing::internal::CaptureStdout()` / `countOccurrences()` helper style (added by PR-363 in lines 1260–1565) and `setMockMillis()`.
   - Add a `MockSlowTickable` helper that accepts `budget`, `name`, and `advanceMs` (and inside `tick()` calls `setMockMillis(millis() + advanceMs)`).
   - Add a `Test Group: Issue #362` section with unit tests verifying:
     1. `ITickable_DefaultTickName_ReturnsNullptr` — default `MockTickable::getTickName()` is `nullptr`.
     2. `CoreTickables_ExposeNames` — `app.getWifiManager().getTickName()` equals `"WifiManager"`, `app.getWebServerManager().getTickName()` equals `"WebServerManager"` (and check `OTAUpdateManager` / `TimeManager` only if already linkable without modifying build deps).
     3. `TickBudgetWarning_NamedModule_PrintsNameWithoutPointer` — emits `Module [FakeDisplay] tick budget exceeded: 40 ms (budget: 30 ms)` and does NOT print `(0x`.
     4. `TickBudgetWarning_UnnamedAndEmptyName_FallbackToIndexAndPointer` — `nullptr` and `""` both emit `Module [<index>] (0x...`.
     5. `TickBudgetWarning_RateLimitsAndReportsSuppressedCount` — first overrun emits immediately (no `suppressed` suffix); repeated identical overruns within 10 s are suppressed; at +9999 ms from `endMs` (post-`tick()`) still suppressed; at +10000 ms from `endMs` emits with exact `, <N> suppressed)`; next overrun resets counter.
     6. `TickBudgetWarning_RateLimitHandlesMillisWrapAround` — test across `0xFFFFF000u` -> `0x000017xx` 32-bit wrap-around (noting `lastLogMs` stores `endMs`, post-`tick()`).
     7. `TickBudgetWarning_PerModuleStateIsIndependent` — suppressing module A does not suppress module B's first overrun.
     8. `TickBudgetWarning_SevereSpikeAndNewMaxBypassRateLimit` —
        - New max (e.g., `40 ms` -> `45 ms` with `budget = 30 ms`, after 1 suppressed `40 ms` overrun) emits immediately with `1 suppressed`.
        - Double-budget spike (e.g., `elapsed = 61 ms > 2 * 30 ms`) emits immediately even when within 10 s, and a second `61 ms` spike also emits immediately because it exceeds `2 * budgetMs` (draining any suppressed count cleanly).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command`:
   ```bash
   python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
   ```
2. Verify all edits are strictly inside `allowed_files` via `git status --short` and `git diff --stat`.
3. Do NOT run raw `pio` CLI. The PA will execute `pio_test` (`test_unit/test_application`) and `pio_build` (`esp32dev`) via MCP tools after you report back.
4. Run `~/.local/bin/pa wo verify WO-362.2` to attempt verification receipt stamping and commit.
   - **Note on known `pa` quirks:** If `pa wo verify` flags untracked sibling PA workspace files (`pr-363-*/wo*`, `programme-esp32dev-hardening/`), do NOT touch or delete them — commit your changes cleanly with only `allowed_files` and this `WORKORDER.md`, and record `receipt_id: null` honestly in Part II. Also report the real commit SHA from `git log -n 1 --format=%H` (not `pa`'s off-by-one parent SHA).
5. Fill out Part II (`status`, `completion`, and `## Completion Report`) honestly and report back to the PA.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (host verification passed; `pio_test`/`pio_build` deferred to Tier 2 PA via MCP per `04-mcp-tooling.md`).
- **Receipt ID:** `null` (`~/.local/bin/pa wo verify WO-362.2` exited 1 solely because of untracked sibling PA workspace files: `.agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo1-precondition-log-dedup/WORKORDER.md`, `.agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo2-read-boot-log-reset-modes/WORKORDER.md`, `.agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md` — left untouched).
- **Files modified (all 3 `allowed_files`):**
  - `modules/Application/Application.hpp`: Added `#ifndef NDEBUG` `TickBudgetLogState`, `TICK_BUDGET_LOG_INTERVAL_MS = 10000`, and `_tickBudgetStates` vector alongside `_tickables`.
  - `modules/Application/Application.cpp`: Added explicit `#include <cstdint>` for `UINT32_MAX`; pushed `TickBudgetLogState{}` in `registerTickable()` and called `_tickBudgetStates.shrink_to_fit()` in `_compactAndLock()` under `#ifndef NDEBUG`; updated `Application::tick()` budget warning loop to print `Module [<name>]` when non-null and non-empty (falling back to `Module [<i>] (<ptr>)`), rate-limit repeated overruns to once per `10000` ms using wrap-around-safe unsigned subtraction against `endMs`, emit `, <N> suppressed` when draining suppressed occurrences, and bypass rate-limiting immediately on overflow-safe `elapsedMs > 2 * budgetMs` or `state.hasLogged && elapsedMs > state.maxElapsedMs`.
  - `test/test_unit/test_application/test_application.cpp`: Added `MockSlowTickable`, `ApplicationTickBudgetLogTest` fixture, and 8 unit tests under `Test Group: Issue #362` covering default `getTickName()` (`nullptr`), core tickable names (`WifiManager`, `WebServerManager`), named vs. fallback (`nullptr` and `""`) formatting, 10 s rate-limiting + suppressed count + reset (+9999/+10000 ms relative to `endMs`), 32-bit `millis()` wrap-around, per-module independence, and new-max / double-budget spike bypass draining suppressed counts.
- **Verification output:**
  - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
  - `python3.13 -m pytest scripts/tests/`: `251 passed in 2.19s`
  - `python3 scripts/doc_lint.py`: exit 0
  - `python3 scripts/check_doc_cpp_samples.py`: `38` files, `224` blocks, `50 PASSED` contracts, `42 PASSED` samples, `132 SKIPPED`, `0 FAILED` (`9.67s`)
- **Commit SHA:** Reported in PA handoff message from `git log -n 1 --format=%H` (not self-referential inside the commit).
- **Pending PA MCP verification:** `pio_test(environment: "native", filter: "test_unit/test_application")` and `pio_build(environment: "esp32dev")`.
