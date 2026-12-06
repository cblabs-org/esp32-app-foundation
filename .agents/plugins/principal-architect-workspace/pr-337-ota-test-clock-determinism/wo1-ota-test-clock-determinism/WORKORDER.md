---
schema_version: 1
wo_id: WO-337.1
pr_id: PR-337
title: Decouple Tick_SkipsBootCheck test from host 03:00 checkHour and audit tick
  tests
complexity: standard
status: COMPLETED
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
completion:
  status: COMPLETED
  attempt_num: 2
  receipt_id: rcpt_7e70948a8f05
  commit_sha: 2b7719f4acd971825819e213fb72c103f3cd70ef
  files_modified:
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py: ============================= 220 passed in 2.25s
    =============================='
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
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

### Summary of Changes
Implemented `WO-337.1` strictly inside `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:
1. Updated `OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse` (lines 236–248) to read the host local clock (`time_t now = time(nullptr); struct tm t{}; localtime_r(&now, &t);`) and set `inDoc["checkHour"] = (t.tm_hour + 1) % 24;` alongside `inDoc["checkOnBoot"] = false;` (preserving `autoCheck = true` default). When `checkOnBoot` is `false`, `OTAUpdateManager::tick()` marks `_hasBootChecked = true` and falls through to the daily scheduled check (`modules/OTAUpdateManager/OTAUpdateManager.cpp:423-442`), which previously matched default `_checkHour == 3` whenever host local time was `03:00–03:59`.
2. Audited all remaining `tick()` tests in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` with `autoCheck` enabled.

### Modified Files
- `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`

### Tick-Test Audit
Audited all 4 tests invoking `.tick(` (8 call sites total; no calls to `loop()`) against `OTAUpdateManager::tick()` (`modules/OTAUpdateManager/OTAUpdateManager.cpp:337-443`):
1. `OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse` (lines 236–248): **Updated.** Previously left `checkHour` at default `3` with `autoCheck = true`, causing a deterministic failure during `03:00–03:59` local time. Now sets `checkHour = (t.tm_hour + 1) % 24`.
2. `OtaUpdateManagerTest.Tick_PerformsBootCheck_WhenCheckOnBootTrue` (lines 250–258): **Safe (no change needed).** Sets `checkOnBoot = true` with `_hasBootChecked = false` and `WiFi.status() == WL_CONNECTED`; `tick(0)` executes the boot check and returns early at `OTAUpdateManager.cpp:416` before reaching the daily check block.
3. `OtaUpdateManagerTest.DeferralCheck_BootAndDailyDefersThenProceedsAndManualBypasses` (lines 1189–1352): **Safe (no change needed).**
   - `bootMgr` subcase (lines 1208–1225): `tick(10)` returns early on boot deferral (`OTAUpdateManager.cpp:408`) and `tick(20)` executes boot check and returns early (`OTAUpdateManager.cpp:416`) without reaching daily check.
   - `dailyMgr` subcase (lines 1227–1252): already reads host local time (`localtime_r(&now, &localTm)`) and explicitly sets `cfgDoc["checkHour"] = localTm.tm_hour;`.
4. `OtaUpdateManagerTest.ScheduledCheck_RecoversFromErrorAtScheduledHour` (lines 1417–1462): **Safe (no change needed).** Already reads host local time (`localtime_r(&now, &localTm)`), sets `checkHour = (localTm.tm_hour + 1) % 24` for the non-matching tick, and explicitly sets `checkHour = localTm.tm_hour` via `POST /api/ota` for the recovery tick.

### Decisions Made (`decisions_made`)
- Set `inDoc["checkHour"] = (t.tm_hour + 1) % 24;` directly in `Tick_SkipsBootCheck_WhenCheckOnBootFalse` rather than disabling `autoCheck` or modifying production `OTAUpdateManager` defaults, keeping boot-check skip coverage under realistic `autoCheck = true` conditions.
- Left the 3 sibling `tick()` tests untouched after confirming none implicitly assume `tm_hour != 3`.

### Dead Ends (`dead_ends`)
- None.

### Out-of-Scope Findings (`out_of_scope_findings`)
- Note: `DeferralCheck_BootAndDailyDefersThenProceedsAndManualBypasses` (`dailyMgr` subcase) and `ScheduledCheck_RecoversFromErrorAtScheduledHour` read `localtime_r(&now, &localTm)` right before `tick()`; while free of any `tm_hour != 3` assumption, they share a negligible sub-millisecond window if a test starts at `HH:59:59.999` and `tick()` runs at `HH+1:00:00`. Left untouched per scope.

### Verification Results
- `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native", filter="test_unit/test_otaUpdateManager")`:
  - `40 test cases: 40 succeeded in 00:00:04.081` (`PASSED`, 0 failures)
  - Log: `/Users/mcneillm/Documents/Projects/esp32-app-foundation/.pio-mcp-workspace/logs/test/test-2026-11-29T03-19-39-367Z-ec2e4f8c.log`
- `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native")` (full sweep):
  - `1075 test cases: 1075 succeeded in 00:01:01.368` (**36/36 `test_unit/*` suites `PASSED`, 0 failures**; `test_native/test_homeassistant` and `test_unit/test_homeassistant` `SKIPPED`)
  - Log: `/Users/mcneillm/Documents/Projects/esp32-app-foundation/.pio-mcp-workspace/logs/test/test-2026-11-29T03-19-52-760Z-400f9947.log`
- `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py`:
  - `check_newlib_printf: OK (0 violations)`
  - `220 passed in 2.27s`
  - `doc_lint.py`: exited 0
