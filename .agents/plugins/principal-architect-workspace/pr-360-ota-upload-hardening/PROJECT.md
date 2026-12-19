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
status: STAGED_FOR_AUDIT
approved_at: '2026-12-19T23:46:40.398395Z'
github_pr: null
work_orders:
- id: WO-360.1
  slug: wo1-ota-upload-hardening
  title: Early Normal-boot upload rejection, drop duplicate snapshot, require 256B
    .sig before .bin, and unit tests
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 731267e53397f35814aab1b0736d5f1ec09e0706
- id: WO-360.2
  slug: wo2-ota-docs-update
  title: Update OTA docs for .sig-first order, early rejection, single snapshot, and
    single-worker 409 (#359)
  complexity: mechanical
  status: COMPLETED
  attempts: 1
  commit_sha: 504b9e0f82f0db1fdf99e3be641618c335bcbb99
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

| WO ID | Slug | Wave | Complexity | Depends On | Summary |
|---|---|---|---|---|---|
| `WO-360.1` | `wo1-ota-upload-hardening` | 1 | `standard` | — | Return `ESP_FAIL` immediately on Normal-boot `handleSignedUpload()` and register a pre-body `PsychicHandler` rejector for `BootMode::Normal` in `registerRoutes()`; drop the premature `snapshotActiveToPrevious()` + `save()` before `Update.begin()`; enforce 256-byte RSA-2048 `.sig` received before `.bin` `index == 0` when `cfg.otaPublicKey != nullptr` (respecting `OTA_ALLOW_UNSIGNED`); extend native `Update.h`, `PsychicHttp.h`, and `mbedtls/pk.h` stubs; update legacy `.bin`-first tests and add new regression tests in `test_otaUpdateManager`. |
| `WO-360.2` | `wo2-ota-docs-update` | 1 | `mechanical` | — | Update `docs/developer/ota-e2e-test-plan.md` (`.sig`-before-`.bin` curl examples and note, missing/bad-length `.sig` pre-`Update.begin()` pass criteria, §1D single-worker `httpd` concurrency note per `#359` Option A) and `docs/developer/ota-update-system.md` (matching upload contract, single commit snapshot, Normal-boot pre-body 409 gate). |

### Key Design Decisions
- **True zero-drain Normal-boot rejection on real `esp32dev`:** Vendored `PsychicHttp`'s `MultipartProcessor::_handleUploadByte()` ignores the `esp_err_t` return value of `_uploadCallback`, and `PsychicWebHandler` calls `loadBody()` before invoking a lambda handler. Because `OtaBootState::latchEarly().isOtaMaintenance()` is immutable for the entire boot, registering a lightweight `PsychicHandler` subclass (`NormalBootUploadRejectHandler`) on `POST /api/ota/upload` during `BootMode::Normal` sends HTTP `409` (`code: "ota_boot_required"`, `Connection: close`) and returns `ESP_FAIL` (to close the keep-alive socket per `PsychicWebHandler.cpp:33-34`) before reading a single byte of the request body. `handleSignedUpload()` also returns `ESP_FAIL` on `!isOtaMaintenance()` for direct callers and basic-upload fallback.
- **No duplicate `abortAndScrubInactiveSlot_()`:** Reuse `PR-355`'s existing `abortAndScrubInactiveSlot_()` helper; no sector-0 erase logic is duplicated.
- **256-byte `.sig` check before `Update.begin()`:** `_uploadSigBuf` is 512 bytes, so checking `_uploadSigLen != 256u` rejects missing (`0`), truncated (`1..255`), oversized (`257..512`), and overflowed (`> 512`, capped at `512`) signatures before allocating `MbedTLSSignatureVerifier`, before `DeepStackExecutor::awaitAllIdle()`, and before `Update.begin()`. `finaliseSignedUpload()` retains its `sigLen == 0` guard as defense-in-depth.
- **No portal JS edit required:** `modules/OTAUpdateManager/web/ota.js:819-821` already appends `'signature'` before `'firmware'`, so neither `ota.js` nor `include/portal_assets/ota_js.hpp` is modified.
- **Wave Plan:** `WO-360.1` and `WO-360.2` have 100% disjoint `allowed_files` (Wave 1). Executed cleanly one at a time on stacked branches to avoid `.memory/` worktree collisions.
- **Native Verification:** `WO-360.1` runs `pio_test` (`environment: "native"`, `filter: "test_unit/test_otaUpdateManager"`) via `pio-antigravity_pio` MCP (confirming non-zero test count in `.pio-mcp-workspace/logs/test/latest-test.log`) in addition to static lint checks. Full `verification_floor` runs before Step 6A audit.

## 4. Outcome & Session Log
