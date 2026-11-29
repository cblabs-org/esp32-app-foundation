---
schema_version: 1
wo_id: WO-333.1
pr_id: PR-333
title: EventBus ring buffers (#227), BLE fallback removal, cross-task sync, and ConfigManifest
  mutex
complexity: architect
status: PENDING
allowed_files:
- lib/ConfigManifest/ConfigManifest.hpp
- lib/ConfigManifest/ConfigManifest.cpp
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- modules/DataManager/DataManager.hpp
- modules/DataManager/DataManager.cpp
- modules/BLEManager/BLEManager.hpp
- modules/BLEManager/BLEManager.cpp
- modules/BLEManager/README.md
- test/test_unit/test_bleManager/test_bleManager.cpp
- docs/developer/event-bus.md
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
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: a573dfe37d207686018718fb28490b8360f82095b8c67b214181bc77161fae6c
completion: null
---

# WO-333.1 — EventBus ring buffers (#227), BLE fallback removal, cross-task sync, and ConfigManifest mutex

## 1. Role & Objective

You are executing `WO-333.1` on branch `feat/pr-333-ota-concurrency-events` for `PR-333` (`prog-ota-stabilisation`). Your objective is to resolve `#227` EventBus payload tearing and throttling across `OTAUpdateManager`, `DataManager`, and `BLEManager`, document the async payload lifetime contract in `docs/developer/event-bus.md`, and add cross-task synchronization (`std::atomic` + mutex) to `OTAUpdateManager` and `lib/ConfigManifest/`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** Never touch `docs/design_specification.md`, `README.md`, `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Newlib-Nano:** Strictly obey `%u` + `static_cast<unsigned>(...)` for `size_t`. Never use `%zu`, `%llu`, or `PRI*64`.
- **GRAVE-05:** Never store `std::function` members.
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`) for all native GoogleTests. Never run raw `pio` CLI.
- **PsychicUploadHandler Invariant:** Keep `handleSignedUpload()` returning `ESP_OK` on conflicts/aborts so `finaliseSignedUpload()` always runs and sends JSON error responses (409/400/403/500).
- **Non-Blocking `tick()`:** `OTAUpdateManager::tick()` on `loopTask` must NEVER block waiting on long network/flash mutexes; lock only for fast metadata copies.

## 3. Technical Specification & Checklist

### 3.1 `OTAUpdateManager` Ring Buffer & Progress Throttling (`#227`)
In `modules/OTAUpdateManager/OTAUpdateManager.hpp` and `OTAUpdateManager.cpp`:
1. Replace single `OTAProgressEvent _progressEvent{};` with:
   - Non-terminal fixed ring buffer of at least 8 slots (`static constexpr size_t OTA_PROGRESS_RING_SIZE = 8; OTAProgressEvent _progressRing[OTA_PROGRESS_RING_SIZE]{}; size_t _progressRingHead = 0;`), AND
   - Reserved terminal slot(s) (`static constexpr size_t OTA_TERMINAL_RING_SIZE = 2; OTAProgressEvent _terminalProgressRing[OTA_TERMINAL_RING_SIZE]{}; size_t _terminalRingHead = 0;`) exclusively for `complete == true` events so non-terminal progress updates NEVER overwrite a queued terminal `complete == true` payload.
2. Track `_lastTerminalPublished` / `_lastTerminalSuccess` (replacing the old `if (!_progressEvent.complete || _progressEvent.success)` check in `finaliseSignedUpload()`) under mutex.
3. Implement throttling in `publishProgress(float progress, const char* status, bool complete, bool success)`:
   - Always update `_lastProgress` (`std::atomic<float>`) on every call so `/api/ota` status polling stays accurate.
   - Publish to `_eventBus` (`ApplicationEvents::OTA_PROGRESS`) when ANY of these conditions hold:
     - `complete == true` (terminal event — always published),
     - `!_hasPublishedProgress` (first event of a cycle / initial 0%),
     - `status` string changed from `_lastPublishedStatus` (compare safely via `strcmp` against a fixed `char _lastPublishedStatus[64]`),
     - `fabsf(progress - _lastPublishedProgress) >= 0.02f` (≥ 2% delta),
     - `(nowMs - _lastProgressPublishMs) >= 250u` (≥ 250 ms elapsed using rollover-safe `uint32_t` subtraction).
   - When `complete == true`, reset `_hasPublishedProgress = false` so the next cycle's initial 0% event always publishes.
   - Select payload pointer from `_terminalProgressRing` when `complete == true` or `_progressRing` when `complete == false`, release the lock BEFORE calling `_eventBus->publish(...)` (on native dispatch is synchronous and may re-enter `getState()` / `getLastProgress()`), and log at DEBUG level.

### 3.2 `OTAUpdateManager` Cross-Task Synchronization
In `modules/OTAUpdateManager/OTAUpdateManager.hpp` and `OTAUpdateManager.cpp`:
1. Make cross-task scalar state atomic (`#include <atomic>`):
   - `std::atomic<OTAState> _state{OTAState::Idle};`
   - `std::atomic<const char*> _lastOtaError{nullptr};` (all assigned values are static-lifetime string literals)
   - `std::atomic<float> _lastProgress{0.0f};`
   - `std::atomic<bool> _silentCheck{false};`
   - `std::atomic<bool> _updatesEnabled{true};`
   - `std::atomic<bool> _autoCheck{true};`
   - `std::atomic<bool> _checkOnBoot{true};`
   - `std::atomic<uint8_t> _checkHour{3};`
   - `std::atomic<bool> _checkNowRequested{false};`
   - `std::atomic<bool> _uploadInProgress{false};`
   - `std::atomic<bool> _uploadConflict{false};`
   - `std::atomic<uint32_t> _uploadLastChunkMs{0};`
2. Add `mutable std::recursive_mutex _stateMutex;` (`#include <mutex>`) to protect:
   - String/config metadata (`_channel`, `_lastCheckedChannel`, `_learnedManifestUrl`, `_deviceAppName`) across `applyConfig()`, `serializeConfig()`, `resetConfig()`, `performUpdateTask()`, `fetchAndVerifyManifest_()`, REST handlers, and `ota_get_status` MCP tool.
   - Progress ring/throttling state.
   - Upload session buffers/fields (`_uploadSigBuf`, `_uploadSigLen`, `_uploadBinSize`, `_uploadAborted`, `_uploadUpdateStarted`, `_uploadHttpError`, `_uploadErrorMsg`, `_uploadLastReportedBytes`, `_uploadVerifier`).
   - **Rule:** NEVER hold `_stateMutex` across blocking network/HTTP/TLS/flash I/O (`downloadRawFile_`, `fetchSignature`, `downloadAndFlash`, `Update.write`, `Update.end`, `delay`). Copy `_channel` / `_learnedManifestUrl` to local buffers under `_stateMutex` before blocking I/O.
   - In `tick()`, check `_uploadInProgress.load() && (currentMillis - _uploadLastChunkMs.load()) >= 30000u` first without locking; only acquire `_stateMutex` and double-check when a 30s upload timeout has actually occurred.

### 3.3 `lib/ConfigManifest/` Mutex Protection
In `lib/ConfigManifest/ConfigManifest.hpp` and `ConfigManifest.cpp`:
1. Add `mutable std::recursive_mutex _mutex;` (`#include <mutex>`) to `ConfigManifest`.
2. Acquire `std::lock_guard<std::recursive_mutex> lock(_mutex);` in `load()`, `save()`, `updateActive()`, `updatePrevious()`, `updateGolden()`, `getSlot()`, `getActiveVersion()`, `getPreviousVersion()`, `getGoldenVersion()`, `snapshotActiveToPrevious()`, and `snapshotActiveToGolden()`.

### 3.4 `DataManager` Ring Buffer (`#227`)
In `modules/DataManager/DataManager.hpp` and `DataManager.cpp`:
1. Replace single `DataSourceHealthPayload _publishPayload;` with a fixed ring buffer (`static constexpr size_t HEALTH_PAYLOAD_RING_SIZE = 16; DataSourceHealthPayload _healthPayloadRing[HEALTH_PAYLOAD_RING_SIZE]{}; size_t _healthPayloadRingHead = 0;`).
2. In `executeLoop()`, while holding `_registryMutex`, copy `r2._healthPayload` into `_healthPayloadRing[_healthPayloadRingHead]`, advance `_healthPayloadRingHead = (_healthPayloadRingHead + 1) % HEALTH_PAYLOAD_RING_SIZE`, release `_registryMutex`, and publish the captured ring-slot pointer via `_eventBus->publish(ApplicationEvents::DATA_SOURCE_HEALTH, payloadPtr)`.

### 3.5 `BLEManager` Fallback Removal & `_otaPaused` Guard (`#227`)
In `modules/BLEManager/BLEManager.hpp`, `modules/BLEManager/BLEManager.cpp`, `modules/BLEManager/README.md`, and `test/test_unit/test_bleManager/test_bleManager.cpp`:
1. Remove all `// FALLBACK(#227)` comments (replacing them with concise comments explaining ring-buffered `ota.progress` delivery and atomic `esp_event` -> `tick()` handoff, and update `modules/BLEManager/README.md` § OTA Progress Handling accordingly).
2. In `BLEManager::tick()` (`BLEManager.cpp`):
   - On `!complete`: only set `_otaPaused = true; pause("ota");` if `!_otaPaused && _state == State::Active`.
   - On `complete`: guard `resume()` on `_otaPaused`:
     ```cpp
     if (_otaPaused) {
         _otaPaused = false;
         if (!success) {
             resume();
         }
     }
     ```
     so an OTA failure event never calls `resume()` when BLE was paused administratively (not by OTA).
3. Add a unit test in `test/test_unit/test_bleManager/test_bleManager.cpp` verifying that an administrative `pause("admin")` is NOT resumed when `handleOtaProgressForTesting(true, false)` + `tick()` runs (`_otaPaused == false`), while OTA-initiated pause still resumes on `complete && !success`.

### 3.6 `docs/developer/event-bus.md` §2 Update
Update `docs/developer/event-bus.md` §2 (`Payload Lifetime Rule`) to document both:
- Subscriber-side synchronous callback lifetime (copy before returning from callback if deferring to another task/tick), AND
- Publisher-side ring-buffer / per-slot payload lifetime contract for async `EventBus::publish()` on target (`esp_event` loop dispatch), including terminal-event slot preservation and examples (`OTAUpdateManager` `ota.progress`, `DataManager` `data.source.health`).

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` — must exit 0.
2. Run native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) for:
   - `test_otaUpdateManager`
   - `test_bleManager`
   - `test_dataManager`
   - `test_configManager`
   - `test_config_manifest`
   - `test_eventBus`
   All must pass 100%.
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, ensure `.memory/` has no stray drift, and run `pa wo verify WO-333.1`.

---

## Completion Report
<!-- Populated by Tier 3 Engineer upon completion -->
