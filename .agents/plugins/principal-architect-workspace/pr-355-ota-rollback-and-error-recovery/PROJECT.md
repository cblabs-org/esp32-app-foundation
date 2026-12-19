---
schema_version: 1
charter:
  pr_id: PR-355
  programme_id: prog-esp32dev-hardening
  slug: pr-355-ota-rollback-and-error-recovery
  title: 'fix(ota): predecessor-verified rollback, sync 200/409 ordering, and preserved
    boot-failure error (Resolves #355, #356, #357)'
  branch: feat/pr-355-ota-rollback-and-error-recovery
  base_branch: main
  depends_on: []
  allowed_modules:
  - lib/OTADownloadEngine/
  - modules/OTAUpdateManager/
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_ota_fail_closed/
  - test/web/
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: c4214d2ecd9e075d4d24230e17d6ceb0f7274ab5ad3cdd6fb7a9ee7b33b399d4
status: STAGED_FOR_AUDIT
approved_at: '2026-12-19T23:27:16.337806Z'
github_pr: null
work_orders:
- id: WO-355.1
  slug: wo1-engine-hook-and-stubs
  title: Add OTADownloadEngine pre-commit hook and extend native OTA/partition/NVS
    stubs
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 5efb9ef9ed4be14af2bf9d457f01b78130a5a9bc
- id: WO-355.2
  slug: wo2-rollback-and-boot-error
  title: Implement predecessor-verified rollback, sync 409/500-before-200 HTTP ordering,
    abort scrub, and preserved boot-failure error
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: d7508790b9e92449ab9428e1030754c3522db508
- id: WO-355.3
  slug: wo3-ota-docs-update
  title: Update OTA E2E test plan and OTA update system docs for PR-355
  complexity: mechanical
  status: COMPLETED
  attempts: 1
  commit_sha: 69169a3e68ed2ff7c005e03b82786d363dcfbb19
- id: WO-355.4
  slug: wo4-audit-fixes
  title: Audit R1 remediation — invalidate predecessor record before overwrite, scrub
    sector 0 on Update.end failure, and add NVS sec_ver E2E test
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: bfde63c24c007c5f993722676bfb297f6ae26523
---

# PR-355 — fix(ota): predecessor-verified rollback, sync 200/409 ordering, and preserved boot-failure error (Resolves #355, #356, #357)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issues Resolved:** `#355` (stale-image rollback brick), `#356` (rollback 200-before-attempt & half-written slot), `#357` (`lastError` wiped by `checkOnBoot`).

### Goals
1. **Predecessor-verified rollback (`#355`):**
   - Use a dedicated NVS namespace (`"ota_rollback"`, separate from `"ota_security"`).
   - Record the **currently running** partition's SHA-256 (`esp_partition_get_sha256`), `project_name`, and `version` right before committing a new image across **all three** OTA commit paths:
     - Pull-OTA (`lib/OTADownloadEngine/OTADownloadEngine.cpp:775`) — expose a narrow callback/hook or call back from `OTAUpdateManager` so `OTADownloadEngine` stays decoupled from NVS/Preferences if preferred.
     - Signed upload (`modules/OTAUpdateManager/OTAUpdateManager.cpp:2643`).
     - Direct upload helper (`modules/OTAUpdateManager/OTAUpdateManager.cpp:1938` `endUpdate()`).
   - Require all 5 checks in `canRollback()` / rollback selection:
     1. `"ota_rollback"` predecessor record exists.
     2. Target `esp_app_desc_t.project_name` matches the running app.
     3. Target `secure_version` does not regress below `getStoredSecurityVersion()`.
     4. Target partition SHA-256 matches the recorded predecessor SHA-256.
     5. Target image passes `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, ...)` (or `0xE9` header magic + verify).
   - Clear the `"ota_rollback"` record when a manual rollback is executed so the device does not ping-pong back to the reverted image.
   - Retain a bypass on the forced `checkSecurityVersion()` rollback inside `markAppValid()` (`OTAUpdateManager.cpp:1957`).
2. **Truthful rollback HTTP ordering & abort hygiene (`#356`):**
   - Split `rollbackFirmware()` into `selectRollbackPartition(const char** errOut)` (validation + `esp_ota_set_boot_partition()`, no reboot) and the reboot wrapper.
   - REST handler calls `selectRollbackPartition()` **first**: return HTTP `409`/`500` JSON on failure; send HTTP `200 {"status":"ok"}` only after the boot partition is updated, then `AUDIT_SYNC`, `_preRebootHook`, `delay(500)`, `esp_restart()`.
   - Erase the first 4 KB sector of the inactive slot when `Update.abort()` runs on upload rejection (cheap hygiene).
3. **Preserved maintenance-boot failure reason (`#357` — Option A):**
   - Track `_lastBootErrorMsg`, `_lastBootOutcome`, and `_hasUnackedBootError` separately from transient `_lastOtaError`.
   - `checkOnBoot` and daily auto-checks continue running normally but MUST NOT clear `_hasUnackedBootError`.
   - Both `GET /api/ota` and `POST /api/ota {"action":"status"}` expose `lastBootError` / `lastBootOutcome` and fall back to `_lastBootErrorMsg` for `lastError` whenever `_lastOtaError == nullptr && _hasUnackedBootError`.
   - Clear `_hasUnackedBootError` only on an explicit user-triggered check/upload/install or a successful OTA.
4. **Docs & Tests:**
   - Update `docs/developer/ota-e2e-test-plan.md` Phase 0 step 4 (stale `app1` guard note) and `lastBootError` / Option A status assertions.
   - Add native unit tests in `test/test_unit/test_otaUpdateManager/` covering: missing/wrong-project/SHA-mismatch/valid predecessor rollback, 409-before-200 failure path, invalid header magic rejection, and `checkOnBoot` preserving `lastBootError` / `lastError`.

### Non-Goals
- Do NOT touch upload chunk-0 rejection, duplicate manifest snapshot, or `.sig`-first ordering (`PR-360`).
- Do NOT touch `WebServer.cpp`, `U8G2Display`, `platformio.ini`, or `hardware/`.
- Do NOT change `SECURITY_VERSION` in NVS or `ota_security` namespace semantics.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Decoupling rule:** Keep `OTADownloadEngine` host-testable and free of Arduino `Preferences` coupling (pass a callback/hook from `OTAUpdateManager` for predecessor recording before `Update.end()`).
- **Pure testable validation helper:** Extract rollback eligibility checking so native tests inject mock partition descriptors/SHA-256 without ESP-IDF flash APIs.
- **No `std::function` in framework headers/hot paths** unless matching existing third-party/lib conventions; prefer typed function pointer + `void* ctx` if adding a callback on `OTADownloadEngine`.
- **Native tests:** Run `pio_test` (`environment: "native"`) on `test_otaUpdateManager`, `test_ota_download_engine`, and `test_ota_fail_closed` via MCP tool (respect `04-mcp-tooling.md` — no raw `pio` CLI).
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **Cross-PR note:** `PR-360` stacks directly on this branch (`feat/pr-355-ota-rollback-and-error-recovery`).

## 3. Implementation Plan & Work Order Breakdown

| WO ID | Slug | Wave | Complexity | Depends On | Summary |
|---|---|---|---|---|---|
| `WO-355.1` | `wo1-engine-hook-and-stubs` | 1 | `standard` | — | Add `OTAPreCommitCallback` hook (typed function pointer + `void*`) before `Update.end()` in `OTADownloadEngine`, extend native platform stubs (`Preferences.h`, `esp_partition.h`, `esp_ota_ops.h`, `esp_image_format.h`), and add unit tests in `test_ota_download_engine`. |
| `WO-355.2` | `wo2-rollback-and-boot-error` | 2 | `architect` | `WO-355.1` | Implement predecessor-verified rollback (`"ota_rollback"` NVS, pure `evaluateRollbackEligibility()`, `esp_image_verify` + `0xE9` check, `markAppValid()` security bypass, clear-on-manual-rollback), split `selectRollbackPartition()` with sync 409/500-before-200 HTTP ordering + sector-0 erase on abort, preserved boot-failure error Option A (`_lastBootOutcome`, `_hasUnackedBootError`, `lastBootError`/`lastBootOutcome`/`lastError` fallback across `GET /api/ota` and `POST /api/ota {"action":"status"}`), and comprehensive native unit tests. |
| `WO-355.3` | `wo3-ota-docs-update` | 1 | `mechanical` | — | Update `docs/developer/ota-e2e-test-plan.md` (Phase 0 step 4 stale `app1` guard note + Option A `lastBootError`/`lastError` assertions + sync 409/500 rollback ordering) and `docs/developer/ota-update-system.md` (predecessor-verified rollback contract, `"ota_rollback"` NVS namespace, `lastBootError`/`lastBootOutcome` status fields). |

### Key Design Decisions
- **Software vs. hardware `secure_version`:** `platformio.ini` sets `-DSECURITY_VERSION=1`, while `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` / `CONFIG_BOOTLOADER_APP_SECURE_VERSION` is unset in `sdkconfig.defaults` (so `esp_app_desc_t.secure_version` is `0` on real `esp32dev`/`esp32s3nano` builds). Recording `SECURITY_VERSION` in `"ota_rollback"/"sec_ver"` at commit time prevents rejecting every legitimate rollback on hardware while still enforcing `>= getStoredSecurityVersion()` for both hardware-stamped images (`targetSecureVersion > 0`) and software anti-rollback bumps.
- **Wave Plan:** Wave 1 runs `WO-355.1` and `WO-355.3` (100% disjoint `allowed_files`). Wave 2 runs `WO-355.2` after `WO-355.1`.
- **Native Verification:** Each code WO runs `pio_test` (`environment: "native"`) via `pio-antigravity_pio` MCP in addition to `pa wo verify`'s static/lint checks (`check_newlib_printf.py`, `lint_includes.py`). Full `verification_floor` runs prior to Step 6A audit.
- **Out of Scope:** `ota_js.hpp`, `WebServer.cpp`, `U8G2Display`, `platformio.ini`, `hardware/`, and all `PR-360` items.

## 4. Outcome & Session Log
