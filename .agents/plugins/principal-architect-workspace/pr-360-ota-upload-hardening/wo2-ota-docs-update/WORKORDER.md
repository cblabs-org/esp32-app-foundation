---
schema_version: 1
wo_id: WO-360.2
pr_id: PR-360
title: Update OTA docs for .sig-first order, early rejection, single snapshot, and
  single-worker 409 (#359)
complexity: mechanical
depends_on: []
status: PENDING
allowed_files:
- docs/developer/ota-e2e-test-plan.md
- docs/developer/ota-update-system.md
forbidden_files:
- modules/OTAUpdateManager/
- test/
- include/
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 478c76347604af6ad8d755bc89e0ff7cc19a2bcb5c5ee7be402ddb36fe130421
completion: null
---

# WO-360.2 — Update OTA E2E test plan and update-system docs for .sig-first order, early rejection, single snapshot, and single-worker httpd concurrency (#359 Option A)

## 1. Role & Objective

Synchronise OTA developer documentation with `PR-360` (`#360` early upload rejection, `.sig`-before-`.bin` requirement, single commit-time `ConfigManifest` snapshot; `#359` Option A single-worker `httpd` concurrency behaviour).

## 2. Strict Boundary Box & Constraints

- **Allowed files ONLY:**
  - `docs/developer/ota-e2e-test-plan.md`
  - `docs/developer/ota-update-system.md`
- **No source/test edits.**
- **Keep docs accurate and concise** — follow `docs/developer/` markdown style and pass `scripts/doc_lint.py` and `scripts/check_doc_cpp_samples.py`.

## 3. Line-Item Instructions

### A. `docs/developer/ota-e2e-test-plan.md`
1. **Update NOTE (~lines 72-73):**
   - Replace `"either field order works"` with the new contract: `signature` (`.sig`, 256-byte RSA-2048) **MUST** be sent **before** `firmware` (`.bin`), matching `ota.js`. `handleSignedUpload()` validates `.sig` presence and RSA-2048 length at `.bin` `index == 0` before calling `Update.begin()` (respecting `OTA_ALLOW_UNSIGNED` when `otaPublicKey == nullptr`).
2. **Update curl recipes (`1A` ~line 78, `1B` ~line 104, `1C` ~line 116):**
   - Put `-F "signature=@..."` **before** `-F "firmware=@..."` in all three multipart curl commands (`1A`, `1B` bad-sig test, `1C` valid upload test).
3. **Update `1A` pass criteria (~lines 80-83):**
   - Note that in `BootMode::Normal`, `POST /api/ota/upload` is rejected immediately before reading the multipart body by a pre-body `PsychicHandler` (HTTP `409 Conflict`, `code: "ota_boot_required"`, `Connection: close`, returning `ESP_FAIL` to close the keep-alive socket), and `handleSignedUpload()` also returns `ESP_FAIL` directly.
4. **Update `1B` missing-signature pass criteria (~line 97):**
   - State that missing `.sig` (or wrong-length `.sig`, != 256 bytes for RSA-2048) is rejected at `.bin` `index == 0` **before** `Update.begin()` (zero flash erase/write — `Update.abort()` is not needed for a rejected pre-`begin()` upload), returning HTTP `400` (`"Signature file required"` or `"Invalid signature length (expected 256 bytes)"`), writing `OtaBootResult`, and rebooting back to `BootMode::Normal`.
5. **Update `1D` Concurrency Guard (~lines 129-135, `#359` Option A):**
   - Explicitly note that because `httpd` runs a **single worker task** (no second worker added on no-PSRAM boards), concurrent HTTP requests arriving **during an active streaming multipart upload** may queue or time out while the worker is executing `onUpload` → `Update.write()` (the Web Portal relies on `ota.js` client-side button disabling).
   - Clarify that **non-streaming overlaps** (for example, submitting an upload while a pull-OTA or `checkOnBoot` is in `Checking` / `Downloading`) still return **HTTP `409`** (`"OTA update already in progress"`).

### B. `docs/developer/ota-update-system.md`
1. **Update `POST /api/ota/upload` table row (~line 665):**
   - Specify field order: `Multipart (firmware-*.bin.sig before firmware-*.bin)`.
2. **Update `Manual Signed Upload` section (~lines 667-684):**
   - **Normal-Boot Upload Gate (`HTTP 409`):** note that `OTAUpdateManager::registerRoutes()` registers a lightweight pre-body `PsychicHandler` in `BootMode::Normal` that replies HTTP `409` (`code: "ota_boot_required"`, `Connection: close`) and returns `ESP_FAIL` (closing the keep-alive socket) without reading the request body, and `handleSignedUpload()` also returns `ESP_FAIL` on `!isOtaMaintenance()`.
   - **Upload lifecycle item 2/3/4/5:**
     - `.sig` (256-byte RSA-2048) must precede `.bin`; at `.bin` `index == 0` (when `otaPublicKey != nullptr`), missing or bad-length `.sig` is rejected with HTTP `400` **before** `Update.begin()` (zero flash erase/write).
     - `ConfigManifest::snapshotActiveToPrevious()` + `save()` is called **only once**, inside `finaliseSignedUpload()` right before `Update.end(true)` (never prematurely in `handleSignedUpload()`, avoiding LittleFS wear on failed uploads).
   - **Single-worker `httpd` note (`#359` Option A):** clarify that concurrent requests during an active multipart upload may queue or time out on single-worker `httpd` (non-streaming overlaps still return HTTP `409`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `~/.local/bin/pa wo verify WO-360.2` (executes `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`).
2. Record verification output and exact files modified in `## Completion Report`.
3. Do NOT run `git push`, `git checkout`, `git merge`, or `gh pr *`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

_Pending execution._
