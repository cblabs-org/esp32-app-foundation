---
schema_version: 1
pr_id: PR-355
github_pr: null
audit_round: 1
head_sha: 74fc9480b412bf3de39605cd95df68bb1e513487
auditor_harness: antigravity
verdict: CHANGES_REQUESTED
findings:
- id: BLOCKING-1
  axis: test_quality
  file_path: .pio-mcp-workspace/logs/test/test-2026-12-19T23-32-05-711Z-f6efd82d.log
  line_range: L1-L4
  summary: All three Tier 2 pio_test runs matched 0 test cases (Collected 48 tests
    / 0 test cases 0 succeeded in 00:00:00.000) because --filter omitted the test_unit/
    prefix (test_ota_download_engine, test_ota_fail_closed, test_otaUpdateManager).
    PlatformIO exited 0 and pio_test reported "Tests passed (native)." misleadingly,
    so none of the PR-355 C++ changes or unit tests were actually compiled or executed
    on native.
  remediation: Re-run pio_test (environment="native") with directory-qualified filters
    (test_unit/test_ota_download_engine, test_unit/test_ota_fail_closed, test_unit/test_otaUpdateManager),
    verify non-zero test counts and 100% pass in .pio-mcp-workspace/logs/test/, resolve
    any compile or test failures, and update WO completion verification summaries
    before re-staging for Round 2 audit.
- id: NON-BLOCKING-1
  axis: edge_cases
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L2190-L2205
  summary: recordPredecessorSnapshot() writes "valid"=1 last, which protects a fresh
    NVS namespace, but if "valid"=1 already exists from a prior OTA commit and a subsequent
    write fails partway through, "valid" remains 1 with mixed fields from two snapshots.
  remediation: Invalidate "valid" (prefs.putUInt("valid", 0u) or prefs.remove("valid"))
    before updating sha256/proj/ver/sec_ver in recordPredecessorSnapshot().
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L2967-L2983
  summary: On Update.end(true) failure in finaliseSignedUpload(), cleanupUpload(false)
    is called without erasing sector 0 of the inactive OTA slot. (Pull-OTA abort sites
    in OTADownloadEngine.cpp also call Update.abort() directly without scrubbing,
    though outside upload-rejection scope.)
  remediation: Consider scrubbing sector 0 of the inactive slot on Update.end(true)
    failure (and in a follow-up PR for pull-OTA abort paths if desired).
- id: NON-BLOCKING-3
  axis: scope_hygiene
  file_path: .agents/plugins/principal-architect-workspace/pr-355-ota-rollback-and-error-recovery/PROJECT.md
  line_range: L42-L57
  summary: Recorded WO commit_sha metadata in PROJECT.md and WORKORDER.md is shifted
    off by one commit (WO-355.1 lists 5efb9ef9 instead of d7508790; WO-355.2 lists
    d7508790 instead of 69169a3e; WO-355.3 lists 69169a3e instead of 59fb6648).
  remediation: Correct or note the WO commit_sha mapping during PR-355 close-out and
    inspect the pa wo merge commit-stamping order.
- id: NON-BLOCKING-4
  axis: test_quality
  file_path: test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  line_range: L3042-L3495
  summary: Security-version regression with targetSecureVersion == 0 is tested directly
    via evaluateRollbackEligibility(), but there is no end-to-end selectRollbackPartition()
    test exercising "ota_security" and "ota_rollback" NVS namespaces together.
  remediation: Optionally add an end-to-end NVS regression test when re-running native
    tests for BLOCKING-1.
- id: NON-BLOCKING-5
  axis: invariants
  file_path: test/web/tests/display.spec.ts
  line_range: L120-L131
  summary: Unrelated display.spec.ts brightness slider test failed once under 7-worker
    parallelism (Expected 128, Received 200) and passed on immediate re-run (111 passed).
    Also pio_test MCP tool is unavailable in this inheritMcp=false cold-auditor context
    (raw pio CLI not invoked per 04-mcp-tooling.md).
  remediation: No PR-355 code change needed for display.spec.ts; ensure hardware verification
    (esp32dev ota_e2e.py) runs before final human merge per Programme Invariant 5.
---

<!-- pa:audit pr_id=PR-355 round=1 head_sha=74fc9480b412bf3de39605cd95df68bb1e513487 verdict=CHANGES_REQUESTED blocking=1 major=0 minor=5 -->

# Cold-Firewall Audit — PR-355 (Round 1)

**Audit Verdict:** CHANGES_REQUESTED (1 blocking, 5 non-blocking)

- **PR:** `PR-355` (`feat/pr-355-ota-rollback-and-error-recovery`, base `main`)
- **Programme:** `prog-esp32dev-hardening`
- **Round:** 1
- **Evaluated HEAD:** `74fc9480b412bf3de39605cd95df68bb1e513487`
- **Harness:** `antigravity`
- **Verdict:** `CHANGES_REQUESTED`


## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | Code and docs align cleanly with all 4 PR-355 charter goals. |
| `invariants` | PASS | `OTADownloadEngine` remains decoupled from `Preferences` and free of `std::function`; `lint_includes.py`, `check_newlib_printf.py`, `doc_lint.py`, and `check_doc_cpp_samples.py` all pass. |
| `edge_cases` | PASS (2 non-blocking) | Deterministic `evaluateRollbackEligibility()`. Minor notes on overwrite atomicity and `Update.end(true)` scrub. |
| `test_quality` | FAIL (1 blocking, 1 non-blocking) | Tier 2 `pio_test` runs used unqualified filters and ran 0 test cases (`BLOCKING-1`). |
| `scope_hygiene` | PASS (1 non-blocking) | All 12 code/doc/test files strictly inside `charter.allowed_modules`. Minor note on off-by-one `commit_sha` metadata. |
