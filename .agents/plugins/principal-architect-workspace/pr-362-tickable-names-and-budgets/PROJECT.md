---
schema_version: 1
charter:
  pr_id: PR-362
  programme_id: prog-esp32dev-hardening
  slug: pr-362-tickable-names-and-budgets
  title: 'feat(app,display): add optional ITickable::tickName(), rate-limit budget
    logs, and tune U8G2 budget (Resolves #362)'
  branch: feat/pr-362-tickable-names-and-budgets
  base_branch: feat/pr-363-dx-and-log-noise
  depends_on:
  - PR-363
  allowed_modules:
  - include/interfaces/ITickable.hpp
  - modules/Application/
  - modules/U8G2Display/
  - modules/TimeManager/
  - modules/WifiManager/
  - modules/OTAUpdateManager/
  - modules/WebServer/
  - test/stubs/
  - test/test_unit/test_application/
  - test/test_unit/test_u8g2Display/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  charter_locked: true
  charter_hash: 157b6fa43ad0f017df67a9fd39034a56d0674fd2754f0212ce9f2c8ce5bd51bb
status: AUDIT_APPROVED
approved_at: '2026-12-20T10:23:39.290643Z'
github_pr: null
work_orders:
- id: WO-362.1
  slug: wo1-tickable-names-and-u8g2-budget
  title: Add ITickable::getTickName(), override core tickables, and tune U8G2 budget
    (#362)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 87c29bced0f2c5b7c74345bb3529ea5c3fe830a3
- id: WO-362.2
  slug: wo2-application-tick-budget-ratelimit
  title: Name and rate-limit Application::tick() budget warnings with spike bypass
    (#362)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 9942188a1cfba0ecbed3fe0c3852ece4ff20ca93
---

# PR-362 — feat(app,display): add optional ITickable::tickName(), rate-limit budget logs, and tune U8G2 budget (Resolves #362)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issue Resolved:** `#362` (tickable budget overruns on `esp32dev` and unnamed raw-pointer warnings).

### Goals
1. **Optional `ITickable::getTickName()` (`include/interfaces/ITickable.hpp`):**
   - Add virtual method `virtual const char* getTickName() const { return nullptr; }` (purely additive, backwards-compatible default so downstream consumer `ITickable` subclasses keep compiling unchanged — note check `test/stubs/` or mocks only if needed).
   - Override `getTickName()` on core framework tickables in `allowed_modules` (`U8G2Display`, `TimeManager`, `WifiManager`, `OTAUpdateManager`, `WebServer`).
2. **Named, rate-limited budget warnings (`modules/Application/`):**
   - In `Application::tick()`, print the module's `getTickName()` when non-null (falling back to index/pointer if `nullptr`).
   - Rate-limit repeated budget-overrun warnings per module (e.g. max once per 10 s, tracking suppressed count and printing `(N suppressed)` on the next emitted warning) so normal 34–64 ms jitter on 160 MHz `esp32dev` does not flood serial (1,194 warnings were recorded in 4 min during the `PR-358` soak!).
   - Keep `ESP_LOGW` enabled for severe spikes immediately (e.g. if duration exceeds `2x` budget or a new max) so real stalls remain visible immediately.
3. **Tune `U8G2Display` budget for 160 MHz full-frame SPI:**
   - Hardware data from `stress3_pr358.json` (post-`PR-358` with `httpd` isolated on CPU 0): `U8G2Display` ticks routinely take 34–64 ms (median ~40–45 ms, max 64 ms) during HTTP load on 160 MHz `esp32dev` against a 33 ms budget.
   - Review `U8G2DisplayModule::getTickBudgetMs()` (raise default realistically for full-frame 256×64 SPI, e.g. 50–66 ms, or make configurable via macro) and document the measured rationale in comments.
4. **Tests:** Add native unit tests in `test/test_unit/test_application/` (and `test_u8g2Display/` if applicable) covering `getTickName()` default & override, named log formatting, rate-limiting + suppressed counter, and severe-spike bypass.

### Non-Goals
- Do NOT rewrite `WifiManager` AP-start state machine unless a trivial non-blocking audit fix is clearly safe; document the measured 224 ms one-time WiFi init tick cleanly.
- Do NOT touch `WebServer` `httpd` task affinity/priority (`PR-358`).
- Do NOT break downstream consumers that don't override `getTickName()`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Stacked dependency:** Base branch is `feat/pr-363-dx-and-log-noise` (`PR-363`).
- **Backwards-compatibility:** Adding a non-pure virtual method with inline default (`return nullptr;`) preserves source compatibility for all downstream `ITickable` implementations.
- **Native tests:** Run `pio_test(environment: "native", filter: "test_unit/test_application")` and `test_unit/test_u8g2Display` (check if present) via MCP tool.
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

Two sequential Work Orders keep boundaries crisp and verify the interface addition independently from `Application::tick()` instrumentation:

1. **`WO-362.1` (`wo1-tickable-names-and-u8g2-budget`, `complexity: standard`, Wave 1)**
   - **Files:** `include/interfaces/ITickable.hpp`, `modules/U8G2Display/U8G2Display.hpp`, `modules/TimeManager/TimeManager.hpp`, `modules/WifiManager/WifiManager.hpp`, `modules/OTAUpdateManager/OTAUpdateManager.hpp`, `modules/WebServer/WebServer.hpp`, `test/test_unit/test_u8g2Display/test_module.cpp`.
   - **Changes:**
     - Add backwards-compatible `virtual const char* getTickName() const { return nullptr; }` to `ITickable`.
     - Override `getTickName()` on `U8G2DisplayModule` (`"U8G2Display"`), `TimeManager` (`"TimeManager"`), `WifiManager` (`"WifiManager"`), `OTAUpdateManager` (`"OTAUpdateManager"`), and `WebServerManager` (`"WebServerManager"`).
     - Add `#ifndef U8G2_TICK_BUDGET_MS` defaulting to `66` ms in `U8G2Display.hpp` (2× 33 ms target frame interval; covers measured 34–64 ms full-frame 256×64 SPI range on 160 MHz `esp32dev` from `stress3_pr358.json` while keeping 2× severe-spike bypass at `> 132 ms`).
     - Document the measured 224 ms one-time WiFi init tick in `WifiManager.hpp` comments (no state-machine rewrite per Charter Non-Goal).
     - Update `test/test_unit/test_u8g2Display/test_module.cpp` to assert `getTickBudgetMs() == 66u` and `getTickName() == "U8G2Display"`.
2. **`WO-362.2` (`wo2-application-tick-budget-ratelimit`, `complexity: standard`, Wave 2, `depends_on: [WO-362.1]`)**
   - **Files:** `modules/Application/Application.hpp`, `modules/Application/Application.cpp`, `test/test_unit/test_application/test_application.cpp`.
   - **Changes:**
     - Add `#ifndef NDEBUG` `TickBudgetLogState` struct, `TICK_BUDGET_LOG_INTERVAL_MS = 10000`, and `_tickBudgetStates` vector kept 1:1 with `_tickables` (pushed in `registerTickable()`, shrunk in `_compactAndLock()` — zero heap allocation inside `tick()`).
     - Update `Application::tick()` budget warning to print `Module [<name>]` when `getTickName()` is non-null and non-empty (falling back to `Module [<i>] (<ptr>)`), rate-limit repeated warnings to once per 10 s (wrap-around safe via unsigned subtraction), emit `(N suppressed)` when draining suppressed counts, and bypass rate-limiting immediately when `elapsedMs > 2 * budgetMs` (overflow-safe) or `elapsedMs > state.maxElapsedMs` (new max after first logged overrun).
     - Add native unit tests covering `getTickName()` default (`nullptr`), named vs. fallback (null and empty string) formatting, 10 s rate-limiting + suppressed counter + `millis()` wrap-around, per-module independence, severe-spike (`> 2x` budget and new max) bypass with suppressed-count drain, and core framework tickable names (`WifiManager`, `WebServerManager`).

### Verification Strategy
- Host verification floor (`python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`) run per WO via `pa wo verify`.
- Because `pa-engineer` does not have `pio_*` MCP access, Tier 2 PA runs `pio_test(environment: "native", filter: "test_unit/test_application")`, `pio_test(environment: "native", filter: "test_unit/test_u8g2Display")`, and `pio_build(environment: "esp32dev")` via MCP tools (confirming non-zero test counts in `.pio-mcp-workspace/logs/test/latest-test.log`).

## 4. Outcome & Session Log

- `2026-12-20`: `pa pr claim PR-362` completed; historical `pr-144..pr-341` auto-rewrites restored via `git checkout --`.
- `2026-12-20`: `pa-critic` returned `READY_TO_APPROVE` (no blocking defects); minor test note on `endMs` folded into `WO-362.2`.
- `2026-12-20`: `pa pr approve-plan PR-362` locked `spec_hash` (2 sequential waves); committed at `77832cf5`.
- `2026-12-20`: `WO-362.1` completed at `87c29bced0f2c5b7c74345bb3529ea5c3fe830a3` (`receipt_id: null` due to untracked sibling PA workspace files left untouched).
  - Host floor: `check_newlib_printf: OK (0 violations)`, `pytest`: `251 passed in 2.10s`, `doc_lint.py`: exit 0, `check_doc_cpp_samples.py`: `0 FAILED` (`50` contracts, `42` samples).
  - `pio_test(environment: "native", filter: "test_unit/test_u8g2Display")`: **222/222 passed** (`4.59s`), including `GetTickBudgetMs_Returns66` and `GetTickName_ReturnsU8G2Display`.
- `2026-12-20`: `WO-362.2` completed at `9942188a1cfba0ecbed3fe0c3852ece4ff20ca93` (`receipt_id: null` due to untracked sibling PA workspace files left untouched).
  - Host floor: `check_newlib_printf: OK (0 violations)`, `pytest`: `251 passed in 2.19s`, `doc_lint.py`: exit 0, `check_doc_cpp_samples.py`: `0 FAILED` (`50` contracts, `42` samples).
  - `pio_test(environment: "native", filter: "test_unit/test_application")`: **74/74 passed** (`3.19s`), including all 8 new `ApplicationTickBudgetLogTest.*` cases.
- `2026-12-20`: `pio_build(environment: "esp32dev")`: **succeeded** (`1m44s`, RAM `59424` bytes, Flash `1369043` bytes).
- `2026-12-20`: Staging `PR-362` for Step 6A Cold-Firewall Audit (`pa-auditor`).
