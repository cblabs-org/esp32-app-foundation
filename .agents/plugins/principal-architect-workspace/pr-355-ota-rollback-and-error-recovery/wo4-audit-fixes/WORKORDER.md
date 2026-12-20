---
schema_version: 1
wo_id: WO-355.4
pr_id: PR-355
title: Audit R1 remediation — invalidate predecessor record before overwrite, scrub
  sector 0 on Update.end failure, and add NVS sec_ver E2E test
complexity: standard
depends_on:
- WO-355.2
status: COMPLETED
allowed_files:
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
forbidden_files:
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- lib/OTADownloadEngine/
- test/stubs/
- docs/
- .memory/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 87cbc48181e43177622dead9e3f8953374a5d398e846f227f38c49099e55af7f
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_7c98f025d711
  commit_sha: bfde63c24c007c5f993722676bfb297f6ae26523
  files_modified:
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-355.4 — Audit R1 remediation

## 1. Role & Objective

Remediate the Round 1 Cold-Firewall Audit (`AUDIT-round-1.md`) findings inside `modules/OTAUpdateManager/`:
1. **`NON-BLOCKING-1`:** In `recordPredecessorSnapshot()`, invalidate `"valid"` (`prefs.putUInt("valid", 0u)` or `prefs.remove("valid")`) **before** overwriting `sha256`, `proj`, `ver`, and `sec_ver`, then write `prefs.putUInt("valid", 1u)` last. Prevents a partial mid-overwrite failure from leaving `"valid"=1` with mixed fields from two snapshots.
2. **`NON-BLOCKING-2`:** In `finaliseSignedUpload()`, when `Update.end(true)` fails, also erase sector 0 (4 KB) of the inactive OTA slot (call `abortAndScrubInactiveSlot_()` or extract a helper `scrubInactiveSlotHeader_()` so we don't leave a half-written header after finalization failure).
3. **`NON-BLOCKING-4`:** Add an end-to-end unit test in `test_otaUpdateManager.cpp` exercising `selectRollbackPartition()` with `"ota_security"` + `"ota_rollback"` NVS namespaces together when `targetSecureVersion == 0` (asserting acceptance when `ota_rollback/sec_ver >= ota_security/sec_ver` and HTTP `409` rejection when `ota_rollback/sec_ver < ota_security/sec_ver`).

Note: `BLOCKING-1` (directory-qualified `pio_test` filters: `test_unit/test_ota_download_engine` = 19/19, `test_unit/test_ota_fail_closed` = 10/10, `test_unit/test_otaUpdateManager` = 62/62) has already been verified green by Tier 2 PA and will be re-run with `test_unit/` prefix after `WO-355.4`.

## 2. Strict Boundary Box & Constraints

- **Allowed files only:** `modules/OTAUpdateManager/OTAUpdateManager.cpp`, `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`.
- **Minimal targeted edits only.**
- **No raw `pio` CLI** (`04-mcp-tooling.md`).

## 3. Line-Item Instructions

1. In `OTAUpdateManager::recordPredecessorSnapshot()`, call `prefs.remove("valid");` (or `prefs.putUInt("valid", 0u);`) immediately after `prefs.begin("ota_rollback", false)` succeeds and before writing `"sha256"`, `"proj"`, `"ver"`, and `"sec_ver"`. Keep `prefs.putUInt("valid", 1u)` last.
2. In `OTAUpdateManager::finaliseSignedUpload()`, on `if (!Update.end(true /* set boot partition */))`, invoke `abortAndScrubInactiveSlot_()` (or `cleanupUpload(true)` — wait: check `cleanupUpload(true)`! Calling `cleanupUpload(true)` calls `abortAndScrubInactiveSlot_()` when `_uploadUpdateStarted` is true, then clears `_uploadUpdateStarted` and deletes verifier; verify `_uploadUpdateStarted` is still true before `Update.end(true)` fails so `cleanupUpload(true)` cleanly calls `abortAndScrubInactiveSlot_()`!).
3. Add `TEST_F(OtaUpdateManagerTest, Rollback_SelectPartition_EnforcesSoftwareSecurityVersionAcrossNvs)` testing `selectRollbackPartition()` with `targetDesc.secure_version = 0` against NVS `"ota_security"/"sec_ver"` and `"ota_rollback"/"sec_ver"` (both `>=` accepted and `<` rejected with HTTP `409` and `setBootPartitionCalls == 0`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py`.
2. Notify Tier 2 PA so `pio_test(environment: "native", filter: "test_unit/test_otaUpdateManager")` is run and verified non-zero passing.
3. Fill out `## Completion Report`, run `~/.local/bin/pa wo verify WO-355.4`, and return commit SHA + receipt ID.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- Remediated Round 1 audit findings in `modules/OTAUpdateManager/OTAUpdateManager.cpp`:
  - `NON-BLOCKING-1`: in `OTAUpdateManager::recordPredecessorSnapshot()`, added `if (prefs.isKey("valid")) { prefs.remove("valid"); }` immediately after `prefs.begin(kOtaRollbackNvsNamespace, false)` succeeds and before writing `"sha256"`, `"proj"`, `"ver"`, and `"sec_ver"`, keeping `prefs.putUInt("valid", 1u)` last so partial writes cannot leave `"valid"=1` with mixed snapshot fields.
  - `NON-BLOCKING-2`: in `OTAUpdateManager::finaliseSignedUpload()`, changed `cleanupUpload(false)` to `cleanupUpload(true)` on `if (!Update.end(true /* set boot partition */))` (verified `_uploadUpdateStarted` remains `true` until cleanup), invoking `abortAndScrubInactiveSlot_()` to erase sector 0 (4 KB) of the inactive slot.
- Remediated `NON-BLOCKING-4` in `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:
  - Added `TEST_F(OtaUpdateManagerTest, Rollback_SelectPartition_EnforcesSoftwareSecurityVersionAcrossNvs)` exercising `selectRollbackPartition()` with `targetDesc.secure_version = 0` against `"ota_security"/"sec_ver"` and `"ota_rollback"/"sec_ver"` (`<` rejected with HTTP `409` and `setBootPartitionCalls == 0`; `==` and `>` accepted with `setBootPartitionCalls == 1`).
- Verification:
  - Static checks: `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py` passed (`check_newlib_printf: OK (0 violations)`, no boundary/circular include violations).
  - Native tests (Tier 2 PA via `pio_test`, `.pio-mcp-workspace/logs/test/latest-test.log`):
    - `native:test_unit/test_otaUpdateManager`: **PASSED — 63 test cases: 63 succeeded in 00:00:03.553** (including `Rollback_SelectPartition_EnforcesSoftwareSecurityVersionAcrossNvs [PASSED]`)
    - Earlier verified (unchanged since `WO-355.1`):
      - `native:test_unit/test_ota_download_engine`: **PASSED — 19 test cases: 19 succeeded in 00:00:03.068**
      - `native:test_unit/test_ota_fail_closed`: **PASSED — 10 test cases: 10 succeeded in 00:00:01.572**
