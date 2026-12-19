---
schema_version: 1
wo_id: WO-355.3
pr_id: PR-355
title: Update OTA E2E test plan and OTA update system docs for PR-355
complexity: mechanical
depends_on: []
status: COMPLETED
allowed_files:
- docs/developer/ota-e2e-test-plan.md
- docs/developer/ota-update-system.md
forbidden_files:
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- lib/OTADownloadEngine/
- test/
- .memory/
required_skills:
- framework-expert
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 75498c95c790c1a449a54bdfbc49b26bcc5e92e427022ee1a1d2d3b6166da9a1
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_37172e662d7f
  commit_sha: 69169a3e68ed2ff7c005e03b82786d363dcfbb19
  files_modified:
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/ota-update-system.md
  verification_summary: 'python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py:
    ======================================================================'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-355.3 — Update OTA E2E test plan and OTA update system docs for PR-355

## 1. Role & Objective

Update the developer OTA documentation to accurately reflect the `PR-355` contracts:
1. `docs/developer/ota-e2e-test-plan.md`:
   - Phase 0 step 4 (`Verify Rollback Guard on Fresh app0`): explain that manual rollback now requires a verified `"ota_rollback"` NVS predecessor snapshot (SHA-256, `project_name`, security version, and `esp_image_verify`), so a stale incompatible image left in `app1` after a USB reflash is rejected with **HTTP `409`** (no longer dependent on `app1` being empty).
   - Phase 1B / 1D-2 / 4C status assertions: note that `GET /api/ota` and `POST /api/ota {"action":"status"}` preserve recovered maintenance-boot failure reasons in `lastBootError` / `lastBootOutcome` (and fall back to `lastBootError` for `lastError` whenever no transient `_lastOtaError` is set) across `checkOnBoot` and daily automatic checks until cleared by an explicit user action or successful OTA (Option A).
   - Phase 2B (`Execute Rollback`): note that `POST /api/ota {"action":"rollback","confirm":"ROLLBACK"}` validates and updates the boot partition **synchronously before** responding (HTTP `409` on eligibility failure, `500` on boot-partition switch error, `200` only after `esp_ota_set_boot_partition()` succeeds) and clears `"ota_rollback"` so repeated rollback calls return `409` instead of ping-ponging.
2. `docs/developer/ota-update-system.md`:
   - Update the `GET /api/ota` and `POST /api/ota {"action":"status"}` endpoint table rows to document `lastBootError` and `lastBootOutcome` (`"none"` / `"failed"` / `"wifi_timeout"` / `"upload_timeout"`), plus `lastError` fallback semantics.
   - Update the rollback / anti-rollback documentation to describe the `"ota_rollback"` NVS predecessor snapshot (separate from `"ota_security"`), the 5 eligibility checks (including `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, ...)` and `0xE9` header magic), forced `markAppValid()` security-version rollback bypass, synchronous `409`/`500`-before-`200` HTTP ordering, clearing `"ota_rollback"` on manual rollback, and erasing sector 0 of the inactive slot on upload abort.
   - Note explicitly that `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` is not enabled in `sdkconfig.defaults`, so hardware `esp_app_desc_t.secure_version` is `0` while software anti-rollback tracks `-DSECURITY_VERSION=N` in `"ota_security"/"sec_ver"` (and `"ota_rollback"/"sec_ver"` stores the predecessor's `SECURITY_VERSION`).

## 2. Strict Boundary Box & Constraints

- **Allowed files only:** `docs/developer/ota-e2e-test-plan.md`, `docs/developer/ota-update-system.md`.
- **Keep edits concise and focused** — do not rewrite unrelated sections.
- **No broken relative links or doc_lint violations.**
- **No branch/remote/PR git commands** (Rule R4).

## 3. Line-Item Instructions

1. Edit `docs/developer/ota-e2e-test-plan.md` Phase 0 step 4, Phase 1B / 1D-2 / 4C, and Phase 2B as specified above.
2. Edit `docs/developer/ota-update-system.md` API table (lines ~635-650), maintenance-boot failure recovery summary (lines ~143, ~667), and rollback section (lines ~570-578, ~700-705).
3. Verify no stale references contradicting the new behavior remain in the edited sections.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `~/.local/bin/pa wo verify WO-355.3` (runs `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`).
2. Fill out `## Completion Report` below and confirm clean commit trailers.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- Updated `docs/developer/ota-e2e-test-plan.md`:
  - Phase 0 step 4: documented predecessor-verified `"ota_rollback"` NVS guard rejecting stale/incompatible `app1` images with HTTP `409`.
  - Phase 1B / 1D-2 / 4C: documented Option A preservation of `lastBootError`, `lastBootOutcome` (`"failed"`, `"upload_timeout"`, `"wifi_timeout"`), and `lastError` fallback across `checkOnBoot` and daily auto-checks until cleared by explicit user action or successful OTA.
  - Phase 2B: documented synchronous `409`/`500`-before-`200` rollback ordering (`esp_ota_set_boot_partition()` before `200 {"status":"ok"}`, followed by `AUDIT_SYNC`, `_preRebootHook`, 500 ms delay, `esp_restart()`) and `"ota_rollback"` clearance preventing ping-pong rollbacks.
- Updated `docs/developer/ota-update-system.md`:
  - §3.2, §3.4, §12, §13.3: documented `lastBootError`, `lastBootOutcome` (`"none"` / `"failed"` / `"wifi_timeout"` / `"upload_timeout"`), and `lastError` fallback semantics (all 3 omitted when inactive), plus Option A persistence across scheduled checks.
  - §10: documented `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` unset in `sdkconfig.defaults` (`esp_app_desc_t.secure_version == 0`), separate `"ota_rollback"` NVS predecessor snapshot (`"valid"=1`, `"sha256"`, `"proj"`, `"ver"`, `"sec_ver"`), all 5 `evaluateRollbackEligibility()` checks (including `0xE9` + `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, ...)`), `markAppValid()` forced-rollback `securityBypass = true`, clear-on-manual-rollback, and `abortAndScrubInactiveSlot_()` sector-0 (4 KB) erase on upload abort.
  - §12: updated `GET /api/ota`, `POST /api/ota {"action":"status"}`, and `POST /api/ota {"action":"rollback","confirm":"ROLLBACK"}` rows and rollback note for synchronous `409`/`500`/`200` ordering and `abortAndScrubInactiveSlot_()`.
- Verification: `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` passed (`0 FAILED`).
