---
schema_version: 1
wo_id: WO-333.3
pr_id: PR-333
title: Comprehensive unit tests, Playwright E2E tests, and developer docs for PR-333
complexity: standard
status: PENDING
allowed_files:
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
spec_hash: 13223a43a8b665a4f723aba7e8d88d6f858272a59f346e74ec7aa397e3a1f97a
completion: null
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
<!-- Populated by Tier 3 Engineer upon completion -->
