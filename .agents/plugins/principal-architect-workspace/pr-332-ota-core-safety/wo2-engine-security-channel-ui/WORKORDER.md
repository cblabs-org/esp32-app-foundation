---
schema_version: 1
wo_id: WO-332.2
pr_id: PR-332
title: Harden OTADownloadEngine, anti-rollback, rollback, ota_signature, releaseNotesUrl,
  and ota.js
complexity: standard
status: COMPLETED
allowed_files:
- include/types/FrameworkConfig.hpp
- modules/Application/Application.cpp
- modules/WebServer/WebServer.hpp
- modules/WebServer/WebServer.cpp
- lib/OTADownloadEngine/OTAError.hpp
- lib/OTADownloadEngine/OTAError.cpp
- lib/OTADownloadEngine/OTADownloadEngine.hpp
- lib/OTADownloadEngine/OTADownloadEngine.cpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- modules/OTAUpdateManager/web/ota.js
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
spec_hash: 6a9ab5b5909a0f036dc910ca5048c0d9f0d9bf0957cfa4cd4440ba160c09f971
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_41a37383fc19
  commit_sha: 05061b3372d02b722e12e8edd702f01eaca69996
  files_modified:
  - include/types/FrameworkConfig.hpp
  - lib/OTADownloadEngine/OTADownloadEngine.cpp
  - lib/OTADownloadEngine/OTADownloadEngine.hpp
  - lib/OTADownloadEngine/OTAError.cpp
  - lib/OTADownloadEngine/OTAError.hpp
  - modules/Application/Application.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/OTAUpdateManager/web/ota.js
  - modules/WebServer/WebServer.cpp
  - modules/WebServer/WebServer.hpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-332.2 — Harden downloadRawFile_(), OTADownloadEngine, anti-rollback, rollbackFirmware(), ota_signature, FrameworkConfig::otaReleaseNotesUrl, and ota.js

## 1. Role & Objective

You are executing `WO-332.2` on branch `feat/pr-332-ota-core-safety` for `PR-332` (`prog-ota-stabilisation`), stacked after `WO-332.1`. Your objective is to harden the OTA download engine, channel switching persistence (`#104`), `SECURITY_VERSION` anti-rollback enforcement, `rollbackFirmware()` partition validation, `ota_signature` precondition, `FrameworkConfig::otaReleaseNotesUrl` wiring, and `ota.js` UI fixes.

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

### 3.1 `downloadRawFile_()` Hardening (`modules/OTAUpdateManager/OTAUpdateManager.cpp`)
1. Add `http.useHTTP10(true);`, `http.setTimeout(8000);`, and `http.setUserAgent(userAgent);` on both the initial CA-pinned request and the default-CA-bundle retry request. (Pass `userAgent` or build `"<appName>/<BUILD_VERSION> (ESP32-http-Update)"`).
2. Remove the invalid `esp_task_wdt_reset();` call on line ~815 (`ota_worker` is NOT subscribed to TWDT during manifest/signature fetches).
3. Replace the single `stream->readBytes(buf, payloadLen)` with a rollover-safe read loop until `totalRead == static_cast<size_t>(payloadLen)`:
   - Check `stream != nullptr`.
   - Loop while `totalRead < static_cast<size_t>(payloadLen)` and `(static_cast<uint32_t>(millis()) - lastActivityMs) < 8000u`:
     - If `stream->available()`, read up to remaining bytes into `buf + totalRead`, advance `totalRead`, reset `lastActivityMs = millis()`.
     - Else if `!http.connected()`, break.
     - Else `delay(1)`.
   - After `http.end()`, if `totalRead != static_cast<size_t>(payloadLen)`, log error and return `false` (reject partial reads!).

### 3.2 `OTADownloadEngine` & `OTAError` Hardening (`lib/OTADownloadEngine/`)
1. In `OTAError.hpp` and `OTAError.cpp`:
   - Add `SizeMismatch = -17` and `Sha256Mismatch = -18` to `enum class OTAError : int8_t` and `otaErrorToString()`.
2. In `OTADownloadEngine.hpp` and `OTADownloadEngine.cpp`:
   - Add `setExpectedSize(uint32_t expectedSize)` (`_expectedSize = expectedSize;`) and `setExpectedSha256(const char* sha256Hex)` (`_expectedSha256[65] = {};`).
   - **Rollover-safe `millis()` arithmetic:** Replace every `millis() < timeout` / `millis() < readDeadline` across `fetchSignature()` and `downloadAndFlash()` with `(static_cast<uint32_t>(millis()) - startMs) < timeoutMs`!
   - **288 B Gate 3 buffering (`downloadAndFlash()` Step 5):**
     - Define `static constexpr size_t kMinHeaderBytes = kAppDescOffset + sizeof(esp_app_desc_t);` (288 bytes on ESP32).
     - When `_expectedVersion[0] != '\0'`, require `static_cast<size_t>(contentLen) >= kMinHeaderBytes` (fail closed with `OTAError::BinaryHeaderInvalid` if smaller).
     - Loop reading into `buf + firstChunkLen` until `firstChunkLen >= minInitialBytes` (where `minInitialBytes = (_expectedVersion[0] != '\0') ? std::min<size_t>(contentLen, kMinHeaderBytes) : 1`, or up to `kChunkSize` if buffered) or timeout (`(millis() - startMs) >= 15000u`) or `!tcp->connected() && !tcp->available()`.
     - If `firstChunkLen < minInitialBytes`, return `OTAError::StreamReadTimeout` (or `BinaryHeaderInvalid`). Never skip Gate 3 due to a small initial TCP packet!
     - If `_expectedVersion[0] != '\0'` and `appDesc->magic_word != ESP_APP_DESC_MAGIC_WORD`, fail closed (`OTAError::BinaryHeaderInvalid`) instead of logging a warning and skipping!
   - **Enforce `asset->size` (`_expectedSize > 0`) and `asset->sha256` (`_expectedSha256[0] != '\0'`):**
     - Pre-flash (Step 3): if `_expectedSize > 0 && static_cast<uint32_t>(contentLen) != _expectedSize`, abort with `OTAError::SizeMismatch`.
     - Post-download (Step 10): if `_expectedSize > 0 && totalWritten != _expectedSize`, `Update.abort(); http.end(); _lastError = OTAError::SizeMismatch; return _lastError;`.
     - Streaming SHA-256: initialize an `mbedtls_md_context_t` (`MBEDTLS_MD_SHA256`) when `_expectedSha256[0] != '\0'`, feed `firstChunkLen` and each subsequent chunk, finalize 32-byte digest before `Update.end()`, format lowercase 64-char hex, and compare case-insensitively with `_expectedSha256` (also rejecting malformed non-64-char `_expectedSha256`). On mismatch -> `Update.abort(); http.end(); _lastError = OTAError::Sha256Mismatch; return _lastError;`. (Free the `mbedtls_md_context_t` on all exit paths cleanly.)
   - Extract pure testable static helpers on `OTADownloadEngine` (e.g., `isTimeoutElapsed(uint32_t startMs, uint32_t nowMs, uint32_t timeoutMs)`, `validateAppDescVersion(const uint8_t* buf, size_t len, const char* expectedVersion, OTAError& outErr)`, `compareSha256Hex(const uint8_t digest[32], const char* expectedHex)`) so native GoogleTests can exercise them directly!
   - In `OTAUpdateManager::performUpdateTask()`: call `engine.setExpectedSize(resolved.size);` and `engine.setExpectedSha256(resolved.sha256);`.

### 3.3 `#104` Channel Switching Persistence & Allowlist (`modules/OTAUpdateManager/OTAUpdateManager.cpp`)
1. In `performUpdateTask()`:
   - **Confirmed up-to-date** (`!(remote > local)` AND `(strcmp(_channel, _lastCheckedChannel) == 0 || _lastCheckedChannel[0] == '\0')`):
     - If `strcmp(_lastCheckedChannel, _channel) != 0`:
       `strlcpy(_lastCheckedChannel, _channel, sizeof(_lastCheckedChannel));`
       and persist via `_configManager->saveModuleConfig(static_cast<IConfigurable*>(this));` (when `_configManager != nullptr`).
   - **Upgrade (`remote > local`) or implicit downgrade (channel changed while `_lastCheckedChannel[0] != '\0'`):**
     - Do **NOT** update or persist `_lastCheckedChannel` before `downloadAndFlash()` succeeds!
     - Only **after** `downloadAndFlash(...) == OTAError::None` succeeds (in Step 11, prior to reboot):
       If `strcmp(_lastCheckedChannel, _channel) != 0`:
         `strlcpy(_lastCheckedChannel, _channel, sizeof(_lastCheckedChannel));`
         if `_configManager != nullptr`: `_configManager->saveModuleConfig(static_cast<IConfigurable*>(this));`
2. In `POST /api/ota` `setChannel` handler (`OTAUpdateManager.cpp`):
   - Validate `ch` against allowlist `{"stable", "beta", "rc", "dev"}` (`isValidChannel(ch)` helper). Return HTTP `400` `{"status":"error","msg":"Invalid channel"}` on any other value.

### 3.4 `SECURITY_VERSION` Anti-Rollback, `rollbackFirmware()`, & `ota_signature` Precondition (`modules/OTAUpdateManager/`)
1. **Anti-rollback (`SECURITY_VERSION`):**
   - Add helper `uint32_t getStoredSecurityVersion() const;` reading `"ota_security"` / `"sec_ver"` from `Preferences` (or `bool checkSecurityVersion()`).
   - In `performUpdateTask()` (pre-flash, right after `findChannel`):
     Read `uint32_t storedSecVer = getStoredSecurityVersion();`
     If `channel->securityVersion < storedSecVer`:
       Log error, `AUDIT("ota", "security_rollback_blocked", nullptr, channel->version)`, set `_state = OTAState::Error`, `_lastOtaError = "Security version rollback rejected"`, `publishProgress(0.0f, _lastOtaError, true, false)`, return!
   - Change `bool checkSecurityVersion();`:
     - If `SECURITY_VERSION < stored`: log `ESP_LOGE(...)`, `AUDIT_SYNC("ota", "security_version_rollback", nullptr, "rolling_back")`, `prefs.end()`, return `false`!
     - If `SECURITY_VERSION > stored`: `prefs.putUInt("sec_ver", SECURITY_VERSION)`, return `true`.
     - If `SECURITY_VERSION == stored`: return `true`.
   - In `markAppValid()`:
     - If `!checkSecurityVersion()`: log error and call `rollbackFirmware(); return;` (do NOT call `esp_ota_mark_app_valid_cancel_rollback()` and do NOT snapshot Golden config!).
2. **`rollbackFirmware()`:**
   - Change return type to `bool rollbackFirmware();` (returns `true` if rollback partition valid & set, `false` otherwise).
   - Look up `const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(NULL);`.
   - Validate `updatePartition != nullptr`, call `esp_app_desc_t desc{}; esp_ota_get_partition_description(updatePartition, &desc)` and require `ESP_OK` and `desc.magic_word == ESP_APP_DESC_MAGIC_WORD`.
   - Call `esp_err_t err = esp_ota_set_boot_partition(updatePartition);` and require `err == ESP_OK`.
   - Log `AUDIT_SYNC("ota", "rollback", nullptr, updatePartition->label)`.
   - Run `_preRebootHook(_preRebootHookCtx)` if set.
   - Delay `500` ms (`delay(500);`) so any HTTP 200 response flushes before `ESP.restart();`.
   - In `POST /api/ota` `rollback` handler:
     - Validate that a valid bootable rollback partition exists BEFORE sending HTTP 200 (or check `canRollback()` helper that verifies `esp_ota_get_next_update_partition` + `esp_ota_get_partition_description` == `ESP_OK`): if invalid, send HTTP `409` `{"status":"error","msg":"No valid rollback partition available"}` and return `ESP_OK` without restarting; if valid, send HTTP `200` `{"status":"ok"}` and call `this->rollbackFirmware();`.
3. **`registerPreconditions()` (`ota_signature`):**
   - Check `auto* self = static_cast<OTAUpdateManager*>(ctx);`.
   - If `self == nullptr || self->_config == nullptr`: return `{false, Cause::Indeterminate}`.
   - If `self->_config->otaPublicKey == nullptr || self->_config->otaPublicKey[0] == '\0'`:
     - Under `#ifdef OTA_ALLOW_UNSIGNED`: return `{false, Cause::FallbackEngaged}`.
     - Under `#else`: return `{false, Cause::NotConfigured}`.
   - Otherwise return `{true, Cause::Met}`.
   - Update message formatter for `Cause::NotConfigured` (`"OTA public key not configured — signed OTA unavailable."`) and `Cause::Indeterminate` (`"OTA module not initialized."`).

### 3.5 `FrameworkConfig::otaReleaseNotesUrl`, `Application.cpp`, `WebServer`, & `modules/OTAUpdateManager/web/ota.js`
1. In `include/types/FrameworkConfig.hpp`:
   - Add `const char* otaReleaseNotesUrl = nullptr;` (optional release notes URL template, e.g. `"https://github.com/org/repo/releases/tag/{version}"`). Update Doxygen header comment.
2. In `modules/WebServer/WebServer.hpp` & `.cpp`:
   - Add `const char* _releaseNotesUrl = nullptr;` and `void setReleaseNotesUrl(const char* url) { _releaseNotesUrl = url; }`.
   - In `/api/system` handler: if `releaseNotesUrl != nullptr && releaseNotesUrl[0] != '\0'`, set `doc["release_notes_url"] = releaseNotesUrl;`.
3. In `modules/Application/Application.cpp`:
   - In Step 15 before `_webServerManager.begin(...)`: if `_config.otaReleaseNotesUrl != nullptr && _config.otaReleaseNotesUrl[0] != '\0'`, call `_webServerManager.setReleaseNotesUrl(_config.otaReleaseNotesUrl);`. (Note: `OTAUpdateManager` also reads `_config->otaReleaseNotesUrl` via `app.getConfig()`).
4. In `modules/OTAUpdateManager/OTAUpdateManager.cpp`:
   - Update `GET /api/ota` handler (capture `[this]`): include `doc["status"] = "ready";` and when `_config && _config->otaReleaseNotesUrl && _config->otaReleaseNotesUrl[0] != '\0'`, set `doc["release_notes_url"] = _config->otaReleaseNotesUrl;`.
   - Also in `POST /api/ota` `status` handler: include `resp["release_notes_url"] = _config->otaReleaseNotesUrl;` when configured, and `resp["dram_max_alloc_bytes"] = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);`.
5. In `modules/OTAUpdateManager/web/ota.js`:
   - Add `<option value="rc">RC</option>` to `#ota-channel`.
   - Add `esc(str)` HTML-escaping helper (`window.escapeHtml` if present, otherwise `&`, `<`, `>`, `"`, `'`).
   - Update `formatVersionLink(ver, baseUrl)`:
     - Only render an `<a href="...">` link when `baseUrl` is non-empty! Remove the hardcoded `https://github.com/cblabs-org/esp32-app-foundation-releases/...` fallback; when `!baseUrl`, return `esc(tag)` as plain text. Escape both `url` and `tag` when rendering the anchor.
     - In `loadStatus()`, pass `ota.release_notes_url || ota.releaseNotesUrl || sys.release_notes_url`.
   - Fix partition display: `esc(sys.ota_running_partition || sys.partition || '?')`.
   - HTML-escape `ota.boardId` and `ota.lastError` (`esc(ota.lastError)`).
   - Update DRAM headroom check to inspect `const maxAlloc = (sys.heap_max_alloc !== undefined) ? sys.heap_max_alloc : (ota.dram_max_alloc_bytes !== undefined ? ota.dram_max_alloc_bytes : ota.dram_free_bytes);` against `ota.ota_stack_bytes` (`maxAlloc < required`), and remove the false `"Device has PSRAM fallback enabled"` claim!

## 4. Verification, Cryptographic Receipt & Completion Report

1. Run `pio_test(environment="native", projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` across `test_webServer`, `test_otaUpdateManager`, `test_ota_download_engine`, `test_ota_fail_closed`, `test_ota_manifest`, `test_application` and `pio_build(environment="esp32s3nano", projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` (note: `portalBuilder.py` runs as pre-script during `pio_build` and compiles updated `ota.js` cleanly).
2. Run `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py`.
3. Clean any `.memory/` drift, write `## Completion Report`, and run `/Users/mcneillm/.gemini/config/plugins/pa-daemon/bin/pa wo verify WO-332.2`.
4. Report commit SHA, receipt ID, modified files, and test/build counts back to the Principal Architect via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->
