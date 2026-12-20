---
schema_version: 1
pr_id: PR-355
github_pr: null
audit_round: 2
head_sha: 0ac9345d9d8ee76bfc56d4488384a5e9035c09d7
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: scope_hygiene
  file_path: .agents/plugins/principal-architect-workspace/pr-355-ota-rollback-and-error-recovery/PROJECT.md
  line_range: L42-L65
  summary: Systematic off-by-one WO commit_sha metadata from Round 1 (NON-BLOCKING-3)
    also affects WO-355.4 (PROJECT.md lists bfde63c2 instead of 4296b0fb; WO-355.1
    lists 5efb9ef9 instead of d7508790; WO-355.2 lists d7508790 instead of 69169a3e;
    WO-355.3 lists 69169a3e instead of 59fb6648).
  remediation: Correct or note the WO commit_sha mapping during PR-355 close-out and
    inspect the pa wo commit-stamping order separately.
- id: NON-BLOCKING-2
  axis: invariants
  file_path: test/stubs/platform/esp_partition.h
  line_range: L18-L22
  summary: Native unit test builds emit -Wnon-c-typedef-for-linkage warnings because
    esp_partition_t uses default member initializers inside an anonymous typedef struct.
  remediation: Optionally name the struct tag (struct esp_partition_t) in a future
    stub cleanup commit.
- id: NON-BLOCKING-3
  axis: edge_cases
  file_path: lib/OTADownloadEngine/OTADownloadEngine.cpp
  line_range: L785-L795
  summary: Pull-OTA abort sites in OTADownloadEngine.cpp still call Update.abort()
    without erasing sector 0 (out of upload-rejection scope), and physical esp32dev
    hardware verification remains mandatory before final human merge per Programme
    Invariant 5.
  remediation: Run physical esp32dev ota_e2e.py re-verification before merging PR-355;
    optionally add sector-0 scrub to pull-OTA abort paths in a follow-up PR.
---

<!-- pa:audit pr_id=PR-355 round=2 head_sha=0ac9345d9d8ee76bfc56d4488384a5e9035c09d7 verdict=APPROVED blocking=0 major=0 minor=3 -->

# Cold-Firewall Audit — PR-355 (Round 2)

**Audit Verdict:** APPROVED (0 blocking, 3 non-blocking)

- **PR:** `PR-355` (`feat/pr-355-ota-rollback-and-error-recovery`, base `main`)
- **Programme:** `prog-esp32dev-hardening`
- **Round:** 2
- **Evaluated HEAD:** `0ac9345d9d8ee76bfc56d4488384a5e9035c09d7`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`


## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | All 4 PR-355 charter goals satisfied across pull-OTA, signed upload, and `endUpdate()`, with truthful sync 409/500-before-200 HTTP ordering, preserved boot-failure error (Option A), and updated docs. |
| `invariants` | PASS (1 non-blocking) | `OTADownloadEngine` stays free of `Preferences` and `std::function`; `check_newlib_printf.py`, `lint_includes.py`, `pytest scripts/tests/`, `doc_lint.py`, and `check_doc_cpp_samples.py` all pass. Minor `-Wnon-c-typedef-for-linkage` warning in native stub. |
| `edge_cases` | PASS (1 non-blocking) | `recordPredecessorSnapshot()` now invalidates `"valid"` before overwriting fields; `finaliseSignedUpload()` scrubs sector 0 via `cleanupUpload(true)` on `Update.end(true)` failure; rollback stays fail-closed. |
| `test_quality` | PASS | Directory-qualified `pio_test` (`native`) logs confirm non-zero, 100% passing test runs across all 3 suites (19/19, 10/10, 63/63), including the new end-to-end NVS `sec_ver` test. |
| `scope_hygiene` | PASS (1 non-blocking) | All 12 code/doc/test files strictly inside `charter.allowed_modules`. Uncommitted `.memory/` Stop-hook files ignored. Minor off-by-one `commit_sha` metadata in `PROJECT.md`. |


## 2. Round 1 Finding Verification

| R1 Finding | Status | Verification Evidence |
|---|---|---|
| `BLOCKING-1` (`test_quality`) | **RESOLVED** | Verified real `pio_test` (`environment="native"`) logs under `.pio-mcp-workspace/logs/test/` with `test_unit/`-qualified filters:<br>• `test-2026-12-19T23-37-52-463Z-6eefdfb9.log`: `test_unit/test_ota_download_engine` — **19/19 passed** (00:00:03.068)<br>• `test-2026-12-19T23-37-58-831Z-3a0d905a.log`: `test_unit/test_ota_fail_closed` — **10/10 passed** (00:00:01.572)<br>• `test-2026-12-19T23-38-00-776Z-176c5cf2.log`: `test_unit/test_otaUpdateManager` — **62/62 passed** (00:00:04.050)<br>• `test-2026-12-19T23-39-38-536Z-36b55631.log` (`latest-test.log`, post-`WO-355.4`): `test_unit/test_otaUpdateManager` — **63/63 passed** (00:00:03.553) |
| `NON-BLOCKING-1` (`edge_cases`) | **RESOLVED** | `recordPredecessorSnapshot()` removes `"valid"` if present before updating `sha256`/`proj`/`ver`/`sec_ver`, then writes `"valid"=1` last. |
| `NON-BLOCKING-2` (`edge_cases`) | **RESOLVED** | `finaliseSignedUpload()` calls `cleanupUpload(true)` on `Update.end(true)` failure, invoking `abortAndScrubInactiveSlot_()`. |
| `NON-BLOCKING-3` (`scope_hygiene`) | **CARRY-FORWARD** | Still non-blocking; now also affects `WO-355.4` (`bfde63c2` vs `4296b0fb`). |
| `NON-BLOCKING-4` (`test_quality`) | **RESOLVED** | Added `OtaUpdateManagerTest.Rollback_SelectPartition_EnforcesSoftwareSecurityVersionAcrossNvs` testing `<`, `==`, and `>` across `"ota_security"` and `"ota_rollback"` NVS namespaces with `targetDesc.secure_version == 0`; confirmed `[PASSED]`. |
| `NON-BLOCKING-5` (`invariants`) | **CARRY-FORWARD** | Hardware `esp32dev` verification (`ota_e2e.py`) remains mandatory before human merge per Programme Invariant 5. |


## 3. Round 2 Verification Commands Run

- `python3 scripts/check_newlib_printf.py`: PASS (0 violations)
- `python3 scripts/lint_includes.py`: PASS (0 boundary violations, 0 circular dependencies)
- `python3.13 -m pytest scripts/tests/`: PASS (233 passed in 1.99s)
- `python3 scripts/doc_lint.py`: PASS (exit 0)
- `python3 scripts/check_doc_cpp_samples.py`: PASS (50 contracts, 42 samples, 0 failed)
- Note: `python3 scripts/run_web_tests.py` passed 111/111 in Round 1 (no frontend/`test/web/` changes in `WO-355.4`).
