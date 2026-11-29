---
schema_version: 1
charter:
  pr_id: PR-332
  programme_id: prog-ota-stabilisation
  slug: pr-332-ota-core-safety
  title: 'fix(ota): core correctness, manual upload lifecycle, PROJECT_VER injection,
    and security hardening'
  branch: feat/pr-332-ota-core-safety
  base_branch: main
  depends_on: []
  allowed_modules:
  - CMakeLists.txt
  - sample-app/CMakeLists.txt
  - template-app/CMakeLists.txt
  - include/publicKey.hpp
  - include/types/FrameworkConfig.hpp
  - include/interfaces/IWebContributor.hpp
  - lib/OTADownloadEngine/
  - lib/OTAManifest/
  - modules/OTAUpdateManager/
  - modules/WebServer/
  - modules/Application/Application.cpp
  - scripts/inject_version.py
  - scripts/generate_keys.sh
  - scripts/tests/
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_ota_fail_closed/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_ota_manifest/
  - test/test_unit/test_webServer/
  - test/web/tests/ota.spec.ts
  - test/web/mocks/
  - docs/developer/ota-update-system.md
  - docs/developer/security.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: cdb134b1e16e8dd0d5f6d0f15b90381fe750039fbc40cf67d4ed85c7e892241c
status: GRADUATED
approved_at: '2026-11-28T23:50:07.752009Z'
github_pr: null
work_orders:
- id: WO-332.1
  slug: wo1-upload-version-keys-stack
  title: Fix manual upload 413/2 MiB limit, OTAManifest heap scope, manual upload
    lifecycle, publicKey.hpp, and PROJECT_VER propagation
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: ffc11152b3207a177cc731abbf9fdcf862a2705f
- id: WO-332.2
  slug: wo2-engine-security-channel-ui
  title: Harden OTADownloadEngine, anti-rollback, rollback, ota_signature, releaseNotesUrl,
    and ota.js
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 05061b3372d02b722e12e8edd702f01eaca69996
- id: WO-332.3
  slug: wo3-tests-and-docs
  title: Add comprehensive unit tests, pytest suite, Playwright tests, and developer
    docs for PR-332
  complexity: standard
  status: COMPLETED
  attempts: 3
  commit_sha: a68f68ff01e83bf7e418bee76756d728d8c61a51
---

# PR-332 — fix(ota): core correctness, manual upload lifecycle, PROJECT_VER injection, and security hardening

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Stabilise the core OTA subsystem, fix all P0 blockers preventing manual upload and Gate 3 verification, and harden P1 security/channel-switching paths:
1. **Manual Upload HTTP 413 & 2 MiB Limit (`modules/WebServer/`, `include/interfaces/IWebContributor.hpp`):**
   - Fix `WebServerManager` global middleware (`WebServer.cpp`) returning `413 Payload too large` for binary uploads (`POST /api/ota/upload` matched `/api/ota` contributor's 4096 B `getMaxPostBody()` cap). Keep 4096 B cap on JSON endpoints (`/api/ota`, `/api/ota/check`, `/api/ota/rollback`, `/api/ota/upload/sig`) while exempting/sizing streaming upload endpoints cleanly (e.g., via virtual `IWebContributor::getMaxUploadSize()` or upload handler route exemption).
   - Size `server.maxUploadSize` dynamically from partition sketch space (`ESP.getFreeSketchSpace()`, capped safely up to 4 MiB) rather than PsychicHttp's 2 MiB `MAX_UPLOAD_SIZE` default so consumer apps ~1.8–2.1 MB (e.g. Echenon) can upload.
2. **`OTAManifest` 10.2 KB Stack Blowup (`modules/OTAUpdateManager/`):**
   - Remove stack-allocated `OTAManifest manifest{};` (~10.2 KB inside 16 KB `ota_worker` task) in `performUpdateTask()`. Parse inside a short-lived heap scope (`std::unique_ptr<OTAManifest>`), copy out a compact `ResolvedOtaAsset` descriptor (~600 B), and release `OTAManifest` before TLS handshake and `Update.write()`.
3. **Manual Upload `_uploadAborted` Brick, Stale Signature, & Lifecycle Integration (`modules/OTAUpdateManager/`):**
   - In `handleSignedUpload()`, reset `_uploadAborted = false` on `index == 0` BEFORE checking `_uploadAborted` (fixes permanent brick after one failed upload). Clear `_uploadSigLen = 0` on completion and error/abort.
   - Integrate manual upload into the full OTA lifecycle: reject concurrent pull-OTA/upload with HTTP 409; transition `_state = OTAState::Downloading`; emit `ota.progress` (start, chunks, completion/failure) so BLE pauses and Display shows OTA state; snapshot `ConfigManifest::snapshotActiveToPrevious()`; run `_preRebootHook`, `AUDIT_SYNC`, send HTTP 200, flush (~500 ms), then reboot; on failure/abort call `Update.abort()`, emit `ota.progress(complete=true, success=false)`, set `OTAState::Error`.
4. **`include/publicKey.hpp` Null Termination + RODATA & `scripts/generate_keys.sh`:**
   - Ensure `publicKey.hpp` declares `const` null-terminated (`0x00`) PEM data in flash `.rodata` (no `.dram0.data` placement and no `strlen()` over-read UB in `MbedTLSSignatureVerifier::begin()`). Update `scripts/generate_keys.sh` to emit `const` null-terminated C arrays cleanly.
5. **Gate 3 `PROJECT_VER` Propagation (`scripts/inject_version.py`, `CMakeLists.txt`, `sample-app/CMakeLists.txt`, `template-app/CMakeLists.txt`):**
   - Fix `scripts/inject_version.py` so `PROJECT_VER` propagates into ESP-IDF CMake's `esp_app_desc.c` (`esp_app_desc_t.version == BUILD_VERSION`), eliminating `BinaryVersionMismatch (-16)`. Write `.pio/ota_project_ver.cmake` (`set(PROJECT_VER "<version>")`) in `inject_version.py` and conditionally `include()` it in root, `sample-app`, and `template-app` `CMakeLists.txt` BEFORE `include($ENV{IDF_PATH}/tools/cmake/project.cmake)`. Fix fallback channel `15` → `3` in `inject_version.py`. Verify `esp32s3nano` `.pio/build/esp32s3nano/firmware.bin` header (`0x30` offset) matches `BUILD_VERSION`.
6. **`#104` Channel Switching Persistence & Allowlist (`modules/OTAUpdateManager/`, `web/ota.js`):**
   - Persist `_lastCheckedChannel` via `saveModuleConfig()` on confirmed up-to-date and upgrade completions; NEVER persist `_lastCheckedChannel` before a downgrade download succeeds (persist only after flash verification succeeds prior to reboot).
   - Validate `setChannel()` against allowlist `{"stable", "beta", "rc", "dev"}` (return HTTP 400 on invalid values). Add `<option value="rc">` to `modules/OTAUpdateManager/web/ota.js`.
7. **Download Engine, Anti-Rollback, Rollback & Precondition Hardening:**
   - `downloadRawFile_()`: add `http.useHTTP10(true)`, explicit timeout, `User-Agent`, full read loop until `bytesRead == payloadLen` (reject partial reads), and remove invalid `esp_task_wdt_reset()` call.
   - `OTADownloadEngine`: fix `millis()` rollover arithmetic (`(millis() - start) < timeout`) across all wait loops; buffer initial incoming bytes until `>= 288 B` (`kAppDescOffset + sizeof(esp_app_desc_t)`) before Gate 3 check so small initial TCP packets never bypass Gate 3; enforce `asset->size` (when `> 0`) and `asset->sha256` (when non-empty).
   - `SECURITY_VERSION` anti-rollback: reject manifests where `channel->securityVersion < stored` pre-flash; in `checkSecurityVersion()`, fail closed (do NOT bless and trigger rollback if running `SECURITY_VERSION < stored`).
   - `rollbackFirmware()`: verify target inactive OTA partition exists and contains a valid bootable image (`esp_ota_get_partition_description()` / partition state), call `_preRebootHook`, log `AUDIT_SYNC`, send HTTP 200 and delay (~500 ms) before `ESP.restart()`.
   - `registerPreconditions()`: report unhealthy/misconfigured when `otaPublicKey == nullptr` and `OTA_ALLOW_UNSIGNED` is not defined.
8. **Portal UI (`modules/OTAUpdateManager/web/ota.js`) & `FrameworkConfig`:**
   - Add `const char* otaReleaseNotesUrl = nullptr;` to `FrameworkConfig`, wire through `Application.cpp` to `OTAUpdateManager`, and expose `release_notes_url` in `GET /api/ota`; render release notes link in `ota.js` only when configured.
   - Fix `sys.ota_running_partition || sys.partition || '?'`, update DRAM headroom check to inspect `heap_max_alloc` accurately (remove false PSRAM stack fallback claim), and HTML-escape `ota.lastError`.

### Non-Goals
- Do NOT implement `#227` EventBus ring buffers or `#226` Part 2 deferral veto (`PR-333`).
- Do NOT implement `#320` PROGMEM MCP schemas, `#321` S3 PSRAM offloading, or `#230` module teardown (`PR-334`).
- Do NOT modify `scripts/deploy_release.py` (`PR-335`), PR `#292` exclusion-zone files (`modules/U8G2Display/`, `modules/U8G2GLDisplay/`), or `README.md`.
- Do NOT push branches or run live firmware uploads with untagged commits.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build & Test Tooling:** Run all PlatformIO native tests (`pio_test(environment="native", ...)`) and firmware builds (`pio_build(environment="esp32s3nano")`) exclusively through `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`, `pio_size_report`) — NEVER invoke raw `pio` CLI in `run_command`.
- **Newlib-Nano & GRAVE-05:** Strictly obey `%u` + `static_cast<unsigned>(...)` (no `%zu`/`%llu`/`PRI*64`) and static function pointers (no stored `std::function`).
- **Verification Requirements:** Every change must be covered by native GoogleTests (`test_otaUpdateManager`, `test_ota_fail_closed`, `test_ota_download_engine`, `test_ota_manifest`, `test_webServer`), pytest (`scripts/tests/`), Playwright (`test/web/tests/ota.spec.ts`), `check_newlib_printf.py`, `doc_lint.py`, `check_doc_cpp_samples.py`, and an inspected `pio_build(environment="esp32s3nano")` `.bin` verifying `esp_app_desc_t.version == BUILD_VERSION`.

## 3. Implementation Plan & Work Order Breakdown

`PR-332` is decomposed into three sequential single-writer Work Orders on `feat/pr-332-ota-core-safety` (base `main`):

| WO ID | Slug | Title | Complexity | Dependencies |
| --- | --- | --- | --- | --- |
| `WO-332.1` | `wo1-upload-version-keys-stack` | Fix manual upload 413/2 MiB limit, OTAManifest heap scope, manual upload lifecycle, publicKey.hpp, and PROJECT_VER propagation | `standard` | Charter locked |
| `WO-332.2` | `wo2-engine-security-channel-ui` | Harden OTADownloadEngine, anti-rollback, rollback, ota_signature, releaseNotesUrl, and ota.js | `standard` | `WO-332.1` |
| `WO-332.3` | `wo3-tests-and-docs` | Add comprehensive unit tests, pytest suite, Playwright tests, and developer docs for PR-332 | `standard` | `WO-332.2` |

### Sequencing & Architectural Notes
1. **`WO-332.1` (P0 Manual Upload, Stack Safety, Public Key RODATA, & `PROJECT_VER` Propagation):**
   - `include/interfaces/IWebContributor.hpp` & `modules/WebServer/WebServer.cpp`: Add `getUploadPath()`/`getMaxUploadSize()` on `IWebContributor`; dynamically size `maxUploadSize` from `ESP.getFreeSketchSpace()` (capped at 4 MiB); exempt exact streaming upload route `/api/ota/upload` from the 4096 B JSON cap while keeping 4096 B on `/api/ota`, `/api/ota/check`, `/api/ota/rollback`, `/api/ota/upload/sig`.
   - `modules/OTAUpdateManager/`: Move `OTAManifest` (~10.2 KB) in `performUpdateTask()` into a short-lived `std::unique_ptr<OTAManifest>` heap scope copied into a compact `ResolvedOtaAsset`; fix `_uploadAborted` reset before check at `index == 0` and clear `_uploadSigLen`/`_uploadSigBuf`; integrate manual upload into the full OTA lifecycle (HTTP 409 concurrency guard, `OTAState::Downloading`, `ota.progress` events, `ConfigManifest::snapshotActiveToPrevious()`, `AUDIT_SYNC`, `_preRebootHook`, HTTP 200 + 500 ms flush before `ESP.restart()`, fail-closed `Update.abort()` + `OTAState::Error`).
   - `include/publicKey.hpp` & `scripts/generate_keys.sh`: Make `public_key_pem` `const` in `.rodata` and null-terminated (`0x00`), and update `scripts/generate_keys.sh` accordingly.
   - `scripts/inject_version.py` & `CMakeLists.txt` (`root`, `sample-app`, `template-app`): Emit `.pio/ota_project_ver.cmake` (`set(PROJECT_VER "...")`) and conditionally include it before `project.cmake`; fix fallback channel `15 -> 3`; guard `Import("env")` for pytest.
   - `test/stubs/platform/`: Align native stubs (`Arduino.h` `String::endsWith`, `PsychicHttp.h` `maxUploadSize`, `esp_app_format.h` 24+8 byte headers, `esp_ota_ops.h`, `Preferences.h` `getUInt`/`putUInt`).
2. **`WO-332.2` (P1 Download Engine, Security Hardening, Channel Persistence `#104`, & Portal UI):**
   - `modules/OTAUpdateManager/OTAUpdateManager.cpp`: Harden `downloadRawFile_()` (`useHTTP10(true)`, explicit timeout, `User-Agent`, full read loop rejecting partial reads, remove invalid `esp_task_wdt_reset()`).
   - `lib/OTADownloadEngine/`: Fix `millis()` rollover arithmetic (`(millis() - start) < timeout`), buffer `>= 288 B` before Gate 3 check, enforce `asset->size` and `asset->sha256` (`OTAError::SizeMismatch`, `OTAError::Sha256Mismatch`).
   - `OTAUpdateManager` security & `#104`: Persist `_lastCheckedChannel` on confirmed up-to-date and post-verification completions (never before downgrade download succeeds); validate `setChannel()` against `{"stable","beta","rc","dev"}`; enforce `SECURITY_VERSION` anti-rollback pre-flash and in `checkSecurityVersion()` (fail-closed -> `rollbackFirmware()`); harden `rollbackFirmware()` with bootable partition check, `_preRebootHook`, `AUDIT_SYNC`, and 500 ms flush; fix `ota_signature` precondition (`Cause::NotConfigured` when `otaPublicKey == nullptr` and `!OTA_ALLOW_UNSIGNED`).
   - `FrameworkConfig::otaReleaseNotesUrl` + `Application.cpp` + `WebServer` + `OTAUpdateManager` + `modules/OTAUpdateManager/web/ota.js`: Wire `otaReleaseNotesUrl`, expose `release_notes_url` in `GET /api/ota` / `status` / `/api/system`, render link in `ota.js` only when configured, add `rc` option, fix `sys.ota_running_partition || sys.partition || '?'`, inspect `heap_max_alloc` accurately without false PSRAM claim, and HTML-escape `ota.lastError`.
3. **`WO-332.3` (Comprehensive Native GoogleTests, Pytest, Playwright, & Documentation):**
   - Expand `test_webServer`, `test_otaUpdateManager`, `test_ota_fail_closed`, `test_ota_download_engine`, `test_ota_manifest`, add `scripts/tests/test_inject_version.py`, update/expand `test/web/tests/ota.spec.ts`, and update `docs/developer/ota-update-system.md` and `docs/developer/security.md`.

## 4. Outcome & Session Log

<!-- pa:graduation-summary start -->
### Graduation Summary (`PR-332` / `pr-332-ota-core-safety` — `GRADUATED`)

- **Completed Date:** 2026-11-28
- **Graduation Mode:** `builtin`
- **Latest Audit:** Round 1 — `APPROVED` (`af1e26e8b365`)

| WO-ID | Status | Attempts | Commit SHA |
|---|---|---|---|
| WO-332.1 | COMPLETED | 1 | `ffc11152b320` |
| WO-332.2 | COMPLETED | 1 | `05061b3372d0` |
| WO-332.3 | COMPLETED | 3 | `a68f68ff01e8` |
<!-- pa:graduation-summary end -->
