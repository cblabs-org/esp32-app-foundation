---
schema_version: 1
wo_id: WO-355.2
pr_id: PR-355
title: Implement predecessor-verified rollback, sync 409/500-before-200 HTTP ordering,
  abort scrub, and preserved boot-failure error
complexity: architect
depends_on:
- WO-355.1
status: COMPLETED
allowed_files:
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
forbidden_files:
- lib/OTADownloadEngine/OTADownloadEngine.hpp
- lib/OTADownloadEngine/OTADownloadEngine.cpp
- modules/OTAUpdateManager/web/ota.js
- include/portal_assets/ota_js.hpp
- modules/WebServer/WebServer.cpp
- platformio.ini
- sdkconfig.defaults
- .memory/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 2fc720bc128595c4e4e70f0d6960b0e905d9482b40d21e33af55ef88259006ab
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_3040133b76c2
  commit_sha: d7508790b9e92449ab9428e1030754c3522db508
  files_modified:
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-355.2 — Implement predecessor-verified rollback, sync 409/500-before-200 HTTP ordering, abort scrub, and preserved boot-failure error

## 1. Role & Objective

Implement all three runtime fixes for `PR-355` inside `OTAUpdateManager` and add comprehensive native unit tests:
1. **`#355` Predecessor-verified rollback:**
   - Dedicated NVS namespace `"ota_rollback"` (separate from `"ota_security"`).
   - Record running partition SHA-256 (`esp_partition_get_sha256`), `project_name`, `version`, and compile-time `SECURITY_VERSION` right before committing a new image on **all three** OTA commit paths:
     - Pull-OTA (`performUpdateTask()` via `engine.setPreCommitCallback(&OTAUpdateManager::onPreCommitHook_, this)`).
     - Signed upload (`finaliseSignedUpload()` right before `Update.end(true)`).
     - Direct upload helper (`endUpdate()` right before `Update.end()`).
   - Extract a pure, host-testable `evaluateRollbackEligibility(const RollbackCandidate&, bool securityBypass = false)` helper enforcing all 5 checks:
     1. `"ota_rollback"` predecessor record exists.
     2. Target `esp_app_desc_t.project_name` matches the running app (and recorded `project_name` if non-empty).
     3. Target security version does not regress below `getStoredSecurityVersion()` (check `targetSecureVersion >= storedSecurityVersion` when `targetSecureVersion > 0`, and check `hasRecordedSecurityVersion && recordedSecurityVersion >= storedSecurityVersion` when `targetSecureVersion == 0` because `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` is unset in `sdkconfig.defaults` so hardware `esp_app_desc_t.secure_version` defaults to `0`).
     4. Target partition SHA-256 matches recorded predecessor SHA-256.
     5. Target image passes `0xE9` header magic (`ESP_IMAGE_HEADER_MAGIC`) **and** `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta)` with a **non-null** local `esp_image_metadata_t meta{}` (ESP-IDF dereferences `data` unconditionally!).
   - Clear `"ota_rollback"` NVS namespace on successful **manual** rollback (after `esp_ota_set_boot_partition()` returns `ESP_OK`) so the device does not ping-pong back to the reverted image.
   - Retain a bypass (`securityBypass = true`) for the forced `checkSecurityVersion()` rollback inside `markAppValid()`.
2. **`#356` Truthful rollback HTTP ordering & abort hygiene:**
   - Split `rollbackFirmware()` into `selectRollbackPartition(const char** errOut = nullptr, uint16_t* httpStatusOut = nullptr, bool securityBypass = false)` (validation + `esp_ota_set_boot_partition()` + clear `"ota_rollback"` if manual, no reboot) and the reboot wrapper (`AUDIT_SYNC`, `_preRebootHook`, `delay(500)`, `esp_restart()`).
   - Update `POST /api/ota {"action":"rollback","confirm":"ROLLBACK"}` to call `selectRollbackPartition()` **first**: return HTTP `409` (validation/eligibility failure) or `500` (`esp_ota_set_boot_partition()` error) JSON on failure; send HTTP `200 {"status":"ok"}` **only after** `esp_ota_set_boot_partition()` succeeds, then execute `AUDIT_SYNC`, `_preRebootHook`, `delay(500)`, `esp_restart()`.
   - Add `abortAndScrubInactiveSlot_()` calling `Update.abort()` followed by `esp_partition_erase_range(next, 0, 4096u)` when `next != nullptr && next->size >= 4096u`. Call it on upload rejection/abort paths (`tick()` stall timeout, `handleSignedUpload()` retry abort and write failure, `finaliseSignedUpload()` `cleanupUpload(true)`).
3. **`#357` Preserved maintenance-boot failure reason (Option A):**
   - Track `_lastBootErrorMsg` (already exists), `std::atomic<uint8_t> _lastBootOutcome{0}`, and `std::atomic<bool> _hasUnackedBootError{false}` separately from transient `_lastOtaError`.
   - `begin()` sets `_lastBootErrorMsg`, `_lastBootOutcome`, and `_hasUnackedBootError = true` when `OtaBootState::consumeResult(...)` returns `true`.
   - `checkOnBoot` and daily auto-checks (`tick()`), and automatic `performUpdateTask()` / `checkForUpdate()` outcomes, continue running normally and **MUST NOT** clear `_hasUnackedBootError`.
   - Expose `lastBootError` and `lastBootOutcome` (`"failed"`, `"wifi_timeout"`, `"upload_timeout"`) in **both** `GET /api/ota` and `POST /api/ota {"action":"status"}`, and fall back to `_lastBootErrorMsg` for `lastError` whenever `_lastOtaError == nullptr && _hasUnackedBootError`.
   - Also keep `getLastOtaError()` returning `_hasUnackedBootError.load() ? _lastBootErrorMsg : nullptr` when `_lastOtaError.load() == nullptr`.
   - Clear `_hasUnackedBootError` (and `_lastBootOutcome = 0`) only on:
     - explicit user-triggered check (`handleCheckRequest_`, `ota_check_now`),
     - explicit user-triggered install / checkGithub (`POST /api/ota`, `ota_trigger_update`),
     - explicit user upload start (`handleSignedUpload` at `index == 0`),
     - successful OTA completion (`performUpdateTask` and `finaliseSignedUpload` right before `OTAState::Complete`).

## 2. Strict Boundary Box & Constraints

- **Allowed files only:** `modules/OTAUpdateManager/OTAUpdateManager.hpp`, `modules/OTAUpdateManager/OTAUpdateManager.cpp`, `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`.
- **Do NOT touch** `lib/OTADownloadEngine/`, `ota.js`, `ota_js.hpp`, `WebServer.cpp`, `platformio.ini`, `sdkconfig.defaults`, or `.memory/`.
- **Do NOT change** `"ota_security"` NVS semantics or `SECURITY_VERSION`.
- **Do NOT use** `std::function` in headers or hot paths.
- **Keep `OTAUpdateManager.hpp` free of cross-module includes** (Hollywood Principle — use `std::atomic<uint8_t>` for `_lastBootOutcome`).
- **Keep `esp_image_metadata_t meta{};` non-null** when calling `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta)` (passing `nullptr` crashes on real ESP32 hardware!).
- **Test tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tool (`pio_test`, `environment: "native"`, `filter: "test_otaUpdateManager"`) — never raw `pio` CLI.
- **No branch/remote/PR git commands** (Rule R4).

## 3. Line-Item Instructions

1. **`modules/OTAUpdateManager/OTAUpdateManager.hpp`:**
   - Add `RollbackCandidate` struct and `enum class RollbackCheckError : uint8_t` (`None`, `NoTargetPartition`, `InvalidTargetImage`, `NoPredecessorRecord`, `ProjectMismatch`, `SecurityVersionRegression`, `PredecessorShaMismatch`).
   - Add `static RollbackCheckError evaluateRollbackEligibility(const RollbackCandidate& candidate, bool securityBypass = false);`.
   - Add `bool selectRollbackPartition(const char** errOut = nullptr, uint16_t* httpStatusOut = nullptr, bool securityBypass = false);`.
   - Update `bool rollbackFirmware(bool securityBypass = false);` (default keeps 0-arg callers source-compatible).
   - Add `bool recordPredecessorSnapshot() const;` (or private/public helper — making `recordPredecessorSnapshot()` public or protected lets tests call it directly too; or test via `endUpdate()` / `finaliseSignedUpload()` / hook!).
   - Add private members: `std::atomic<uint8_t> _lastBootOutcome{0};`, `std::atomic<bool> _hasUnackedBootError{false};`.
   - Add private helpers: `static void onPreCommitHook_(void* ctx);`, `static void abortAndScrubInactiveSlot_();`, `const esp_partition_t* gatherRollbackCandidate_(RollbackCandidate& candidate) const;`, `void finishRollbackReboot_(const char* targetLabel);`, `void clearUnackedBootError_();`, `void populateErrorStatus_(JsonObject& obj) const;`.
2. **`modules/OTAUpdateManager/OTAUpdateManager.cpp`:**
   - `#include <esp_image_format.h>` and `#include <esp_partition.h>` (alongside `<esp_ota_ops.h>`).
   - Implement `recordPredecessorSnapshot()` writing `"valid"=1`, `"sha256"` (32 bytes), `"proj"` (`desc.project_name`), `"ver"` (`desc.version`), `"sec_ver"` (`static_cast<uint32_t>(SECURITY_VERSION)`) into `"ota_rollback"` NVS namespace. Log warning/error and return `false` if any read or NVS open fails.
   - Wire `recordPredecessorSnapshot()` into:
     - `performUpdateTask()` via `engine.setPreCommitCallback(&OTAUpdateManager::onPreCommitHook_, this);` before `engine.downloadAndFlash(...)`.
     - `finaliseSignedUpload()` right before `Update.end(true)`.
     - `endUpdate()` right before `Update.end()`.
   - Implement `evaluateRollbackEligibility()` with clean, deterministic error codes.
   - Implement `gatherRollbackCandidate_(RollbackCandidate& candidate) const` returning the `const esp_partition_t*` target (or `nullptr`):
     - Gather candidate fields from `esp_ota_get_next_update_partition(nullptr)`, `esp_ota_get_running_partition()`, `esp_ota_get_partition_description()`, `esp_partition_read()` checking byte `0 == ESP_IMAGE_HEADER_MAGIC`, `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta)` (with local non-null `esp_image_metadata_t meta{};`), `esp_partition_get_sha256()`, `getStoredSecurityVersion()`, and `"ota_rollback"` NVS namespace.
     - Note on `hasTargetPartition` & `esp_partition_pos_t`: fill `pos.offset = updatePartition->address; pos.size = updatePartition->size;`.
   - **Update `OTAUpdateManager::canRollback() const`** to call `gatherRollbackCandidate_(candidate)` and return `evaluateRollbackEligibility(candidate, false) == RollbackCheckError::None` (pure read-only check — NO flash writes, NO `esp_ota_set_boot_partition()`, NO NVS clearing).
   - Implement `selectRollbackPartition()` reusing `gatherRollbackCandidate_(candidate)`:
     - On eligibility error: set `*httpStatusOut = 409`, `*errOut = <static descriptive msg>`, log error, return `false`.
     - Call `esp_ota_set_boot_partition(updatePartition)`. On `!= ESP_OK`: set `*httpStatusOut = 500`, `*errOut = "Failed to set rollback boot partition"`, log error, return `false`.
     - If `!securityBypass`: open `"ota_rollback"` RW and call `prefs.clear(); prefs.end();`.
     - Return `true`.
   - Implement `finishRollbackReboot_(const char* targetLabel)` running `AUDIT_SYNC("ota", "rollback", nullptr, targetLabel)`, `_preRebootHook`, `delay(500)`, `esp_restart()`.
   - Update `rollbackFirmware(bool securityBypass)` to call `selectRollbackPartition()` then `finishRollbackReboot_()`.
   - Update `markAppValid()` line 1957 to call `rollbackFirmware(true)`.
   - Update `POST /api/ota` `"rollback"` handler (lines 2792-2806) to call `selectRollbackPartition(&err, &httpStatus, false)` **before** sending any HTTP response; on failure send `httpStatus` JSON `{"status":"error","msg":"<err>"}`; on success send `200 {"status":"ok"}` then `finishRollbackReboot_(targetLabel)`. (Note: ensure `targetLabel` is read safely from `esp_ota_get_next_update_partition(nullptr)` before `esp_ota_set_boot_partition()` changes otadata — or return `targetLabel` via an optional `const char** labelOut` or helper!).
   - Implement `abortAndScrubInactiveSlot_()` and replace upload abort sites (lines 421, 2268, 2390, 2507).
   - Implement Option A boot-error preservation:
     - `begin()` sets `_lastBootOutcome`, `_hasUnackedBootError = true`, `_lastBootErrorMsg`, `_lastOtaError`, `_state = Error`.
     - `getLastOtaError()` falls back to `_lastBootErrorMsg` when `_lastOtaError == nullptr && _hasUnackedBootError`.
     - `populateErrorStatus_(JsonObject&)` sets `lastBootError`, `lastBootOutcome` (`"none"`/`"failed"`/`"wifi_timeout"`/`"upload_timeout"`), and `lastError` (falling back to `_lastBootErrorMsg` when `_lastOtaError == nullptr`) when `_hasUnackedBootError` is `true` and `_lastBootErrorMsg` is non-empty. When `!_hasUnackedBootError` and `_lastOtaError == nullptr`, **omit** `lastBootError`, `lastBootOutcome`, and `lastError` entirely (never emit `""` or `null`). Use `populateErrorStatus_()` in both `GET /api/ota` and `POST /api/ota {"action":"status"}` (and `ota_get_status` MCP tool keeps `last_error` using `getLastOtaError()`).
     - Call `clearUnackedBootError_()` on explicit user actions **only after busy (`409`) / disabled (`403`) guards pass** (`handleCheckRequest_`, `POST /api/ota` `install`/`checkGithub`, `handleSignedUpload` `index == 0`, `ota_check_now`, `ota_trigger_update`), and on successful OTA completion (`performUpdateTask` & `finaliseSignedUpload` right before `OTAState::Complete`). Do **NOT** clear in `tick()` auto-checks or automatic `performUpdateTask()`/`checkForUpdate()`.
     - Note: `onPreCommitHook_()` returns `void` intentionally so a best-effort `recordPredecessorSnapshot()` failure logs a warning/error without blocking an otherwise verified `Update.end()`.
     - Also double-check `performUpdateTask()` when `_automaticUpdate.load()` is true (no action needed unless it clears `_hasUnackedBootError` — it only clears on success right before `Complete`!). Wait: what if `checkOnBoot` runs a check that succeeds with "up to date" (i.e. `available == false`, `targetState == Idle`, `error == nullptr`)? It calls `commitCheckOutcomeLocked_()` which sets `_lastOtaError = nullptr` and `_state = Idle`, leaving `_hasUnackedBootError` intact, so `GET /api/ota` and `POST /api/ota {"action":"status"}` immediately return `lastBootError`, `lastBootOutcome`, AND `lastError`!
3. **`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`:**
   - Reset `_mockPartitionState() = MockPartitionState{};` and `_mockImageFormatState() = MockImageFormatState{};` in `SetUp()` and `TearDown()`.
   - Update existing `RollbackFirmware_ValidatesBootablePartitionAndInvokesHook` case 3 to seed matching predecessor record (`recordPredecessorSnapshot()` or matching NVS/SHA/project_name) and also assert that manual rollback clears `"ota_rollback"` so a second `canRollback()` returns `false`.
   - Keep `SecurityVersion_AntiRollbackFailClosed` passing (verifies `markAppValid()` bypass works without `"ota_rollback"`).
   - Add new unit tests covering:
     1. `EvaluateRollbackEligibility`: missing predecessor record, wrong `project_name`, `targetSecureVersion` regression (`> 0` and `< stored`), software `recordedSecVer` regression (`< stored`), SHA-256 mismatch, invalid header magic / `imageVerified == false`, valid candidate accepted, and `securityBypass == true` bypasses missing predecessor while still rejecting invalid target image.
     2. `Rollback_RestApi_Returns409And500Before200_AndClearsRecordOnSuccess`:
        - No predecessor record -> HTTP `409`, `setBootPartitionCalls == 0`, no restart.
        - `esp_ota_set_boot_partition` fails -> HTTP `500`, no restart, `"ota_rollback"` NOT cleared.
        - Valid predecessor -> HTTP `200`, `setBootPartitionCalls == 1`, `esp_restart` called once, `"ota_rollback"` cleared so immediate repeat returns `409`.
     3. `Rollback_RejectsInvalidImageHeaderMagicAndVerifyFailure`:
        - Half-written slot (valid `esp_app_desc_t.magic_word` but `firstByte != 0xE9` or `esp_image_verify != ESP_OK`) -> `canRollback() == false`, `selectRollbackPartition() == false` (`409`).
        - Confirm `esp_image_verify` received a non-null `esp_image_metadata_t*` (`lastDataWasNonNull == true`).
     4. `UploadAbort_ErasesFirstSectorOfInactiveSlot`:
        - Rejected upload (e.g., missing signature or bad signature with `updatePartition.size = 0x180000`) calls `esp_partition_erase_range(next, 0, 4096)`.
     5. `RecordPredecessorSnapshot_ViaEndUpdateAndFinaliseSignedUpload`:
        - Verify `"ota_rollback"` stores `"valid"=1`, `"sha256"`, `"proj"`, `"ver"`, `"sec_ver"` before `Update.end()`.
     6. `MaintenanceBootError_SurvivesCheckOnBootAndDailyCheck_ClearedByUserAction`:
        - Consume an `OtaBootResult(Failed, 403, "Signature verification failed")`.
        - Run `tick()` with `checkOnBoot = true` (and Wi-Fi connected) so boot check clears `_lastOtaError` -> verify `GET /api/ota` and `POST /api/ota {"action":"status"}` BOTH still report `lastBootError: "Signature verification failed"`, `lastBootOutcome: "failed"`, and `lastError: "Signature verification failed"`.
        - Drive the daily auto-check path in `tick()` at the configured `checkHour` -> verify `lastBootError`, `lastBootOutcome`, and `lastError` are STILL preserved.
        - Run explicit `POST /api/ota {"action":"check"}` (or `POST /api/ota {"action":"install"}`) -> verify `lastBootError`, `lastBootOutcome`, and `lastError` are omitted/cleared!

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `pio_test` (`environment: "native"`, `filter: "test_otaUpdateManager"`) via `pio-antigravity_pio` MCP tool — confirm 100% pass (and release any held lock via `pio_task_control` only if one remains stuck after your run).
2. Run `~/.local/bin/pa wo verify WO-355.2`.
3. Fill out `## Completion Report` below and confirm clean commit trailers.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- Implemented predecessor-verified rollback (`#355`): dedicated `"ota_rollback"` NVS namespace, `RollbackCheckError`, `RollbackCandidate`, pure `evaluateRollbackEligibility()`, `recordPredecessorSnapshot()` (across pull-OTA `onPreCommitHook_`, `finaliseSignedUpload()`, and `endUpdate()`), `gatherRollbackCandidate_()` (with non-null `esp_image_metadata_t meta{}` for `esp_image_verify`), software `SECURITY_VERSION` enforcement when `targetSecureVersion == 0`, clear-on-manual-rollback after `esp_ota_set_boot_partition() == ESP_OK`, and `markAppValid()` calling `rollbackFirmware(true)`.
- Implemented truthful rollback HTTP ordering and abort hygiene (`#356`): `selectRollbackPartition()` returns `409`/`500` JSON before any `200 {"status":"ok"}` response; `finishRollbackReboot_()` executes `AUDIT_SYNC`, `_preRebootHook`, `delay(500)`, `esp_restart()`; `abortAndScrubInactiveSlot_()` runs `Update.abort()` + `esp_partition_erase_range(next, 0, 4096u)` on all 4 abort sites.
- Implemented Option A preserved maintenance-boot failure reason (`#357`): `_lastBootOutcome`, `_hasUnackedBootError`, `clearUnackedBootError_()`, and `populateErrorStatus_()` exposing `lastBootError`, `lastBootOutcome`, and `lastError` fallback across `GET /api/ota`, `POST /api/ota {"action":"status"}`, `getLastOtaError()`, and `ota_get_status`. Omitted all 3 fields when inactive; preserved across `checkOnBoot` and daily auto-checks; cleared only after busy/disabled guards pass on explicit user actions and on OTA completion.
- Updated `OtaUpdateManagerTest` (`SetUp`/`TearDown` mock resets, `RollbackFirmware_ValidatesBootablePartitionAndInvokesHook`) and added 6 new unit tests covering eligibility, REST `409`/`500`/`200` ordering and NVS clearing, `0xE9`/`esp_image_verify` rejection with non-null metadata pointer, abort sector-0 erase, predecessor snapshot recording, and Option A boot-error persistence.
- Verification:
  - `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py`: PASS (0 violations, no boundary/cycle violations).
  - `pio_test(environment: "native", filter: "test_otaUpdateManager")` (run by Tier 2 PA, as `pio-antigravity_pio` MCP is not enabled in Tier 3 workers): PASS (`Tests passed (native).`).
