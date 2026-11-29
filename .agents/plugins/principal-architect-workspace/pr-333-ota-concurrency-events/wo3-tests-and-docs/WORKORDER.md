---
schema_version: 1
wo_id: WO-333.3
pr_id: PR-333
title: Comprehensive unit tests, Playwright E2E tests, and developer docs for PR-333
complexity: standard
status: COMPLETED
allowed_files:
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/stubs/platform/HTTPClient.h
- test/stubs/platform/WiFiClient.h
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
- test/test_unit/test_dataManager/test_main.cpp
- test/test_unit/test_configManager/test_configManager.cpp
- test/web/tests/ota.spec.ts
- docs/developer/ota-update-system.md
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
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3
  scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: bccbc0d89f1579dc116cb01ae834f0029aa67dd3569770e570104cc04c2a4f80
completion:
  status: COMPLETED
  attempt_num: 3
  receipt_id: rcpt_7a54c49d9c02
  commit_sha: 5cdff5cdbab2311cd89a5c50aa009225b08cbb87
  files_modified:
  - docs/developer/ota-update-system.md
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - test/stubs/platform/HTTPClient.h
  - test/stubs/platform/WiFiClient.h
  - test/test_unit/test_configManager/test_configManager.cpp
  - test/test_unit/test_dataManager/test_main.cpp
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  - test/web/tests/ota.spec.ts
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py: [web-tests] All web tests passed (103 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-333.3 — Comprehensive unit tests, Playwright E2E tests, and developer docs for PR-333

## 1. Role & Objective

You are executing `WO-333.3` on branch `feat/pr-333-ota-concurrency-events` for `PR-333` (`prog-ota-stabilisation`). Your objective is to deliver thorough native GoogleTests (unit + multi-threaded concurrency), Playwright E2E tests for the two-step OTA portal flow, and developer documentation updates covering every PR-333 feature and invariant.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** Never touch `docs/design_specification.md`, `README.md`, `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **No Production Code Edits:** Production C++/JS changes belong to `WO-333.1` and `WO-333.2`; if any production bug is uncovered, escalate to PA (`ESCALATED_TO_PA`) rather than modifying production files outside `allowed_files`.
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`) for all native GoogleTests. Never run raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 Native HTTP/Stream Mock Hooks (`test/stubs/platform/HTTPClient.h`, `WiFiClient.h`)
Extend `test/stubs/platform/HTTPClient.h` (and `WiFiClient.h` if needed for `readBytes`/`available`) with an optional static mock responder / queue (default `nullptr` so all existing tests behave identically) allowing native tests to serve sequential HTTP responses (`statusCode`, `body` string, `location` header) by URL to `downloadRawFile_()` inside `OTAUpdateManager`.

### 3.2 `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`
Add comprehensive GoogleTests covering:
1. **`#227` Ring Buffer & Throttling:**
   - Rapidly publish >= 8 non-terminal progress events (separated by >= 2% delta) + a terminal `complete == true` event and verify all captured `const OTAProgressEvent*` pointers remain distinct/uncorrupted across >= 8 slots, and further non-terminal publishes never overwrite the terminal `complete == true` slot.
   - Verify throttling: consecutive non-terminal updates with `< 2%` delta and `< 250 ms` elapsed are suppressed; `>= 2%` delta publishes immediately; `>= 250 ms` elapsed publishes even for `< 2%` delta; initial `0%`, status string changes, and `complete == true` always publish.
2. **Cross-Task Concurrency (`std::thread`):**
   - Concurrent threads calling `getState()`, `getLastOtaError()`, `GET /api/ota`, `POST /api/ota` `status`, and `handleSignedUpload` conflict checks cleanly without data races or crashes.
3. **Two-Step `checkForUpdate()`, REST, and MCP:**
   - Using mock HTTP manifest responses (with `OTA_ALLOW_UNSIGNED` or mocked/unsigned flow—check build flags in `platformio.ini` to ensure tests run accurately under native flags!):
     - Up-to-date manifest -> `checkForUpdate()` returns `false`, `hasUpdateAvailable() == false`, `state == Idle`.
     - Newer manifest -> `checkForUpdate()` returns `true`, `state == Idle` (no download/flash started), `getAvailableUpdateInfo()` exposes `version`, `channel`, `securityVersion`, `size`, `releaseNotesUrl`.
     - Anti-rollback rejection (`securityVersion < stored`) -> `checkForUpdate()` returns `false` and fails closed (`OTAState::Error`).
     - `GET /api/ota`, `POST /api/ota/check`, `POST /api/ota` (`status`, `check`, `install`), and MCP `ota_get_status` / `ota_check_now` expose the exact metadata cleanly.
4. **`#226` Part 2 (Deferral Veto, Boot-Default Setters, Error Recovery):**
   - `setDeferralCheck(cb, ctx)` with non-null `ctx`: defers automatic boot check (`tick()`) cleanly (`Idle`, `getLastOtaError() == nullptr`), then proceeds once `cb` returns `false`. Same for daily scheduled check at `_checkHour`.
   - Manual updates (`performUpdate()`, `checkForUpdate()`, `POST /api/ota` `checkGithub`/`install`, `POST /api/ota/check`, `handleSignedUpload`, `ota_check_now`, `ota_trigger_update`) bypass the deferral callback even when it returns `true`.
   - `setDefaultAutoCheck(false)` and `setDefaultCheckOnBoot(false)` honored by `applyDefaults()`, `resetConfig()`, and `applyConfig()` with missing keys, while explicit JSON keys still override defaults.
   - Scheduled check error recovery: when `_state == OTAState::Error` and `_lastOtaError != nullptr`, `tick()` preserves the error until scheduled check time, then recovers and triggers the scheduled check rather than staying permanently wedged.

### 3.3 `test/test_unit/test_dataManager/test_main.cpp`
Add a unit test verifying that when multiple registered `IDataSource`s transition health state in the same `executeLoop()` pass, `DataManager` publishes distinct `DATA_SOURCE_HEALTH` payload pointers/contents from its ring buffer without overwriting earlier queued payloads before delivery.

### 3.4 `test/test_unit/test_configManager/test_configManager.cpp`
Add a multi-threaded `std::thread` concurrency test exercising `ConfigManifest` (`updateActive`, `snapshotActiveToPrevious`, `snapshotActiveToGolden`, `save`, `load`, `getActiveVersion`, `getPreviousVersion`, `getGoldenVersion`) concurrently from multiple threads without corruption or assertions failing.

### 3.5 `test/web/tests/ota.spec.ts`
Update and expand Playwright E2E tests for `ota.js`:
- Two-step flow: click `#btn-ota-check` -> `POST /api/ota/check` returns `update_available: true` -> verify `#ota-available-panel` displays available version (with release notes link when configured), channel, security version, size, and `#btn-ota-install` ("Confirm Install") -> click `#btn-ota-install` -> `POST /api/ota` (`install` / `checkGithub`) -> status polling tracks `downloading` -> `verifying` -> `complete` + reboot overlay.
- Up-to-date path: `POST /api/ota/check` returns `update_available: false` -> shows `Already up to date`, keeps `#ota-available-panel` and progress bar hidden.
- Error path: `POST /api/ota/check` fails (HTTP 500) -> shows error status, keeps `#ota-available-panel` hidden.
- XSS escaping on `available_version` / `available_channel` in `#ota-available-panel`.
- Preserve tests for `loadStatus()` pre-populated `update_available`, manual upload, rollback, channel selector, and DRAM warning.

### 3.6 `docs/developer/ota-update-system.md`
Update `docs/developer/ota-update-system.md` to document:
- Two-step `checkForUpdate()` + `POST /api/ota/check` + `GET /api/ota` + `ota_check_now` + Confirm Install UI flow.
- `#226` Part 2 consumer APIs: `setDeferralCheck(bool (*cb)(void*), void* ctx)` (GRAVE-05), `setDefaultAutoCheck(bool)`, `setDefaultCheckOnBoot(bool)`, and scheduled-check `Error` recovery.
- `#227` `ota.progress` ring buffer (≥ 8 slots + terminal preservation) and progress throttling (≥ 2% or ≥ 250 ms).
- Ensure `doc_lint.py` and `check_doc_cpp_samples.py` pass cleanly.

### 3.7 Fix ArduinoJson v7 `char[N]` Reference Zero-Copy Bug (`modules/OTAUpdateManager/OTAUpdateManager.cpp`)
In `modules/OTAUpdateManager/OTAUpdateManager.cpp`, cast every stack-local `char[N]` / `const char[N]` array assigned into an ArduinoJson `JsonDocument` or `JsonObject` to `const char*` (via `static_cast<const char*>(...)`) so ArduinoJson's `StringAdapter<const TChar*>` copies the string with `strlen` instead of storing a dangling pointer with fixed length `N - 1` (`populateAvailableUpdateJson_()`, `handleCheckRequest_()`, `status` action `channelBuf`, `ota_get_status`, `ota_check_now`).

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` — must exit 0.
2. Run native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) across:
   - `test_otaUpdateManager`
   - `test_bleManager`
   - `test_dataManager`
   - `test_configManager`
   - `test_config_manifest`
   - `test_eventBus`
   - `test_ota_fail_closed`
   - `test_application`
   All must pass 100%.
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, ensure `.memory/` has no stray drift, and run `pa wo verify WO-333.3`.

---

## Completion Report
### Summary of Completed Work
All `WO-333.3` deliverables (including §3.7 fix for the ArduinoJson v7 `const char(&)[N]` zero-copy dangling stack pointer bug discovered during test verification) are implemented and passing 100%:

- **`modules/OTAUpdateManager/OTAUpdateManager.cpp` (§3.7):** Cast `char[N]` / `const char[N]` fields to `static_cast<const char*>(...)` before assigning into `JsonDocument` / `JsonObject` in `serializeConfig()`, `handleCheckRequest_()`, `populateAvailableUpdateJson_()`, `status` action `channelBuf`, `ota_get_status`, and `ota_check_now` so ArduinoJson v7 (`StringAdapter<const TChar*>`) copies strings using `strlen` instead of storing dangling stack pointers with fixed length `N - 1`.
- **`test/stubs/platform/WiFiClient.h` & `HTTPClient.h` (§3.1):** Added optional `setMockData()` / `clearMockData()` stream buffer support and static `setMockResponder()` / `enqueueMockResponse()` / `resetMocks()` / `mockRequestedUrls()` hooks while preserving 100% default stub compatibility.
- **`test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` (§3.2):** Added 8 comprehensive PR-333 GoogleTests covering `#227` 8-slot non-terminal + 2-slot terminal ring buffer, progress throttling (`>= 2%` delta / `>= 250 ms` / initial `0%` / terminal), `std::thread` concurrency, two-step `checkForUpdate()` + REST + MCP + anti-rollback rejection, `#226` Part 2 `setDeferralCheck()` boot/daily veto + manual bypass, `setDefaultAutoCheck(false)` / `setDefaultCheckOnBoot(false)`, and scheduled-check `Error` recovery.
- **`test/test_unit/test_dataManager/test_main.cpp` (§3.3):** Added `HealthPayloadRing_PublishesDistinctNonOverlappingPayloads` and `HealthPayloadRing_PreservesFull16SlotRingDepth`.
- **`test/test_unit/test_configManager/test_configManager.cpp` (§3.4):** Added `ConfigManifest_ConcurrentReadWriteSnapshotSaveLoad`.
- **`test/web/tests/ota.spec.ts` (§3.5):** Updated check/error tests to `POST /api/ota/check` and added two-step Check → Confirm Install → poll (`downloading` → `verifying` → `complete` + `#reboot-overlay`), up-to-date, `loadStatus()` pre-populated panel, and XSS escaping E2E tests.
- **`docs/developer/ota-update-system.md` (§3.6):** Documented two-step `checkForUpdate()` / REST / MCP / portal UI flow, `#226` Part 2 (`setDeferralCheck`, `setDefaultAutoCheck`, `setDefaultCheckOnBoot`, scheduled `Error` recovery), and `#227` `ota.progress` ring buffer + throttling.

### Verification Results
- `verification_command`: **PASSED** (exit 0) — `check_newlib_printf.py` (0 violations), `pytest scripts/tests/` (202 passed), `doc_lint.py` (0 errors), `check_doc_cpp_samples.py` (49 contracts + 42 samples passed, 0 failed), `run_web_tests.py` (103 passed).
- `pio_test(environment="native")`:
  - `test_unit/test_otaUpdateManager`: **37/37 PASSED**
  - `test_unit/test_bleManager`: **66/66 PASSED**
  - `test_unit/test_dataManager`: **69/69 PASSED**
  - `test_unit/test_configManager`: **77/77 PASSED**
  - `test_unit/test_config_manifest`: **13/13 PASSED**
  - `test_unit/test_eventbus`: **20/20 PASSED**
  - `test_unit/test_ota_fail_closed`: **10/10 PASSED**
  - `test_unit/test_application`: **54/54 PASSED**

### Decisions Made & Dead Ends
- **Decision:** Exercised `publishProgress()` ring buffer and throttling through the public `handleSignedUpload()` + `finaliseSignedUpload()` API using `_arduinoMockMillis()` and power-of-2 `MockOtaHttpRequest` content lengths (`64 * 65536` and `256 * 65536`) rather than adding friend-access test hooks.
- **Dead End (resolved):** Initial ring-buffer/throttling tests attempted a second upload directly after `OTAState::Complete` (rejected 409); switching the first upload to omit `.sig` transitions cleanly to `OTAState::Error`, enabling a retry upload to wrap `_progressRing` around the preserved terminal slot.
- **Out-of-Scope Bug Resolved via Escalation `esc_792a13ad1474`:** Discovered and fixed the ArduinoJson v7 `const char(&)[N]` zero-copy dangling stack pointer bug in `OTAUpdateManager.cpp` after PA amended `WO-333.3` (§3.7).
