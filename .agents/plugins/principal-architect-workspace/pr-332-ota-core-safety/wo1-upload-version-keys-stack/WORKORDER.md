---
schema_version: 1
wo_id: WO-332.1
pr_id: PR-332
title: Fix manual upload 413/2 MiB limit, OTAManifest heap scope, manual upload lifecycle,
  publicKey.hpp, and PROJECT_VER propagation
complexity: standard
status: COMPLETED
allowed_files:
- CMakeLists.txt
- sample-app/CMakeLists.txt
- template-app/CMakeLists.txt
- scripts/inject_version.py
- include/publicKey.hpp
- scripts/generate_keys.sh
- include/interfaces/IWebContributor.hpp
- modules/WebServer/WebServer.cpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/stubs/platform/Arduino.h
- test/stubs/platform/PsychicHttp.h
- test/stubs/platform/esp_app_format.h
- test/stubs/platform/esp_ota_ops.h
- test/stubs/platform/Preferences.h
- test/stubs/platform/HTTPClient.h
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
max_attempts: 5
max_structural_failures: 2
spec_hash: eabfc775107bdc408b3fd8db7f972ea9dab96f8dc6c933583a8bcf367c7a828a
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_36ea6b862a1e
  commit_sha: ffc11152b3207a177cc731abbf9fdcf862a2705f
  files_modified:
  - CMakeLists.txt
  - include/interfaces/IWebContributor.hpp
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/WebServer/WebServer.cpp
  - sample-app/CMakeLists.txt
  - scripts/generate_keys.sh
  - scripts/inject_version.py
  - template-app/CMakeLists.txt
  - test/stubs/platform/Arduino.h
  - test/stubs/platform/HTTPClient.h
  - test/stubs/platform/Preferences.h
  - test/stubs/platform/PsychicHttp.h
  - test/stubs/platform/esp_app_format.h
  - test/stubs/platform/esp_ota_ops.h
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-332.1 — Fix manual upload 413/2 MiB limit, OTAManifest heap scope, manual upload lifecycle, publicKey.hpp, and PROJECT_VER propagation

## 1. Role & Objective

You are executing `WO-332.1` on branch `feat/pr-332-ota-core-safety` for `PR-332` (`prog-ota-stabilisation`). Your objective is to resolve the P0 blockers preventing manual web OTA uploads, causing stack blowup in `performUpdateTask()`, leaving `publicKey.hpp` non-const/unterminated in DRAM, and causing `BinaryVersionMismatch (-16)` due to missing CMake `PROJECT_VER` propagation.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** Never touch `docs/design_specification.md`, `README.md`, `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Tooling & Git Discipline:**
  - Read every file inside `.agents/rules/` in filename order before making edits.
  - NEVER use `*` or `**` globs in `run_command`.
  - NEVER mention protected filenames in `run_command`.
  - NEVER run raw `pio`, `platformio`, or `esptool` CLI in `run_command`. Use `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`) for all PlatformIO builds and unit tests.
  - NEVER run branch/remote/PR git commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr`, `gh issue`).
  - Obey Newlib-nano (`%u` + `static_cast<unsigned>(...)`, never `%zu`/`%llu`/`PRI*64`) and GRAVE-05 (no stored `std::function`).

## 3. Line-Item Instructions

### 3.1 Manual Upload HTTP 413 & Dynamic `maxUploadSize` (`include/interfaces/IWebContributor.hpp`, `modules/WebServer/WebServer.cpp`, `modules/OTAUpdateManager/`)
1. In `include/interfaces/IWebContributor.hpp`:
   - Add two virtual methods with backward-compatible defaults:
     - `virtual const char* getUploadPath() const { return nullptr; }` (exact route path for streaming binary upload endpoint, e.g. `"/api/ota/upload"`).
     - `virtual size_t getMaxUploadSize() const { return 0; }` (0 means defer to server's dynamic `maxUploadSize`).
   - Update the header's `Exported Classes` comment block cleanly.
2. In `modules/WebServer/WebServer.cpp`:
   - In `WebServerManager::begin()`: compute `size_t dynamicUploadSize`:
     - Query `int freeSketch = ESP.getFreeSketchSpace();`
     - If `freeSketch > 0`: `dynamicUploadSize = std::min(static_cast<size_t>(freeSketch) + 4096u, static_cast<size_t>(4u * 1024u * 1024u));` (adds 4 KB headroom for multipart boundary + `.sig` while capping safely at 4 MiB).
     - Else: `dynamicUploadSize = 2048u * 1024u;` (2 MiB fallback).
     - Assign `_httpServer.maxUploadSize = dynamicUploadSize;`, and if `_httpsServer != nullptr`, `_httpsServer->maxUploadSize = dynamicUploadSize;` (on both native stub and hardware).
   - Build a `static std::vector<BodyLimitEntry> s_uploadLimits;` alongside `s_bodyLimits` from contributors where `contributor->getUploadPath() != nullptr`:
     - Use `contributor->getMaxUploadSize()` if `> 0`, otherwise `dynamicUploadSize`.
   - In the global POST/PUT body-size middleware (`WebServer.cpp` around line 578):
     - First check `s_uploadLimits` using **exact path match** (`path == entry.prefix`) so `/api/ota/upload` gets the streaming upload limit while JSON endpoints under `/api/ota` (`/api/ota`, `/api/ota/check`, `/api/ota/rollback`, `/api/ota/upload/sig`) fall through to `s_bodyLimits` and keep the 4096 B cap!
3. In `modules/OTAUpdateManager/OTAUpdateManager.hpp`:
   - Override `const char* getUploadPath() const override { return "/api/ota/upload"; }` (and `getMaxUploadSize()` defaults to `0`, using `dynamicUploadSize`).

### 3.2 `OTAManifest` Heap-Scoped Parsing in `performUpdateTask()` (`modules/OTAUpdateManager/OTAUpdateManager.cpp`)
1. Define a compact `ResolvedOtaAsset` struct (~644 B) inside `OTAUpdateManager.cpp`:
   ```cpp
   struct ResolvedOtaAsset {
       char     channelVersion[kMaxVersionTagLen];
       uint32_t securityVersion;
       char     board[kMaxBoardIdLen];
       char     firmwareUrl[kMaxUrlLen];
       char     signatureUrl[kMaxUrlLen];
       uint32_t size;
       char     sha256[kMaxSha256Len];
   };
   ```
2. In `OTAUpdateManager::performUpdateTask()`, replace `OTAManifest manifest{};` (~10.2 KB stack variable) with a short-lived `{ ... }` block allocating `std::unique_ptr<OTAManifest> manifest(new (std::nothrow) OTAManifest{});`.
   - If `!manifest`: log error, set `_state = OTAState::Error`, `_lastOtaError = "Manifest allocation failed"`, `publishProgress(0.0f, _lastOtaError, true, false)`, return.
   - Inside the block, run `fetchAndVerifyManifest_(*manifest)`, `findChannel(*manifest, _channel)`, SemVer / `#104` check, and `findAssetForBoard(*channel, BOARD_ID)`, copy fields into `ResolvedOtaAsset resolved{}`, and exit the block so the 10.2 KB `OTAManifest` is freed BEFORE `MbedTLSSignatureVerifier`, `FrameworkSecureClient`, TLS handshake, and `Update.write()`.

### 3.3 Manual Upload `_uploadAborted` Reset, Stale Signature Fix, & Lifecycle Integration (`modules/OTAUpdateManager/OTAUpdateManager.hpp`/`.cpp`)
1. Add private state members to `OTAUpdateManager.hpp`:
   - `bool _uploadInProgress = false;`
   - `bool _uploadConflict = false;`
   - `bool _uploadUpdateStarted = false;`
   - `uint16_t _uploadHttpError = 500;`
   - `const char* _uploadErrorMsg = nullptr;`
   - `uint32_t _uploadLastChunkMs = 0;`
   - `size_t _uploadLastReportedBytes = 0;`
2. In `OTAUpdateManager::handleSignedUpload(...)`:
   - At the start of a new upload (`!_uploadInProgress && index == 0`):
     - Check concurrency: if `_state != OTAState::Idle && _state != OTAState::Error`:
       Set `_uploadConflict = true;` and return `ESP_OK` WITHOUT modifying `_state`, `_uploadSigLen`, `_uploadSigBuf`, or `Update`!
     - Otherwise initialize upload session: `_uploadInProgress = true; _uploadConflict = false; _uploadAborted = false; _uploadUpdateStarted = false; _uploadHttpError = 500; _uploadErrorMsg = nullptr; _uploadBinSize = 0; _uploadSigLen = 0; memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf)); _uploadLastReportedBytes = 0; _uploadLastChunkMs = millis();`.
   - If `_uploadConflict`: return `ESP_OK` (drain rejected request cleanly so `finaliseSignedUpload` returns HTTP 409).
   - Update `_uploadLastChunkMs = millis();`.
   - On `isSigField`: keep signature collection into `_uploadSigBuf` (`index == 0` resets `_uploadSigLen = 0`, bounds-checked copy up to `sizeof(_uploadSigBuf)`). Note: if `_uploadAborted`, drain silently and return `ESP_OK`.
   - On `isBinField`:
     - **CRITICAL ORDERING:** If `index == 0`: reset `_uploadAborted = false; _uploadBinSize = 0;` **BEFORE** checking `if (_uploadAborted) return ESP_OK;`!
     - If `_uploadAborted`: return `ESP_OK` (drain remaining chunks; cleanup already performed).
     - On `index == 0`:
       - Set `_state = OTAState::Downloading;` and `publishProgress(0.0f, "Uploading firmware...", false, false);` so BLE pauses and Display shows OTA state.
       - Clean up any previous `_uploadVerifier`.
       - Fail-closed `otaPublicKey` check (`#ifndef OTA_ALLOW_UNSIGNED`): on failure, set `_uploadAborted = true`, `_uploadHttpError = 400`, `_uploadErrorMsg = "OTA public key not configured"`, `_state = OTAState::Error`, `_lastOtaError = _uploadErrorMsg`, `publishProgress(0.0f, _lastOtaError, true, false)`, return `ESP_OK`.
       - Initialize `_uploadVerifier` (if `cfg.otaPublicKey != nullptr`): on failure, set `_uploadAborted = true`, `_uploadHttpError = 500`, `_uploadErrorMsg = "Verifier initialization failed"`, `_state = OTAState::Error`, `_lastOtaError = _uploadErrorMsg`, `publishProgress(0.0f, _lastOtaError, true, false)`, return `ESP_OK`.
       - Validate ESP32 magic byte (`len > 0 && data[0] != 0xE9`): on failure, delete `_uploadVerifier`, clear `_uploadSigLen = 0`, set `_uploadAborted = true`, `_uploadHttpError = 400`, `_uploadErrorMsg = "Invalid firmware binary header (expected 0xE9)"`, `_state = OTAState::Error`, `_lastOtaError = _uploadErrorMsg`, `publishProgress(0.0f, _lastOtaError, true, false)`, return `ESP_OK`.
       - Call `DeepStackExecutor::awaitAllIdle();` and `Update.begin(UPDATE_SIZE_UNKNOWN)`. On failure: delete `_uploadVerifier`, clear `_uploadSigLen = 0`, set `_uploadAborted = true`, `_uploadHttpError = 500`, `_uploadErrorMsg = "Update.begin() failed"`, `_state = OTAState::Error`, `_lastOtaError = _uploadErrorMsg`, `publishProgress(0.0f, _lastOtaError, true, false)`, return `ESP_OK`.
       - Set `_uploadUpdateStarted = true;`.
     - Feed `_uploadVerifier->update(data, len)` and `Update.write(data, len)`: on write mismatch, call `Update.abort()`, `_uploadUpdateStarted = false`, delete `_uploadVerifier`, clear `_uploadSigLen = 0`, set `_uploadAborted = true`, `_uploadHttpError = 500`, `_uploadErrorMsg = "Flash write failed"`, `_state = OTAState::Error`, `_lastOtaError = _uploadErrorMsg`, `publishProgress(0.0f, _lastOtaError, true, false)`, return `ESP_OK`.
     - Advance `_uploadBinSize += len;`. Every >= 65536 bytes (`_uploadBinSize - _uploadLastReportedBytes >= 65536`), compute progress against `request->contentLength()` (clamped `[0.0f, 0.95f]`) and call `publishProgress(p, "Uploading firmware...", false, false);`.
3. In `OTAUpdateManager::finaliseSignedUpload(PsychicResponse* response)`:
   - If `_uploadConflict`: reset `_uploadConflict = false;`, send HTTP `409` `{"status":"error","msg":"OTA update already in progress"}`, return `ESP_OK` (or `ESP_FAIL`? Note: PsychicHttp flushes response cleanly on `ESP_OK`!).
   - Helper lambda/logic for abort/cleanup: if `_uploadUpdateStarted`, call `Update.abort(); _uploadUpdateStarted = false;`; delete `_uploadVerifier`; `_uploadSigLen = 0; memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));`; `_uploadInProgress = false;`.
   - If `_uploadAborted`: send `_uploadHttpError` JSON `{"status":"error","msg":"..."}` (using `_uploadErrorMsg`), ensure `_state = OTAState::Error`, `publishProgress(0.0f, _lastOtaError, true, false)` if not yet published, `AUDIT("ota", "manual_upload_failed", nullptr, _lastOtaError)`, reset `_uploadAborted = false`, return `ESP_FAIL`.
   - If `_uploadBinSize == 0`: clean up, set `_state = OTAState::Error`, `_lastOtaError = "No firmware binary received"`, `publishProgress(0.0f, _lastOtaError, true, false)`, send `400`, return `ESP_FAIL`.
   - If `cfg.otaPublicKey != nullptr`:
     - If `_uploadSigLen == 0`: clean up, `Update.abort()`, set `_state = OTAState::Error`, `_lastOtaError = "Signature file required"`, `publishProgress(0.0f, _lastOtaError, true, false)`, `AUDIT("ota", "manual_upload_failed", nullptr, _lastOtaError)`, send `400`, return `ESP_FAIL`.
     - Transition `_state = OTAState::Verifying;` and verify `_uploadVerifier->verify(_uploadSigBuf, _uploadSigLen)`: on failure, clean up, `Update.abort()`, set `_state = OTAState::Error`, `_lastOtaError = "Signature verification failed"`, `publishProgress(0.0f, _lastOtaError, true, false)`, `AUDIT("ota", "manual_upload_failed", nullptr, _lastOtaError)`, send `403`, return `ESP_FAIL`.
   - Snapshot config manifest before finalizing:
     ```cpp
     if (_configManager != nullptr) {
         _configManager->getManifest().snapshotActiveToPrevious();
         _configManager->getManifest().save();
     }
     ```
   - Call `Update.end(true)`: on failure, clean up, set `_state = OTAState::Error`, `_lastOtaError = "Update finalisation failed"`, `publishProgress(0.0f, _lastOtaError, true, false)`, `AUDIT("ota", "manual_upload_failed", nullptr, _lastOtaError)`, send `500`, return `ESP_FAIL`.
   - On success:
     - Clean up `_uploadVerifier`, clear `_uploadSigLen = 0; memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));`, `_uploadUpdateStarted = false; _uploadInProgress = false;`.
     - Set `_state = OTAState::Complete;`.
     - `publishProgress(1.0f, "Update complete — rebooting...", true, true);`
     - `AUDIT_SYNC("ota", "manual_upload_complete", nullptr, "rebooting");`
     - If `_preRebootHook`: `_preRebootHook(_preRebootHookCtx);`
     - `response->send(200, "application/json", "{\"status\":\"ok\",\"msg\":\"Firmware verified and flashed — rebooting\"}");`
     - `delay(500);`
     - `ESP.restart();`
     - Return `ESP_OK`.
4. In `OTAUpdateManager::tick(uint32_t currentMillis)`:
   - If `_uploadInProgress && (currentMillis - _uploadLastChunkMs) >= 30000u`: abort stalled upload (`Update.abort()` if started, free verifier, clear `_uploadSigLen = 0`, `_uploadInProgress = false`, `_state = OTAState::Error`, `_lastOtaError = "Upload timed out"`, `publishProgress(0.0f, _lastOtaError, true, false)`).
5. In `POST /api/ota` `checkGithub` handler (`OTAUpdateManager.cpp` line 1430):
   - If `_state != OTAState::Idle && _state != OTAState::Error` (or `_uploadInProgress`): return HTTP `409` `{"status":"error","msg":"OTA update already in progress"}`.
6. Also make `handleSignedUpload` and `finaliseSignedUpload` testable (either `public:` or via `friend` / public test accessors, or keeping them public on `OTAUpdateManager` — let's make `handleSignedUpload` and `finaliseSignedUpload` `public:` in `OTAUpdateManager.hpp` or add a clean test-only accessor if needed; making `handleSignedUpload` / `finaliseSignedUpload` `public:` or `friend` is clean and idiomatic).

### 3.4 `include/publicKey.hpp` & `scripts/generate_keys.sh`
1. In `include/publicKey.hpp`:
   - Add `#pragma once` and SPDX-License-Identifier: Apache-2.0 header.
   - Change `unsigned char public_key_pem[]` to `const unsigned char public_key_pem[]` and append `, 0x00` null terminator at the end of the array so it resides in flash `.rodata` and is valid for `strlen()` in `MbedTLSSignatureVerifier::begin()`.
   - Change `unsigned int public_key_pem_len = 451;` to `const unsigned int public_key_pem_len = sizeof(public_key_pem);` (452 bytes including null terminator; `mbedtls_pk_parse_public_key` expects length including `\0`).
2. In `scripts/generate_keys.sh`:
   - Emit `include/publicKey.hpp` (or update the generation command/instructions cleanly) so generated headers always include `#pragma once`, `const unsigned char public_key_pem[]` with trailing `0x00`, and `const unsigned int public_key_pem_len`. Keep the `private_key.pem` overwrite guard intact.

### 3.5 Gate 3 `PROJECT_VER` Propagation (`scripts/inject_version.py` & `CMakeLists.txt`)
1. In `scripts/inject_version.py`:
   - Guard `Import("env")` at top (`try: Import("env") except Exception: env = None`) and call `if env is not None: inject_version()` at bottom so pytest can import the module cleanly.
   - Fix fallback channel on line 160 from `15` to `3` (`Channel::STABLE`), and update the stale docstring comment on line 78 (`stable(3) > rc(2) > beta(1) > dev(0)`).
   - Add helper `write_cmake_project_ver(project_dir, version_str)` that writes `<project_dir>/.pio/ota_project_ver.cmake` containing:
     ```cmake
     # Auto-generated by scripts/inject_version.py — do not edit
     set(PROJECT_VER "<version_str>")
     ```
     (Create `.pio/` if missing, and only overwrite the file if its contents changed so incremental builds stay fast.)
   - Call `write_cmake_project_ver(project_dir, full_version_str)` inside `inject_version()`, resolving `project_dir` via `env.subst("$PROJECT_DIR")` (fallback `os.getcwd()`), and also read `platformio.ini` from `project_dir` (`os.path.join(project_dir, "platformio.ini")`).
2. In `CMakeLists.txt`, `sample-app/CMakeLists.txt`, and `template-app/CMakeLists.txt`:
   - Add **BEFORE** `include($ENV{IDF_PATH}/tools/cmake/project.cmake)`:
     ```cmake
     if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/.pio/ota_project_ver.cmake")
         include("${CMAKE_CURRENT_LIST_DIR}/.pio/ota_project_ver.cmake")
     endif()
     ```

### 3.6 Native Stub Alignment (`test/stubs/platform/`)
1. `Arduino.h`: Implement real `bool endsWith(const char* suffix) const` on `String` (instead of hardcoded `return false;`).
2. `PsychicHttp.h`: Add `unsigned long maxUploadSize = 2048 * 1024;` to `PsychicHttpServer`, and add `std::vector<std::tuple<int, std::string, std::string>> sentResponses;` or similar capture on `PsychicResponse` (preserving existing virtual signatures!) so `test_otaUpdateManager` and `test_webServer` can inspect response codes and bodies.
3. `esp_app_format.h`: Give `esp_image_header_t` (24 bytes) and `esp_image_segment_header_t` (8 bytes) matching ESP-IDF sizes so `kAppDescOffset == 32` and `kAppDescOffset + sizeof(esp_app_desc_t) == 288`.
4. `esp_ota_ops.h`: Add `esp_ota_get_partition_description(const esp_partition_t* partition, esp_app_desc_t* app_desc)` with mockable state for testing `rollbackFirmware()`.
5. `Preferences.h`: Back `getUInt`/`putUInt` with `_map` (or a mockable static/namespace map keyed by `(namespace, key)`) so `checkSecurityVersion()` persists across `Preferences` instances in native unit tests.
6. `HTTPClient.h`: Ensure `connected()` / `getSize()` / `GET()` are clean and stub-compatible.

## 4. Verification, Cryptographic Receipt & Completion Report

1. Run `pio_test(environment="native", projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` for `test_webServer`, `test_otaUpdateManager`, `test_ota_manifest`, `test_ota_download_engine`, `test_ota_fail_closed` and `pio_build(environment="esp32s3nano", projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation")`. Inspect `.pio/build/esp32s3nano/firmware.bin` at offset `0x30` (read-only python3 check) to confirm `esp_app_desc_t.version` equals `BUILD_VERSION`!
2. Run `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py` and confirm exit `0`.
3. Clean any `.memory/` drift, ensure `## Completion Report` in Part II is written cleanly, and run `/Users/mcneillm/.gemini/config/plugins/pa-daemon/bin/pa wo verify WO-332.1`.
4. Report commit SHA, receipt ID, modified files, `esp_app_desc_t.version` output, and exact test/build counts back to the Principal Architect via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->
