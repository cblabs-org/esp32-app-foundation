---
schema_version: 1
pr_id: PR-360
github_pr: null
audit_round: 1
head_sha: 5581fae6a6be9ccf1a9ee923fb5be5b544cc20c2
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: edge_cases
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L3418-L3439
  summary: 'NormalBootUploadRejectHandler returns HTTP 409 with "Connection: close"
    and ESP_FAIL without draining the request body. On real esp32dev lwIP, clients
    that transmit a ~1.4 MB body immediately without "Expect: 100-continue" (e.g.,
    curl -H "Expect:" or Python requests) may observe TCP RST / Connection reset by
    peer before reading the 409 JSON body, whereas "Expect: 100-continue" clients
    read 409 cleanly. This matches vendored PsychicWebHandler.cpp:33-34 and prevents
    stalling single-worker httpd.'
  remediation: 'Verify both "Expect: 100-continue" (default curl) and immediate-body
    clients during the mandatory physical esp32dev hardware gate (PROGRAM.md Invariant
    5).'
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L2538-L2558
  summary: A second .sig multipart field arriving after .bin chunk 0 has already started
    overwrites _uploadSigBuf and _uploadSigLen. Security remains fail-closed (RSA-2048
    verification fails with HTTP 403), so signing cannot be bypassed, but malformed
    requests with duplicate .sig parts fail later rather than ignoring trailing .sig
    parts.
  remediation: Optionally ignore .sig chunks once _uploadUpdateStarted is true in
    a future cleanup PR.
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  line_range: L3779-L3798
  summary: 'ManualUpload_UnsignedAllowedWhenPublicKeyNull is guarded by #ifdef OTA_ALLOW_UNSIGNED
    and is therefore skipped in the default fail-closed native test run (68/68 executed
    tests passed). This is expected for the default build configuration.'
  remediation: None required for default fail-closed CI; optionally run an explicit
    -DOTA_ALLOW_UNSIGNED native build if unsigned-OTA regression coverage is desired.
- id: NON-BLOCKING-4
  axis: scope_hygiene
  file_path: .agents/plugins/principal-architect-workspace/pr-360-ota-upload-hardening/PROJECT.md
  line_range: L33-L49
  summary: 'Systematic off-by-one WO commit_sha metadata (same pattern noted in PR-355):
    WO-360.1 lists 731267e5 (approve-plan commit) instead of 504b9e0f, and WO-360.2
    lists 504b9e0f instead of c1e7f7fd.'
  remediation: Correct or note the WO commit_sha mapping during PR-360 close-out and
    inspect the pa wo commit-stamping order separately.
---

<!-- pa:audit pr_id=PR-360 round=1 head_sha=5581fae6a6be9ccf1a9ee923fb5be5b544cc20c2 verdict=APPROVED blocking=0 major=0 minor=4 -->

# Cold-Firewall Audit — PR-360 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 4 non-blocking)

- **PR:** `PR-360` (`feat/pr-360-ota-upload-hardening`, base `feat/pr-355-ota-rollback-and-error-recovery` @ `6fd510dff02ce8f28934bf21804be4378d1f33ba`)
- **Programme:** `prog-esp32dev-hardening`
- **Round:** 1
- **Evaluated HEAD:** `5581fae6a6be9ccf1a9ee923fb5be5b544cc20c2`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`


## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | All 5 PR-360 charter goals met: immediate `ESP_FAIL` on Normal-boot `handleSignedUpload()` + pre-body `PsychicHandler` returning HTTP `409` (`ota_boot_required`, `Connection: close`) + `ESP_FAIL`; premature `snapshotActiveToPrevious()` + `save()` removed before `Update.begin()`; 256-byte RSA-2048 `.sig` enforced before `.bin` chunk 0 (respecting `OTA_ALLOW_UNSIGNED`); `ota-e2e-test-plan.md` and `ota-update-system.md` updated accurately for `.sig`-first order, pre-`Update.begin()` rejection, single snapshot, and single-worker `httpd` concurrency (`#359` Option A); unit tests added and legacy tests updated. |
| `invariants` | PASS | Fail-closed guarantees preserved; `PR-355`'s `abortAndScrubInactiveSlot_()` reused with zero duplication; no second `httpd` worker added (`#359` Option B rejected); `_uploadSigBuf` zeroed on rejection; no premature non-terminal `OTA_PROGRESS` event emitted on missing/bad-length `.sig`; `esp32dev` builds cleanly (Flash 87.0%, RAM 18.1%). |
| `edge_cases` | PASS (2 non-blocking) | Missing (0 B), truncated (128 B, 255 B), oversized (257 B), and overflowed (600 B, capped at 512 B) `.sig` parts all rejected before verifier allocation, `awaitAllIdle()`, and `Update.begin()`; trailing `.sig` on aborted request drains without wiping `_uploadErrorMsg` via `sameAbortedRequest`. Two non-blocking notes on TCP `RST` timing for non-`100-continue` clients and duplicate `.sig` after `.bin` chunk 0. |
| `test_quality` | PASS (1 non-blocking) | Native `test_unit/test_otaUpdateManager` passed **68/68** tests including 5 new PR-360 tests verifying pre-`Update.begin()` zero-write/zero-erase, `Connection: close` + JSON `409` + `ESP_FAIL` pre-body handler, and commit-only manifest snapshotting. `ManualUpload_UnsignedAllowedWhenPublicKeyNull` is `#ifdef OTA_ALLOW_UNSIGNED`-guarded (expected for default fail-closed build). |
| `scope_hygiene` | PASS (1 non-blocking) | All 7 code/stub/test/doc files strictly inside `charter.allowed_modules`. `charter_hash` locked and unchanged. Uncommitted `.memory/` Stop-hook updates untouched. Minor off-by-one `commit_sha` metadata in `PROJECT.md`. |


## 2. Vendored `PsychicHttp` & Middleware Verification

Independently inspected `.pio/libdeps/esp32dev/PsychicHttp/src/` and `modules/WebServer/WebServer.cpp`:
- `MultipartProcessor::_handleUploadByte()` (`MultipartProcessor.cpp:131-132`) discards the return value of `_uploadCallback`.
- `PsychicUploadHandler::_basicUploadHandler()` (`PsychicUploadHandler.cpp:90-92`) breaks immediately when `_uploadCallback` returns `err != ESP_OK`.
- `PsychicWebHandler::handleRequest()` (`PsychicWebHandler.cpp:33-34, 38`) calls `request->loadBody()` before invoking a lambda handler and uses the exact `response->send(...); return ESP_FAIL;` pattern to close the keep-alive socket without draining unread body bytes.
- `PsychicHttpServer::_process()` (`PsychicHttpServer.cpp:521-527`) and `PsychicHandler::process()` (`PsychicHandler.cpp:129-148`) dispatch `NormalBootUploadRejectHandler` directly without invoking `loadBody()` or `MultipartProcessor::process()`.
- `WebServer.cpp` global middlewares (auth, `Cache-Control: no-store`, body-size limit) do not read the body, and `/api/ota/upload` is exempted from the 4 KB JSON cap via `s_uploadLimits` (`WebServer.cpp:855-863`).
- `modules/OTAUpdateManager/web/ota.js:819-821` already appends `signature` before `firmware`; no portal JS or `include/portal_assets/ota_js.hpp` edit required.


## 3. Verification Evidence

- **Native unit tests (`.pio-mcp-workspace/logs/test/latest-test.log`):** `native:test_unit/test_otaUpdateManager` — **68/68 PASSED** (00:00:03.556)
- **Hardware build (`.pio-mcp-workspace/logs/build/build-2026-12-19T23-50-58-630Z-74801da7.log`):** `esp32dev` — **SUCCESS** (RAM: 18.1% / 59,260 B; Flash: 87.0% / 1,367,931 B; `[web-tests] All web tests passed (111 passed)`)
- **Independently executed in this audit:**
  - `python3 scripts/check_newlib_printf.py`: PASS (0 violations)
  - `python3 scripts/lint_includes.py`: PASS (0 boundary violations, 0 circular dependencies)
  - `python3.13 -m pytest -p no:cacheprovider scripts/tests/`: PASS (233 passed in 1.90s)
  - `python3 scripts/doc_lint.py`: PASS (exit 0)
  - `python3 scripts/check_doc_cpp_samples.py`: PASS (50 contracts, 42 samples, 0 failed)
- **Mandatory physical gate (`PROGRAM.md` Invariant 5):** Physical `esp32dev` re-verification (`ota_e2e.py`) remains required before final human merge.
