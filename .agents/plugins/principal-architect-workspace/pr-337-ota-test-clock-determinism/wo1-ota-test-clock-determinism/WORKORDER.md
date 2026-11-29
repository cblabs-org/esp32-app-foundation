---
schema_version: 1
wo_id: WO-337.1
pr_id: PR-337
title: Decouple Tick_SkipsBootCheck test from host 03:00 checkHour and audit tick
  tests
complexity: standard
status: PENDING
allowed_files:
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- modules/OTAUpdateManager/
required_skills:
- embedded-systems
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 68ddb849ba0f08cfc23b56cc88598ce05ec522d2a207cdf18cbee1d2dded0561
completion: null
---

# WO-337.1 — Decouple Tick_SkipsBootCheck test from host 03:00 checkHour and audit tick tests

## 1. Role & Objective

You are executing `WO-337.1` on branch `feat/pr-337-ota-test-clock-determinism` for `PR-337` (`prog-ota-stabilisation`). Your objective is to eliminate the wall-clock time-of-day flake in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` when native tests execute during the `03:00–03:59` local host clock window, and audit all sibling `tick()` tests in the same file for implicit `tm_hour != 3` assumptions.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `modules/OTAUpdateManager/`, `README.md`, `docs/design_specification.md`, or any file outside `allowed_files`. Production `03:00` default schedule behavior in `OTAUpdateManager` is intentional.
- **Rule R4 (No Branch/Remote/PR Git Commands):** NEVER run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh` commands.
- **MCP Tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tools (`pio_test`) rather than raw `pio` / `platformio` / `esptool` CLI commands.
- **Newlib-Nano Format Contract:** Never introduce `%zu`, `%llu`, `%ll*`, `%j*`, `%t*`, or `PRI*64` format specifiers; use `%u` + `static_cast<unsigned>(...)` if printing sizes.

## 3. Technical Specification & Checklist

In `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:

1. **Fix `OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse` (around lines 236–244):**
   - Read the host local time using `time_t now = time(nullptr); struct tm t{}; localtime_r(&now, &t);` (`<ctime>` is already included).
   - Set `inDoc["checkHour"] = (t.tm_hour + 1) % 24;` alongside `inDoc["checkOnBoot"] = false;` (keeping `autoCheck` enabled by default) before calling `manager.applyConfig(inDoc.as<JsonObject>());`.
   - Call `manager.tick(0);` and assert `EXPECT_EQ(OTAState::Idle, manager.getState());`, deterministically proving boot-check skipping at any hour of the day without accidentally triggering the daily scheduled check at default `checkHour == 3`.
2. **Audit all sibling `tick()` tests in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:**
   - Inspect every test invoking `manager.tick(...)` (or `*.tick(...)`) with `autoCheck` enabled (`Tick_PerformsBootCheck_WhenCheckOnBootTrue`, `DeferralCheck_BootAndDailyDefersThenProceedsAndManualBypasses`, `ScheduledCheck_RecoversFromErrorAtScheduledHour`, and any others).
   - Verify none implicitly assume `tm_hour != 3` (adding `checkHour = (t.tm_hour + 1) % 24` where appropriate if any assumption exists, and documenting the audit findings in `## Completion Report`).

## 4. Verification & Acceptance Criteria

1. Run `pio_test(environment="native", filter="test_unit/test_otaUpdateManager")` via `pio-antigravity_pio` MCP and verify all tests in `test_otaUpdateManager` pass (`0` failures).
2. Run a full `pio_test(environment="native")` sweep via `pio-antigravity_pio` MCP and verify **0 failures across all 36 native unit suites**.
3. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py` — must exit 0.
4. Update Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`, clean any `.memory/` drift (`git checkout -- .memory && git clean -fd .memory`), and run `pa wo verify WO-337.1`.

---

## Completion Report

_Pending execution._
