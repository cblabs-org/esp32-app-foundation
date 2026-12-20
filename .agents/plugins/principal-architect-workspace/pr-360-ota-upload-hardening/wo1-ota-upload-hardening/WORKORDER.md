---
schema_version: 1
wo_id: WO-360.1
pr_id: PR-360
title: Early Normal-boot upload rejection, drop duplicate snapshot, require 256B .sig
  before .bin, and unit tests
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- test/stubs/platform/Update.h
- test/stubs/platform/PsychicHttp.h
- test/stubs/platform/mbedtls/pk.h
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
forbidden_files:
- modules/OTAUpdateManager/web/ota.js
- include/portal_assets/ota_js.hpp
- modules/WebServer/WebServer.cpp
- lib/ConfigManifest/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 8f7ea6d18318327fce5bf10a25a47c131253c1a27e5e16b15d6f1997c6894309
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_4a884bec6fcd
  commit_sha: 731267e53397f35814aab1b0736d5f1ec09e0706
  files_modified:
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - test/stubs/platform/PsychicHttp.h
  - test/stubs/platform/Update.h
  - test/stubs/platform/mbedtls/pk.h
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-360.1 — Early Normal-boot upload rejection, remove duplicate ConfigManifest snapshot, require 256-byte .sig before .bin chunk 0, and add native unit tests

## 1. Role & Objective

Implement the firmware and test changes for `PR-360` (`#360` early upload rejection and duplicate snapshot removal) stacked on `PR-355`:
1. Reject Normal-boot uploads immediately in `handleSignedUpload()` (`ESP_FAIL`) and register a pre-body `PsychicHandler` rejector for `POST /api/ota/upload` during `BootMode::Normal` in `registerRoutes()` so real ESP32 hardware replies HTTP `409` (`ota_boot_required`) without draining 1.4 MB or allocating body buffers.
2. Remove the premature `snapshotActiveToPrevious()` + `save()` inside `handleSignedUpload()` before `Update.begin()`, leaving only the authoritative snapshot in `finaliseSignedUpload()` right before `Update.end(true)`.
3. Enforce at `.bin` `index == 0` (when `cfg.otaPublicKey != nullptr`) that a `.sig` part of exactly 256 bytes (RSA-2048) has already been received; otherwise reject with HTTP `400` before calling `Update.begin()` (zero flash erase/write, zero verifier heap alloc). Preserve `OTA_ALLOW_UNSIGNED` behaviour when `cfg.otaPublicKey == nullptr`.
4. Extend native test stubs (`Update.h`, `PsychicHttp.h`, `mbedtls/pk.h`), update existing tests that previously relied on `.bin`-before-`.sig` or omitted `.sig` to pump flash chunks, and add thorough regression unit tests.

## 2. Strict Boundary Box & Constraints

- **Allowed files ONLY:**
  - `test/stubs/platform/Update.h`
  - `test/stubs/platform/PsychicHttp.h`
  - `test/stubs/platform/mbedtls/pk.h`
  - `modules/OTAUpdateManager/OTAUpdateManager.cpp`
  - `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`
- **Do NOT touch:** `ota.js`, `ota_js.hpp`, `WebServer.cpp`, `lib/ConfigManifest/`, docs, or any vendored `.pio/libdeps/` file.
- **Reuse `PR-355` helper:** Call `abortAndScrubInactiveSlot_()` wherever an already-started upload is aborted — never duplicate sector-0 erase logic.
- **Respect `04-mcp-tooling.md`:** Never run raw `pio`, `platformio`, or `esptool` CLI commands. Use `pio-antigravity_pio` MCP (`pio_test`) with **`test_unit/`-qualified** filter `test_unit/test_otaUpdateManager`.
- **Keep pre-existing `.memory/` edits untouched:** Do not commit or discard `.memory/` files.

## 3. Line-Item Instructions

### A. Native test stubs
1. **`test/stubs/platform/Update.h`**:
   - Add minimal call counters (`int beginCalls = 0; int writeCalls = 0; int endCalls = 0; int abortCalls = 0;`) and `void resetMockState()` on `UpdateClass`, incrementing them in `begin()`, `write()`, `end()`, and `abort()`. Keep all default return values identical.
2. **`test/stubs/platform/PsychicHttp.h`**:
   - On `PsychicHandler`, add `virtual ~PsychicHandler() = default;`, `virtual bool canHandle(PsychicRequest* /*request*/) { return true; }`, and `virtual esp_err_t handleRequest(PsychicRequest* /*request*/, PsychicResponse* /*response*/) { return ESP_FAIL; }`.
   - On `PsychicHttpServer`, add a `struct HandlerRoute { std::string uri; int method; PsychicHandler* handler; }; std::vector<HandlerRoute> handlerRoutes;` vector and push to it inside `on(const char* uri, int method, PsychicHandler* handler)` (keeping existing `routes` untouched and still returning `nullptr`). Do NOT double-free `handler` in `~PsychicHttpServer()` (let callers/tests leave it managed as before).
3. **`test/stubs/platform/mbedtls/pk.h`**:
   - Add `inline int& _mockMbedtlsPkVerifyResult() { static int s_res = 0; return s_res; }` and return `_mockMbedtlsPkVerifyResult()` from `mbedtls_pk_verify(...)`. Default is `0` (success), preserving all existing tests.

### B. `modules/OTAUpdateManager/OTAUpdateManager.cpp`
1. **Local constant near `handleSignedUpload()`:**
   - `constexpr size_t kExpectedRsa2048SigLen = 256u;`
2. **Early Normal-boot rejection in `handleSignedUpload()` (~line 2458):**
   - When `!OtaBootState::latchEarly().isOtaMaintenance()`:
     ```cpp
     if (!OtaBootState::latchEarly().isOtaMaintenance()) {
         if (index == 0) {
             ESP_LOGW(TAG, "Upload rejected: POST /api/ota/upload requires OTA maintenance boot");
         }
         return ESP_FAIL;
     }
     ```
3. **Require 256-byte `.sig` before `.bin` `index == 0` (~line 2579):**
   - After cleaning up any stale previous `_uploadUpdateStarted` / `_uploadVerifier` and after the `#ifndef OTA_ALLOW_UNSIGNED` / `cfg.otaPublicKey == nullptr` check (and BEFORE allocating `MbedTLSSignatureVerifier`, BEFORE `publishProgress(0.0f, "Uploading firmware...", false, false)`, BEFORE `DeepStackExecutor::awaitAllIdle()`, and BEFORE `Update.begin()`):
     - If `cfg.otaPublicKey != nullptr`, snapshot `size_t receivedSigLen = 0;` under `_stateMutex`.
     - If `receivedSigLen == 0`:
       - Log `ESP_LOGE(TAG, "Upload: SECURITY ABORT — no signature provided before firmware binary");`
       - Under `_stateMutex`: clear `_uploadSigLen = 0`, `memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf))`, set `_uploadAborted = true`, `_uploadHttpError = 400`, `_uploadErrorMsg = "Signature file required"`, `_state.store(OTAState::Error)`, `_lastOtaError.store(_uploadErrorMsg)`.
       - Call `publishProgress(0.0f, "Signature file required", true, false);`
       - Return `ESP_OK;` (so `finaliseSignedUpload()` returns HTTP `400` JSON `"Signature file required"`, records `OtaBootResult(Failed, 400, "Signature file required")`, audits, and reboots to Normal).
     - Else if `receivedSigLen != kExpectedRsa2048SigLen`:
       - Log `ESP_LOGE(TAG, "Upload: SECURITY ABORT — invalid signature length %u (expected %u)", (unsigned)receivedSigLen, (unsigned)kExpectedRsa2048SigLen);`
       - Under `_stateMutex`: clear `_uploadSigLen = 0`, `memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf))`, set `_uploadAborted = true`, `_uploadHttpError = 400`, `_uploadErrorMsg = "Invalid signature length (expected 256 bytes)"`, `_state.store(OTAState::Error)`, `_lastOtaError.store(_uploadErrorMsg)`.
       - Call `publishProgress(0.0f, "Invalid signature length (expected 256 bytes)", true, false);`
       - Return `ESP_OK;`
     - Note: Move `_state.store(OTAState::Downloading)`, `_lastOtaError.store(nullptr)`, and `publishProgress(0.0f, "Uploading firmware...", false, false);` to right **after** both the `otaPublicKey` check and the `.sig` length check pass (keeping `needAbort` / `abortAndScrubInactiveSlot_()` / `delete oldVerifier` before them), so rejected missing/bad-length `.sig` uploads never emit a misleading `Downloading` transition or `"Uploading firmware..."` 0% event before the terminal failure event.
     - When `cfg.otaPublicKey == nullptr` and `OTA_ALLOW_UNSIGNED` is defined, skip the `.sig` check completely.
     - Keep `finaliseSignedUpload()`'s existing `if (sigLen == 0)` check as defense-in-depth.
4. **Remove duplicate `ConfigManifest` snapshot (~lines 2666-2669):**
   - Delete:
     ```cpp
     if (_configManager != nullptr) {
         _configManager->getManifest().snapshotActiveToPrevious();
         _configManager->getManifest().save();
     }
     ```
     inside `handleSignedUpload()` right before `Update.begin(UPDATE_SIZE_UNKNOWN)`.
   - Keep the authoritative snapshot in `finaliseSignedUpload()` (~lines 2964-2967) right before `Update.end(true)`.
5. **Pre-body Normal-boot rejection handler in `registerRoutes()` (~line 3376):**
   - Define a tiny file-local `PsychicHandler` subclass (no `loadBody()`, no `MultipartProcessor`):
     ```cpp
     class NormalBootUploadRejectHandler : public PsychicHandler {
     public:
         bool canHandle(PsychicRequest* /*request*/) override { return true; }
         esp_err_t handleRequest(PsychicRequest* /*request*/, PsychicResponse* response) override {
             ESP_LOGW(TAG, "Upload rejected: POST /api/ota/upload requires OTA maintenance boot");
             if (response != nullptr) {
                 response->addHeader("Connection", "close");
                 response->send(409, "application/json",
                                "{\"status\":\"error\",\"code\":\"ota_boot_required\",\"msg\":\"Call POST /api/ota {\\\"action\\\":\\\"prepareUpload\\\"} first\"}");
             }
             return ESP_FAIL; // Close underlying keep-alive socket so unread multipart body cannot jam httpd (matches PsychicWebHandler.cpp:33-34)
         }
     };
     ```
   - In `registerRoutes()`, for `POST /api/ota/upload`:
     - If `!OtaBootState::latchEarly().isOtaMaintenance()`, allocate `new (std::nothrow) NormalBootUploadRejectHandler()` (null-check and log error on OOM) and register via `server.on("/api/ota/upload", HTTP_POST, rejectHandler);`.
     - Otherwise (in `BootMode::OtaMaintenance`), allocate and register `PsychicUploadHandler` as before.
   - Note: Guard `NormalBootUploadRejectHandler` cleanly for both Arduino/ESP-IDF and native builds (no Arduino-only APIs used!). Check `PsychicHandler`'s `TAG` access — `TAG` is file-local `static const char* TAG` in `OTAUpdateManager.cpp`, so it's in scope inside an anonymous namespace or file-local class.

### C. `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`
1. **Includes and fixture `SetUp()` / `TearDown()`:**
   - Add `#include <Update.h>` and `#include <mbedtls/pk.h>` to `test_otaUpdateManager.cpp` (neither is currently directly included).
   - Reset `Update.resetMockState()` and `_mockMbedtlsPkVerifyResult() = 0` in `SetUp()` (and reset `_mockMbedtlsPkVerifyResult() = 0` in `TearDown()` so a failing test never leaks into sibling tests).
2. **Update existing tests that intentionally omitted `.sig`, asserted Normal-boot `ESP_OK`, or sent `.bin` before `.sig`:**
   - `ProgressRingBuffer_PreservesEightNonTerminalAndTerminalSlots` (~lines 786-867): send a 256-byte `.sig` first with `_mockMbedtlsPkVerifyResult() = -1` so all 10 chunks stream, `finaliseSignedUpload()` returns `403` (update line 832 assertion from `400` to `403`), and the reserved terminal slot is verified; then set `_mockMbedtlsPkVerifyResult() = 0` for the retry upload (`200`).
   - `ProgressThrottling_SuppressesSmallFastDeltasAndPublishesThresholds` (~lines 869-948): same pattern — send 256-byte `.sig` first with `_mockMbedtlsPkVerifyResult() = -1` so all chunks stream and throttle identically, `finaliseSignedUpload()` returns `ESP_FAIL` (`403`), then reset to `0` for `req2` (`200`).
   - `NormalBoot_DirectUploadRejectedWith409AndNoFlashWrite` (~lines 1537-1566): update lines 1551–1552 to expect `ESP_FAIL` (instead of `ESP_OK`) and assert `Update.beginCalls == 0` and `Update.writeCalls == 0`.
   - `ManualUpload_ResetAbortedOnRetry_AndClearsStaleSig` (~line 411): still passes (HTTP `400`, `"Signature file required"`), and now also verify `Update.beginCalls == 0` on the missing-`.sig` attempt!
   - `UploadWindow` missing-signature `OtaBootResult` test (~line 1898): still passes (`400`, `"Signature file required"`, `OtaBootResult(Failed, 400, "Signature file required")`), and assert `Update.beginCalls == 0` / `Update.writeCalls == 0`.
   - `ManualUpload_..._TrailingSig...` (Issue #336 Run 3, ~lines 2000-2039): update to send `.sig` (256 bytes) before `.bin` chunk 1 (keeping the `tick()` wraparound race coverage intact).
   - `ManualUpload_RealStallTimeout_TrailingSigDoesNotResetSessionOrWipeError` (~lines 2041-2076): send `.sig` (256 bytes) before `.bin` chunk 1 so the upload enters `Downloading` before the 30 s stall timeout fires, then verify trailing `.bin` chunk 2 / duplicate `.sig` does not wipe `"Upload timed out"`.
   - `ManualUpload_AbandonedDeadTcpTimeout_NewUploadWithSigFirstSucceeds` (~lines 2078-2131): send `.sig` (256 bytes) before `.bin` in step 1 and step 2b so the upload starts before timing out.
   - `UploadAbort_ErasesFirstSectorOfInactiveSlot` (~lines 3339-3364): send a 256-byte `.sig` with `_mockMbedtlsPkVerifyResult() = -1` so `Update.begin()` runs and `finaliseSignedUpload()` rejects with HTTP `403` (update line 3358 assertion from `400` to `403`) and calls `abortAndScrubInactiveSlot_()` (sector 0 erased once).
3. **Add new PR-360 unit tests:**
   - `NormalBoot_HandleSignedUploadReturnsEspFailImmediately`: in `BootMode::Normal`, calling `handleSignedUpload()` on chunk 0 returns `ESP_FAIL`, `Update.beginCalls == 0`, `Update.writeCalls == 0`.
   - `NormalBoot_RegisterRoutesRejectsUploadPreBody409`: in `BootMode::Normal`, `manager.registerRoutes(server)` registers a `PsychicHandler` on `POST /api/ota/upload` (`server.handlerRoutes`) whose `handleRequest()` returns `ESP_FAIL` (closes keep-alive socket per `PsychicWebHandler.cpp:33-34`), sends HTTP `409` with `code: "ota_boot_required"`, and sets header `Connection: close`.
   - `ManualUpload_MissingSigRejectedBeforeUpdateBegin`: in `BootMode::OtaMaintenance` with `cfg.otaPublicKey != nullptr`, sending `.bin` without `.sig` leaves `Update.beginCalls == 0`, `Update.writeCalls == 0`, `_mockPartitionState().eraseCalls == 0`, and `finaliseSignedUpload()` returns `ESP_FAIL` with HTTP `400` `"Signature file required"`.
   - `ManualUpload_BadSigLengthRejectedBeforeUpdateBegin`: test short `.sig` (128 bytes), 255 bytes, 257 bytes, and oversized `.sig` (600 bytes, capped at 512) — each rejects before `Update.begin()` (`beginCalls == 0`, `writeCalls == 0`, `eraseCalls == 0`) with HTTP `400` `"Invalid signature length"`.
   - `ManualUpload_ValidSigFirstFlow_SnapshotsOnlyOnCommit`: seed `manifest.updateActive("ota", 6)` / `updatePrevious("ota", 0)`; after valid 256-byte `.sig` + `.bin` chunks, assert `manifest.getPreviousVersion("ota") == 0` **before** `finaliseSignedUpload()`. Verify a **failed** `finaliseSignedUpload()` (via `_mockMbedtlsPkVerifyResult() = -1`) leaves `manifest.getPreviousVersion("ota") == 0` (never snapshotted). Then retry with `_mockMbedtlsPkVerifyResult() = 0` and verify `finaliseSignedUpload()` returns `200` and `manifest.getPreviousVersion("ota") == 6`.
   - `ManualUpload_UnsignedAllowedWhenPublicKeyNull` (guarded by `#ifdef OTA_ALLOW_UNSIGNED` if defined, or explicitly note in Completion Report if `native` env does not define `OTA_ALLOW_UNSIGNED` — check `platformio.ini` `[env:native]` first so you test the actual build flag cleanly!).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run native unit tests via **`pio-antigravity_pio` MCP** (NO raw `pio` CLI):
   - Call `pio_test` with `projectDir: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `environment: "native"`, `filter: "test_unit/test_otaUpdateManager"`.
   - Read `.pio-mcp-workspace/logs/test/latest-test.log` and confirm **non-zero** test case count and 0 failures!
2. Run `~/.local/bin/pa wo verify WO-360.1`. (Note: if uncommitted `.memory/` files trip hygiene, report back — do NOT drop `stash@{0}`!)
3. Record exact test count, command outputs, and files modified in `## Completion Report`.
4. Do NOT run `git push`, `git checkout`, `git merge`, or `gh pr *`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes (5 `allowed_files` modified)
- [`test/stubs/platform/Update.h`](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/test/stubs/platform/Update.h): Added `beginCalls`, `writeCalls`, `endCalls`, `abortCalls` counters and `resetMockState()` to `UpdateClass`.
- [`test/stubs/platform/PsychicHttp.h`](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/test/stubs/platform/PsychicHttp.h): Added virtual destructor, `canHandle()`, and `handleRequest()` on `PsychicHandler`; added `HandlerRoute` / `handlerRoutes` vector on `PsychicHttpServer` and populated it in `on(uri, method, PsychicHandler*)` without double-freeing handlers.
- [`test/stubs/platform/mbedtls/pk.h`](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/test/stubs/platform/mbedtls/pk.h): Added `_mockMbedtlsPkVerifyResult()` (default `0`) returned by `mbedtls_pk_verify(...)`.
- [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/modules/OTAUpdateManager/OTAUpdateManager.cpp):
  - Added `static constexpr size_t kExpectedRsa2048SigLen = 256u;`.
  - Changed Normal-boot early rejection in `handleSignedUpload()` from `ESP_OK` to `ESP_FAIL`.
  - Enforced 256-byte `.sig` received before `.bin` `index == 0` when `cfg.otaPublicKey != nullptr` (rejecting `0` with HTTP `400` `"Signature file required"` and `!= 256` with HTTP `400` `"Invalid signature length (expected 256 bytes)"` before `MbedTLSSignatureVerifier`, `DeepStackExecutor::awaitAllIdle()`, and `Update.begin()`), and moved `OTAState::Downloading` / `"Uploading firmware..."` transition after both `otaPublicKey` and `.sig` length checks pass. Skipped when `cfg.otaPublicKey == nullptr` under `OTA_ALLOW_UNSIGNED`.
  - Removed the premature `ConfigManifest::snapshotActiveToPrevious()` + `save()` before `Update.begin()`, preserving only the authoritative snapshot in `finaliseSignedUpload()` right before `Update.end(true)`.
  - Added file-local `NormalBootUploadRejectHandler` in `registerRoutes()` for `!OtaBootState::latchEarly().isOtaMaintenance()`, returning HTTP `409` (`code: "ota_boot_required"`, `Connection: close`) and `ESP_FAIL` without reading the request body.
- [`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp):
  - Included `<Update.h>` and `<mbedtls/pk.h>`; reset `Update.resetMockState()` and `_mockMbedtlsPkVerifyResult() = 0` in `SetUp()` and `TearDown()`.
  - Updated existing tests: `ManualUpload_ResetAbortedOnRetry_AndClearsStaleSig`, `ProgressRingBuffer_PreservesEightNonTerminalAndTerminalSlots`, `ProgressThrottling_SuppressesSmallFastDeltasAndPublishesThresholds`, `NormalBoot_DirectUploadRejectedWith409AndNoFlashWrite`, `MaintenanceBoot_WifiTimeoutUploadTimeoutAndPullErrorsPersistOutcome`, `ManualUpload_TickWithStaleCurrentMillis_DoesNotAbortUpload`, `ManualUpload_RealStallTimeout_TrailingSigDoesNotResetSessionOrWipeError`, `ManualUpload_AbandonedDeadTcpTimeout_NewUploadWithSigFirstSucceeds`, and `UploadAbort_ErasesFirstSectorOfInactiveSlot`.
  - Added PR-360 tests: `NormalBoot_HandleSignedUploadReturnsEspFailImmediately`, `NormalBoot_RegisterRoutesRejectsUploadPreBody409`, `ManualUpload_MissingSigRejectedBeforeUpdateBegin`, `ManualUpload_BadSigLengthRejectedBeforeUpdateBegin`, `ManualUpload_ValidSigFirstFlow_SnapshotsOnlyOnCommit`, and `#ifdef OTA_ALLOW_UNSIGNED` `ManualUpload_UnsignedAllowedWhenPublicKeyNull`.
  - Note: `[env:native]` in `platformio.ini` does **not** define `OTA_ALLOW_UNSIGNED`, so `ManualUpload_UnsignedAllowedWhenPublicKeyNull` is compiled only when `OTA_ALLOW_UNSIGNED` is explicitly defined.

### Verification Status
- `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py`: **PASS** (`check_newlib_printf: OK (0 violations)`, no architectural boundary violations, no circular dependencies).
- `pio-antigravity_pio` MCP `pio_test` (`environment: "native"`, `filter: "test_unit/test_otaUpdateManager"`): **PASS (executed by PA)** — `68 test cases: 68 succeeded in 00:00:03.556` (verified in `.pio-mcp-workspace/logs/test/latest-test.log`; all 5 new PR-360 tests passed: `NormalBoot_HandleSignedUploadReturnsEspFailImmediately`, `NormalBoot_RegisterRoutesRejectsUploadPreBody409`, `ManualUpload_MissingSigRejectedBeforeUpdateBegin`, `ManualUpload_BadSigLengthRejectedBeforeUpdateBegin`, `ManualUpload_ValidSigFirstFlow_SnapshotsOnlyOnCommit`).
- Pre-existing `.memory/` modifications left untouched; no git commit/stash/checkout performed.

### Diff Stat (allowed files only)
```
modules/OTAUpdateManager/OTAUpdateManager.cpp      |  80 +++++-
test/stubs/platform/PsychicHttp.h                  |  15 +-
test/stubs/platform/Update.h                       |  20 +-
test/stubs/platform/mbedtls/pk.h                   |   3 +-
test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp | 276 ++++++++++++++++++++-
5 files changed, 366 insertions(+), 28 deletions(-)
```
