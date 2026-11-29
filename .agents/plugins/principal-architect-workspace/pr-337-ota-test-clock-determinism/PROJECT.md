---
schema_version: 1
charter:
  pr_id: PR-337
  programme_id: prog-ota-stabilisation
  slug: pr-337-ota-test-clock-determinism
  title: 'test(ota): decouple Tick_SkipsBootCheck test from host 03:00 checkHour'
  branch: feat/pr-337-ota-test-clock-determinism
  base_branch: feat/pr-336-devicecrypto-test-isolation
  depends_on:
  - PR-336
  allowed_modules:
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  required_skills:
  - embedded-systems
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: e5150509a581cbe82adf28f6b21ca82011e1f6bcdc6db246f37a3035201e13c0
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
---

# PR-337 — test(ota): decouple Tick_SkipsBootCheck test from host 03:00 checkHour

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Eliminate the time-of-day test flake in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` when native tests execute during the `03:00–03:59` local host clock window:
1. In `OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse` (`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp:236-244`), read host `time_t now = time(nullptr); struct tm t{}; localtime_r(&now, &t);` and set `inDoc["checkHour"] = (t.tm_hour + 1) % 24;` (preserving `autoCheck = true` and `checkOnBoot = false`) so the test deterministically verifies boot-check skipping at any hour of the day without triggering the daily scheduled check at default `checkHour = 3`.
2. Audit all remaining tests in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` that invoke `manager.tick(...)` with `autoCheck` enabled to verify none implicitly assume `tm_hour != 3` (adding `checkHour = (t.tm_hour + 1) % 24` where appropriate).

### Non-Goals
- Do NOT modify `modules/OTAUpdateManager/OTAUpdateManager.cpp` or `OTAUpdateManager.hpp` (production `03:00` default schedule behavior is intentional).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build & Test Tooling:** Verify `pio_test(environment="native", filter="test_unit/test_otaUpdateManager")` passes AND run a full `pio_test(environment="native")` sweep confirming **0 failures across all 36 native unit suites**.
- **Verification Floor:** Run `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`.

## 3. Implementation Plan & Work Order Breakdown

## 4. Outcome & Session Log
