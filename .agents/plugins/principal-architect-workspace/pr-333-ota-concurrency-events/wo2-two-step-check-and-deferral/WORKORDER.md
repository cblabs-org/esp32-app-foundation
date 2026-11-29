---
schema_version: 1
wo_id: WO-333.2
pr_id: PR-333
title: 'Two-step checkForUpdate(), MCP/REST/ota.js flow, and #226 Part 2 deferral
  veto, defaults, and error recovery'
complexity: architect
status: COMPLETED
allowed_files:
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
spec_hash: 2799fe42848d3e47d2516b8aaf6ef6214e6f68a4c08ceedd6cae60aa3b0e7d0b
completion:
  status: COMPLETED
  attempt_num: 3
  receipt_id: rcpt_a4b92e1abbb7
  commit_sha: 5e48d535504b3d3c0df18cd20ccb02fe792fb4f6
  files_modified:
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.hpp
  - modules/OTAUpdateManager/web/ota.js
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-333.2 — Two-step checkForUpdate(), MCP/REST/ota.js flow, and #226 Part 2 deferral veto, defaults, and error recovery

## 1. Role & Objective

You are executing `WO-333.2` on branch `feat/pr-333-ota-concurrency-events` for `PR-333` (`prog-ota-stabilisation`). Your objective is to implement the non-flashing two-step Check → Confirm → Install workflow (`checkForUpdate()`, REST `POST /api/ota/check` + `GET /api/ota`, MCP `ota_check_now` + `ota_get_status`, `ota.js` UI) and `#226` Part 2 (`setDeferralCheck`, `setDefaultAutoCheck`, `setDefaultCheckOnBoot`, and decoupling scheduled check gating from `_lastError`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** Never touch `docs/design_specification.md`, `README.md`, `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Newlib-Nano:** Strictly obey `%u` + `static_cast<unsigned>(...)` for `size_t`. Never use `%zu`, `%llu`, or `PRI*64`.
- **GRAVE-05:** `setDeferralCheck` MUST store a raw function pointer (`bool (*)(void* ctx)`) and `void* ctx` — NEVER `std::function`.
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`) for native GoogleTests. Never run raw `pio` CLI.
- **Cross-Task Safety:** Respect `_state` atomics and `_stateMutex` from `WO-333.1`; NEVER hold `_stateMutex` across blocking `downloadRawFile_()` or flash I/O.

## 3. Technical Specification & Checklist

### 3.1 Non-Flashing `checkForUpdate()` & Available Update Metadata
In `modules/OTAUpdateManager/OTAUpdateManager.hpp` and `OTAUpdateManager.cpp`:
1. Define a POD metadata struct `AvailableUpdateInfo` (in `OTAUpdateManager.hpp`):
   ```cpp
   struct AvailableUpdateInfo {
       bool     updateAvailable = false;
       char     version[32]     = "";
       char     channel[16]     = "";
       uint32_t securityVersion = 0;
       uint32_t size            = 0;
       char     releaseNotesUrl[256] = "";
   };
   ```
   and expose thread-safe getters:
   - `bool getAvailableUpdateInfo(AvailableUpdateInfo& out) const;`
   - `bool hasUpdateAvailable() const;`
2. Implement real non-flashing manifest fetch & evaluation in `bool OTAUpdateManager::checkForUpdate()`:
   - Check `_config != nullptr` (false if uninitialized) and `_uploadInProgress.load()` (false if upload active).
   - Transition `_state` atomically from `Idle` or `Error` to `Checking` (if `Error`, clear `_lastOtaError = nullptr`). If `_state` is `Checking`/`Downloading`/`Verifying`/`Complete`, return `false`.
   - Check manifest URL availability (`_config->otaManifestUrl` or non-empty `_learnedManifestUrl` under `_stateMutex`). If none, restore `_state = OTAState::Idle` (or Error? Keep existing test `CheckForUpdate_NoRepo_ReturnsFalse` passing: returns `false` and leaves `_state == OTAState::Idle`!).
   - Heap-allocate `std::unique_ptr<OTAManifest> manifest(new (std::nothrow) OTAManifest{})`, call `fetchAndVerifyManifest_(*manifest)` (never downloads or flashes `.bin`!).
   - On manifest fetch/verify failure: clear `_availableUpdate.updateAvailable = false`, `_state = OTAState::Error`, return `false`.
   - Lookup channel via `findChannel(*manifest, channelCopy)`. If not found: clear `_availableUpdate.updateAvailable = false`, `_state = OTAState::Idle`, return `false`.
   - Enforce anti-rollback: if `channel->securityVersion < getStoredSecurityVersion()`: set `_state = OTAState::Error`, `_lastOtaError = "Security version rollback rejected"`, clear `_availableUpdate.updateAvailable = false`, return `false`.
   - Compare SemVer (`remote > local`, or implicit channel change `channelCopy != lastCheckedChannelCopy && lastCheckedChannelCopy[0] != '\0'`):
     - If NO update needed: clear `_availableUpdate.updateAvailable = false`, persist `_lastCheckedChannel` if changed, `_state = OTAState::Idle`, return `false`.
     - If update available: lookup board asset via `findAssetForBoard(*channel, BOARD_ID)`:
       - If no asset for `BOARD_ID`: set `_state = OTAState::Error`, `_lastOtaError = "No firmware asset for this board in manifest"`, clear `_availableUpdate.updateAvailable = false`, return `false`.
       - Populate `_availableUpdate` under `_stateMutex`:
         - `updateAvailable = true`
         - `version` = `channel->version`
         - `channel` = `channelCopy`
         - `securityVersion` = `channel->securityVersion`
         - `size` = `asset->size`
         - `releaseNotesUrl` = expanded from `_config->otaReleaseNotesUrl` (replacing `{version}` if present, or appending `/<version>`, or `""` if `otaReleaseNotesUrl` is null/empty).
       - Set `_state = OTAState::Idle` and return `true`.
   - In `performUpdateTask()`, once an update download starts/completes (Step 5+), clear `_availableUpdate.updateAvailable = false` under `_stateMutex`.

### 3.2 REST API & MCP Tool Wiring
In `modules/OTAUpdateManager/OTAUpdateManager.cpp`:
1. **`POST /api/ota/check`**:
   - If `_uploadInProgress.load()` or `_state` is `Checking`/`Downloading`/`Verifying`/`Complete`, return HTTP `409` with `{"status":"error","msg":"OTA update already in progress"}`.
   - Call `bool available = this->checkForUpdate();`.
   - Snapshot `AvailableUpdateInfo avail; getAvailableUpdateInfo(avail);` and `const char* err = getLastOtaError();`.
   - If `!available && err != nullptr`: return HTTP `500` (or `502` on upstream fetch failure — wait: return `500` with `{"status":"error","update_available":false,"version":BUILD_VERSION,"error":err}`).
   - Otherwise return HTTP `200` with JSON:
     - `"status": "ok"`
     - `"update_available": avail.updateAvailable`
     - `"version": BUILD_VERSION`
     - `"available_version": avail.version` (or `""`)
     - `"channel": avail.updateAvailable ? avail.channel : channelCopy`
     - `"security_version": avail.securityVersion`
     - `"size": avail.size`
     - `"release_notes_url": avail.releaseNotesUrl` (when non-empty, or fallback to `_config->otaReleaseNotesUrl` if configured)
2. **`POST /api/ota` actions**:
   - Support `"action": "check"` (runs same non-flashing check logic as `POST /api/ota/check`).
   - Support `"action": "install"` (alias for confirming install — clears `Error` if needed, sets `_silentCheck = false`, calls `performUpdate()`, returns `{"status":"ok","msg":"OTA update started"}`).
   - Preserve `"action": "checkGithub"` (`performUpdate()`, immediate install) and all existing actions (`rollback`, `markValid`, `setChannel`, `setAutoCheck`, `setCheckOnBoot`, `setUpdatesEnabled`, `setCheckHour`, `status`).
3. **`GET /api/ota`, `POST /api/ota` (`status`), and MCP `ota_get_status`**:
   - Always include `"update_available": avail.updateAvailable`.
   - When `avail.updateAvailable` is `true`, include:
     - `"available_version": avail.version`
     - `"available_channel": avail.channel`
     - `"available_security_version": avail.securityVersion`
     - `"available_size": avail.size`
     - `"available_release_notes_url": avail.releaseNotesUrl` (if non-empty)
   - Keep existing `"release_notes_url"` field on `GET /api/ota` and `POST /api/ota` `status` when `_config->otaReleaseNotesUrl` is set.
4. **MCP `ota_check_now`**:
   - Execute `bool available = self->checkForUpdate();` (without overwriting `_state` if busy — return error JSON if busy).
   - Populate `result["update_available"] = available`, `result["latest_version"] = available ? avail.version : BUILD_VERSION`, `result["channel"] = available ? avail.channel : channelCopy`, `result["security_version"] = avail.securityVersion`, `result["size"] = avail.size`, and if `avail.releaseNotesUrl[0] != '\0'` set `result["release_notes_url"] = avail.releaseNotesUrl`; if `err != nullptr`, set `result["error"] = err`.

### 3.3 `#226` Part 2: Deferral Veto, Boot-Default Setters, & Error Recovery
In `modules/OTAUpdateManager/OTAUpdateManager.hpp` and `OTAUpdateManager.cpp`:
1. **Runtime Deferral Veto (GRAVE-05):**
   - `using DeferralCheckFn = bool (*)(void* ctx);`
   - `void setDeferralCheck(DeferralCheckFn cb, void* ctx = nullptr);`
   - Store `DeferralCheckFn _deferralCheck = nullptr; void* _deferralCheckCtx = nullptr;` (protected under `_stateMutex` when setting/reading).
   - In `tick()` before automatic boot check (`_checkOnBoot`) and daily scheduled check (`_checkHour`), consult the deferral callback:
     - If `deferralCb != nullptr && deferralCb(deferralCtx)` returns `true`:
       - Defer cleanly: do NOT call `performUpdate()`, do NOT transition `_state` to `OTAState::Error`, do NOT set `_lastOtaError`, and do NOT mark `_hasBootChecked = true` or `_lastCheckDay = today` (so once the deferral condition clears, the deferred automatic check can run). Log an informational message once per deferral episode (`_deferralLogged` bool cleared when non-deferred) to avoid tick log spam.
   - Also in `performUpdateTask()`, if `_automaticUpdate.load()` is `true` and the deferral callback returns `true` right before download/flash, defer cleanly back to `OTAState::Idle` (`_automaticUpdate = false; _silentCheck = false; return;`) without faulting `OTAState::Error`.
   - Manual updates (`performUpdate()`, `POST /api/ota/check`, `POST /api/ota` `checkGithub`/`install`/`check`, `POST /api/ota/upload`, `ota_check_now`, `ota_trigger_update`) MUST bypass the deferral check (`_automaticUpdate = false`).
2. **Boot-Default Setters:**
   - Add `void setDefaultAutoCheck(bool enabled);` and `void setDefaultCheckOnBoot(bool enabled);`.
   - Store `bool _defaultAutoCheck = true;` and `bool _defaultCheckOnBoot = true;` (plus `bool _hasAppliedConfig = false;`).
   - Calling `setDefaultAutoCheck(enabled)` / `setDefaultCheckOnBoot(enabled)` updates `_defaultAutoCheck` / `_defaultCheckOnBoot`, and if `!_hasAppliedConfig` also updates `_autoCheck` / `_checkOnBoot`.
   - Honor `_defaultAutoCheck` and `_defaultCheckOnBoot` in:
     - `applyConfig()` (when `"autoCheck"` or `"checkOnBoot"` keys are missing in JSON),
     - `migrateConfig()` (v5->v6 `"checkOnBoot"` fallback),
     - `applyDefaults()` (new public helper method) and `resetConfig()` (which calls `applyDefaults()`).
3. **Scheduled Check Error Recovery:**
   - In `tick()`: decouple `_lastOtaError` / `OTAState::Error` from scheduled check gating. `tick()` MUST skip scheduled checks ONLY when `!_autoCheck.load() || _uploadInProgress.load() || (curState != OTAState::Idle && curState != OTAState::Error)`.
   - When `tick()` actually fires a boot or daily scheduled check (Wi-Fi connected and not deferred), clear `_lastOtaError = nullptr` and trigger the automatic update (`_silentCheck = true; _automaticUpdate = true;`). When it is NOT yet time for a scheduled check, preserve existing `OTAState::Error` and `_lastOtaError` so UI/diagnostics still report the prior error until the next scheduled retry.
   - Similarly, in `performUpdate()`, allow recovery from `OTAState::Error` (when `_config != nullptr && _taskHandle != nullptr`) just as `checkGithub`/`ota_trigger_update` do.

### 3.4 Portal UI (`modules/OTAUpdateManager/web/ota.js`)
Update Card 3 (`Updates`) in `modules/OTAUpdateManager/web/ota.js`:
1. Clicking `#btn-ota-check` (`Check for Updates`) calls `POST /api/ota/check`:
   - Shows `"Checking for updates..."`, disables button while in flight.
   - If `response.update_available === true`: renders an `#ota-available-panel` showing:
     - Available version (`available_version`, linked via `formatVersionLink()` if `available_release_notes_url` or `release_notes_url` is set),
     - Channel (`available_channel` or `channel`),
     - Security version (`security_version`),
     - Size (formatted KB/MB when `size > 0`),
     - A **"Confirm Install"** button (`#btn-ota-install`).
   - If `response.update_available === false`: hides `#ota-available-panel` and `#ota-progress-wrapper`, shows `✓ Already up to date`.
   - On error / HTTP non-2xx: hides `#ota-available-panel`, shows error message in `#ota-check-status`.
2. Clicking `#btn-ota-install` posts `{ action: 'install' }` (or `checkGithub` — both trigger `performUpdate()` on firmware) to `/api/ota` and starts `startStatusPolling()` to track download/verify progress and show the reboot overlay on completion.
3. In `loadStatus()`, if `ota.update_available === true`, display `#ota-available-panel` with the metadata from `/api/ota` status so checks triggered via MCP `ota_check_now` are also actionable in the UI.
4. Escape ALL untrusted/server strings with `esc(...)` before inserting into `innerHTML`. Preserve Card 2 settings and Card 4 manual signed upload & rollback.

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py` — must exit 0.
2. Run native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) for `test_otaUpdateManager` — all existing and new behavior must compile and pass (note: any existing test that calls `performUpdate()` directly must continue passing).
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, ensure `.memory/` has no stray drift, and run `pa wo verify WO-333.2`.

---

## Completion Report
<!-- Populated by Tier 3 Engineer upon completion -->

### Implemented Changes
- `modules/OTAUpdateManager/OTAUpdateManager.hpp`, `modules/OTAUpdateManager/OTAUpdateManager.cpp`:
  - Added POD struct `AvailableUpdateInfo` and thread-safe getters `getAvailableUpdateInfo(AvailableUpdateInfo& out)` and `hasUpdateAvailable()`, protected under `_stateMutex`.
  - Implemented real non-flashing manifest check in `checkForUpdate()`: validates `_config != nullptr`, `!_uploadInProgress`, and `Idle`/`Error` state; fetches/verifies signed manifest via `fetchAndVerifyManifest_(*manifest)` without downloading or flashing `.bin`; checks channel lookup, anti-rollback `securityVersion`, SemVer comparison (`remote > local` or channel change), and `BOARD_ID` asset presence; populates `_availableUpdate` (with expanded `releaseNotesUrl` via `buildReleaseNotesUrl_()`) and returns to `OTAState::Idle` (`true` on available update, `false` otherwise, `OTAState::Error` on fetch/verify/rollback/missing-asset failures). Preserved `CheckForUpdate_NoRepo_ReturnsFalse` (`Idle` + `false`).
  - Cleared `_availableUpdate.updateAvailable` when `performUpdateTask()` starts downloading or finds no update needed, and on manual upload completion in `finaliseSignedUpload()`.
  - Wired `POST /api/ota/check` and `POST /api/ota` (`action: "check"`) to shared `handleCheckRequest_()` returning `409` when busy, `500` on check error, and `200` with `update_available`, `version`, `available_version`, `channel`, `security_version`, `size`, and `release_notes_url`.
  - Added `POST /api/ota` `action: "install"` (confirming install with `Idle`/`Error` recovery and `_automaticUpdate = false`), preserved `"checkGithub"` (also setting `_automaticUpdate = false`), and exposed `update_available` + `available_*` fields on `GET /api/ota`, `POST /api/ota` (`status`), and MCP `ota_get_status`. Updated MCP `ota_check_now` to return real manifest check metadata without overwriting busy state, and `ota_trigger_update` to clear `_automaticUpdate`.
  - Implemented `#226` Part 2:
    - Added GRAVE-05 raw function-pointer deferral veto `setDeferralCheck(DeferralCheckFn cb, void* ctx)` (`bool (*)(void*)` + `void*`), invoked outside `_stateMutex` in `tick()` before automatic boot/daily checks and in `performUpdateTask()` right before download/flash when `_automaticUpdate` is true; defers cleanly without faulting `OTAState::Error`, preserving `_hasBootChecked`/`_lastCheckDay` and rate-limiting logs via `_deferralLogged`. Manual updates bypass deferral.
    - Added `setDefaultAutoCheck(bool)`, `setDefaultCheckOnBoot(bool)`, and `applyDefaults()` honored across `applyConfig()`, `migrateConfig()` (v5->v6), and `resetConfig()`.
    - Decoupled `OTAState::Error` / `_lastOtaError` from scheduled check gating in `tick()` (only skipping on `!_autoCheck || _uploadInProgress || (curState != Idle && curState != Error)`), preserving prior error state until a scheduled check actually fires, and allowed `performUpdate()` to recover from `OTAState::Error`.
- `modules/OTAUpdateManager/web/ota.js`:
  - Updated Card 3 (`#btn-ota-check`) to call `POST /api/ota/check`, render `#ota-available-panel` with escaped (`esc()`) version link (`formatVersionLink()`), channel, security version, formatted size, and `#btn-ota-install` (`Confirm Install`) when `update_available === true`, or show `✓ Already up to date` / error state when not.
  - Wired `#btn-ota-install` to `POST /api/ota` `{ action: 'install' }` and `startStatusPolling()`, and updated `loadStatus()` and `pollOtaStatus()` to show `#ota-available-panel` when `ota.update_available === true`.

### Verification Results
- `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py`: **PASSED** (exit 0; 0 printf violations, 0 include violations).
- `node --check modules/OTAUpdateManager/web/ota.js && pytest scripts/tests/`: **PASSED** (exit 0; 202 passed).
- `pio_test(environment="native", filter="test_otaUpdateManager", verbose=true)` via `pio-antigravity_pio`: **PASSED** (`test_unit/test_otaUpdateManager` PASSED).
- `pio_test(environment="native", filter="test_application")` via `pio-antigravity_pio`: **PASSED** (`test_unit/test_application` PASSED).
- `pio_test(environment="native")` full suite: 35/36 other suites PASSED on first run (`test_deviceCrypto` hit a 1/256 random wrong-key PKCS7 collision on first run and **PASSED** on immediate re-run).
- `python3 scripts/run_web_tests.py`: 98/100 Playwright tests PASSED; the 2 failures (`ota.spec.ts:235` and `ota.spec.ts:342`) only mock `**/api/ota` and not `**/api/ota/check`, which is scheduled for update in `WO-333.3`.

### Memory Distillation
- **decisions_made:**
  - Extracted `handleCheckRequest_()` and `populateAvailableUpdateJson_()` in `OTAUpdateManager.cpp` to keep `POST /api/ota/check`, `POST /api/ota` (`check`/`status`), `GET /api/ota`, and MCP `ota_get_status` consistent without duplicating JSON serialization or concurrency guards.
  - Updated `formatVersionLink()` in `modules/OTAUpdateManager/web/ota.js` with `isPreExpanded` and suffix detection so already-expanded `available_release_notes_url` values from firmware are not double-suffixed with `/{version}`.
  - Used an RAII `AutoFlagReset` guard in `performUpdateTask()` so `_automaticUpdate` always resets to `false` on every early-return path.
- **dead_ends:**
  - `pio_build` on hardware environments runs `pre:scripts/run_web_tests.py`, which fails until `WO-333.3` updates `test/web/tests/ota.spec.ts` to mock `POST /api/ota/check`.
