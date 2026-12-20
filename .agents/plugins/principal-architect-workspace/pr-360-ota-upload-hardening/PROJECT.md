---
schema_version: 1
charter:
  pr_id: PR-360
  programme_id: prog-esp32dev-hardening
  slug: pr-360-ota-upload-hardening
  title: 'fix(ota): early upload rejection, drop duplicate snapshot, and clarify single-worker
    409 doc (Resolves #360, #359)'
  branch: feat/pr-360-ota-upload-hardening
  base_branch: feat/pr-355-ota-rollback-and-error-recovery
  depends_on:
  - PR-355
  allowed_modules:
  - modules/OTAUpdateManager/
  - include/portal_assets/ota_js.hpp
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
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
  charter_hash: f94342b98f2e0abdb96c6811af9343de249ee47db1977175f3c0810dd23d37fc
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
---

# PR-360 — fix(ota): early upload rejection, drop duplicate snapshot, and clarify single-worker 409 doc (Resolves #360, #359)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issues Resolved:** `#360` (uploads rejected only after full body streamed/written to flash), `#359` (concurrent OTA request during streaming upload times out instead of 409).

### Goals
1. **Early Normal-boot rejection (`#360`):** In `handleSignedUpload()` (`modules/OTAUpdateManager/OTAUpdateManager.cpp:2133-2138`), reject Normal-boot uploads on chunk 0 immediately (`ESP_FAIL` after logging) instead of draining all ~1.4 MB with `ESP_OK`.
2. **Remove duplicate `ConfigManifest` snapshot (`#360`):** Remove the premature `snapshotActiveToPrevious()` + `save()` inside `handleSignedUpload()` (`:2340-2343`) before `Update.begin()`, leaving the authoritative snapshot in `finaliseSignedUpload()` right before `Update.end(true)`. Saves LittleFS wear on every failed upload.
3. **Require `.sig` before `.bin` (`#360`):** `modules/OTAUpdateManager/web/ota.js:819-821` already appends `signature` before `firmware`. Enforce at `.bin` `index == 0` (when `cfg.otaPublicKey != nullptr`) that a `.sig` part of valid length (256 bytes for RSA-2048) has already been received; otherwise reject before calling `Update.begin()` (zero flash erase/write on missing or bad-length `.sig`). Respect `OTA_ALLOW_UNSIGNED` guard.
4. **Docs (`#359` Option A & `#360`):**
   - Update `docs/developer/ota-e2e-test-plan.md` curl examples to put `-F signature=...` before `-F firmware=...`.
   - Update `docs/developer/ota-e2e-test-plan.md` §1D to document that concurrent requests during an active multipart upload may queue/time out on single-worker `httpd` (non-streaming overlaps such as `prepareUpload` during `checkOnBoot` still return `409`).
5. **Tests:** Add native unit tests in `test/test_unit/test_otaUpdateManager/` covering Normal-boot chunk-0 abort, missing/bad-length `.sig` rejected before `Update.begin()`, `.sig`-first valid flow, and snapshot called only on commit.

### Non-Goals
- Do NOT add a second `httpd` worker/server (`#359` Option B rejected for no-PSRAM DRAM cost).
- Do NOT duplicate rollback/boot-result changes owned by `PR-355`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Stacked dependency:** Base branch is `feat/pr-355-ota-rollback-and-error-recovery` (`PR-355`). Reuse `PR-355`'s abort sector-0 erase helper rather than duplicating it.
- **No portal JS edit needed** unless test/contract requires it (`ota.js` already appends `signature` first); only regenerate `include/portal_assets/ota_js.hpp` via `portalBuilder.py` if `ota.js` changes.
- **Native tests:** Run `pio_test` (`environment: "native"`) for `test_otaUpdateManager` via MCP tool.
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

## 4. Outcome & Session Log
