---
schema_version: 1
wo_id: WO-334.3
pr_id: PR-334
title: Comprehensive unit tests and developer docs for PR-334
complexity: standard
status: COMPLETED
allowed_files:
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
- test/test_unit/test_dataManager/test_main.cpp
- test/test_unit/test_bleManager/test_bleManager.cpp
- docs/developer/performance-guide.md
- docs/developer/ota-update-system.md
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/README.md
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3
  scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 41efa7779c6451ad08a7448f960e49dfb474b00a195f317caa60e6c4552eb4c9
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_bfaa36293ca5
  commit_sha: 11cdb8696ad625f1364ffeeb4024da7752f1db19
  files_modified:
  - docs/developer/ota-update-system.md
  - docs/developer/performance-guide.md
  - test/test_unit/test_bleManager/test_bleManager.cpp
  - test/test_unit/test_dataManager/test_main.cpp
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py: [web-tests] All web tests passed (103 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-334.3 — Comprehensive unit tests and developer docs for PR-334

## 1. Role & Objective

You are executing `WO-334.3` on branch `feat/pr-334-ota-memory-headroom` for `PR-334` (`prog-ota-stabilisation`). Your objective is to add comprehensive native GoogleTests for `#230` (`OTA_PREPARING`, `DataManager` pause/resume, `BLEManager` `Pause` vs `FullTeardown` + recovery reboot) and `#320` OTA MCP schemas, and update `docs/developer/performance-guide.md` and `docs/developer/ota-update-system.md` to document `#320`, `#321`, and `#230` accurately (passing all doc and C++ sample linters).

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `modules/BLEManager/README.md`, `docs/design_specification.md`, `README.md`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Unit Test Header Isolation:** In `test/test_unit/test_bleManager/test_bleManager.cpp`, do NOT `#include "Application.hpp"` (causes LDF errors on native); use `EventBus` + `BLEManager::handleOtaPreparingForTesting(...)` / `stub_set_free_internal_dram(...)` / `stub_bt_mem_release_count()` / `stub_esp_restart_count()`.
- **Doc Lint & C++ Sample Contract:** Any C++ snippets added to `docs/developer/*.md` MUST satisfy `scripts/doc_lint.py` and `scripts/check_doc_cpp_samples.py` (compile-checked or marked `// no-compile` if illustrative pseudocode, and zero `%zu`/`%llu` violations in `check_newlib_printf.py`).
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`) for all native GoogleTests. Never run raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 `test_otaUpdateManager.cpp`
Add unit tests verifying:
1. `OTA_PREPARING` lifecycle during manual upload:
   - When `handleSignedUpload()` passes initial header/key checks (`Update.begin()` called) and then fails in `finaliseSignedUpload()` (e.g. missing/invalid signature), `ApplicationEvents::OTA_PREPARING` fires once with `preparing == true` before flash write and once with `preparing == false` upon abort/failure.
   - When `handleSignedUpload()` rejects invalid magic (`0x00`) at `index == 0` before `Update.begin()`, `OTA_PREPARING` is NOT fired spuriously.
2. `OTAUpdateManager::registerMCPTools()` registers `ota_get_status`, `ota_check_now`, and `ota_trigger_update` with static `rawSchemaJson` (`!= nullptr`, `legacySchemaJson.empty()`) and valid JSON schema for `ota_trigger_update`.

### 3.2 `test/test_unit/test_dataManager/test_main.cpp`
Add unit tests verifying:
1. Subscribing via `DataManager::setEventBus(&bus)` and publishing `ApplicationEvents::OTA_PREPARING` with `preparing = true` sets `isOtaPaused() == true` and stops `processNext()` from calling `IDataSource::fetchUpdate()`.
2. Publishing `ApplicationEvents::OTA_PREPARING` with `preparing = false` clears `isOtaPaused() == false` and allows `processNext()` to resume fetching the registered `IDataSource`.
3. Calling `setEventBus(nullptr)` or replacing `EventBus` unsubscribes cleanly without dangling callbacks.

### 3.3 `test_bleManager.cpp`
Add unit tests verifying:
1. **Config round-trip:** `applyConfig`, `serializeConfig`, and `resetConfig` preserve and restore `otaMode` (`"pause"` vs `"full_teardown"`) and `otaTeardownThresholdBytes` (default `81920`).
2. **`Pause` mode (default):** With `otaMode == BLEOtaMode::Pause` and low simulated internal DRAM (`stub_set_free_internal_dram(40000)`), `OTA_PREPARING(true)` + `tick()` pauses BLE (`State::Paused`) without calling `esp_bt_mem_release()`, and `OTA_PREPARING(false)` + `tick()` resumes (`State::Active`).
3. **`FullTeardown` above threshold:** With `otaMode == BLEOtaMode::FullTeardown`, `otaTeardownThresholdBytes = 81920`, and high simulated DRAM (`stub_set_free_internal_dram(120000)`), `OTA_PREPARING(true)` + `tick()` falls back to `Pause` (`stub_bt_mem_release_count() == 0`) and resumes cleanly on `OTA_PREPARING(false)`.
4. **`FullTeardown` below threshold + safe recovery reboot:** With `otaMode == BLEOtaMode::FullTeardown`, `otaTeardownThresholdBytes = 81920`, and low simulated DRAM (`stub_set_free_internal_dram(50000)`):
   - `OTA_PREPARING(true)` + `tick()` calls `_stack.deinit()` + `esp_bt_mem_release(ESP_BT_MODE_BTDM)` (`stub_bt_mem_release_count() == 1`), sets `isOtaBtMemReleased() == true`, and transitions out of `Active` (`State::Disabled`).
   - Subsequent `tick()` calls do NOT re-initialize the BLE stack (`_stack.isInitialized() == false`).
   - Receiving `OTA_PREPARING(false)` (or `handleOtaProgressForTesting(true, false)`) + `tick()` does NOT call `resume()` or `_stack.init()` and DOES trigger safe recovery reboot (`wasOtaRecoveryRebootTriggered() == true` and `stub_esp_restart_count() == 1`).
5. Always reset `stub_reset_heap_caps()`, `stub_reset_bt_mem_release_count()`, and `stub_reset_esp_restart_count()` in `SetUp()`/`TearDown()`.

### 3.4 Developer Documentation
1. `docs/developer/performance-guide.md`:
   - Document `#320` PROGMEM pre-serialized MCP schemas (`MCPToolRegistry::addTool(..., const char* inputSchemaJson, ...)`), streaming `tools/list` (`ArduinoJson::serialized`), and Serial input overflow error handling (`-32600`).
   - Document `#321` ESP32-S3 PSRAM offload (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`) alongside the SPI flash XIP-cache safety invariants (NimBLE `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` and `httpd`, `ota_worker`, `DataManager`, `Audit`, `loopTask` stacks strictly in internal DRAM).
2. `docs/developer/ota-update-system.md`:
   - Document `#230` OTA memory preparation: `ApplicationEvents::OTA_PREPARING` (`OtaPreparingPayload{bool preparing}`), `DataManager` fetch pause & TLS client release/resume, and `BLEManager` `BLEOtaMode::Pause` vs `BLEOtaMode::FullTeardown` (`otaTeardownThresholdBytes`, `esp_bt_mem_release`, and safe recovery reboot on OTA abort).

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` — must exit 0.
2. Run ALL native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) for:
   - `test_mcpServer`
   - `test_otaUpdateManager`
   - `test_bleManager`
   - `test_dataManager`
   - `test_application`
   All must pass 100%.
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, and run `pa wo verify WO-334.3`.

---

## Completion Report
<!-- Populated by Tier 3 Engineer upon completion -->

### Summary
Added comprehensive native GoogleTests for `#230` (`OTA_PREPARING`, `DataManager` pause/resume & EventBus unsubscribe/replace, `BLEManager` `Pause` vs `FullTeardown` + recovery reboot) and `#320` (OTA MCP tool static `rawSchemaJson` schemas), and updated `docs/developer/performance-guide.md` and `docs/developer/ota-update-system.md` covering `#320`, `#321`, and `#230`.

### Modified Files (all within `allowed_files`)
- `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` — Added `ManualUpload_OtaPreparingFiresOnBeginAndResumesOnAbort`, `ManualUpload_InvalidMagicDoesNotFireOtaPreparing`, and `RegisterMCPTools_UsesStaticRawSchemasAndValidTriggerSchema`.
- `test/test_unit/test_dataManager/test_main.cpp` — Added `OtaPreparing_TruePausesFetchesAndFalseResumes` and `OtaPreparing_SetEventBusNullOrReplaceUnsubscribesCleanly` (under `#ifdef WITH_OTA`).
- `test/test_unit/test_bleManager/test_bleManager.cpp` — Added `BLEManagerOtaTest` fixture (`SetUp`/`TearDown` resetting `stub_reset_heap_caps()`, `stub_reset_bt_mem_release_count()`, `stub_reset_esp_restart_count()`) and 5 tests: `ConfigRoundTrip_OtaModeAndThreshold`, `OtaPreparing_PauseModePausesWithoutBtReleaseAndResumes`, `OtaPreparing_FullTeardownAboveThresholdFallsBackToPause`, `OtaPreparing_FullTeardownBelowThresholdReleasesBtMemAndRecoveryReboots`, and `OtaProgressFailure_AfterFullTeardownTriggersRecoveryRebootOnce` (without including `Application.hpp`).
- `docs/developer/performance-guide.md` — Documented `#321` ESP32-S3 PSRAM TLS/lwIP offload (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`) with SPI flash XIP-cache safety invariants (`CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` and `httpd`, `ota_worker`, `DataManager`, `Audit`, `loopTask` stacks in internal DRAM), `Application::_reportHeap()` DRAM/PSRAM telemetry, and `#320` PROGMEM pre-serialized MCP schemas (`MCPToolRegistry::addTool`, `MCPToolEntry::rawSchemaJson`), streaming `tools/list` (`ArduinoJson::serialized`), and Serial input overflow error handling (`-32600`).
- `docs/developer/ota-update-system.md` — Documented `#230` `ApplicationEvents::OTA_PREPARING` (`OtaPreparingPayload`), `DataManager` fetch pause & TLS client release/resume, and `BLEManager` `BLEOtaMode::Pause` vs `BLEOtaMode::FullTeardown` (`otaTeardownThresholdBytes`, `esp_bt_mem_release(ESP_BT_MODE_BTDM)`, non-reinit guard, and safe recovery reboot on abort/failure).

### Verification Results
1. **`verification_command`:**
   `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` -> **EXIT 0**:
   - `check_newlib_printf`: OK (0 violations)
   - `pytest scripts/tests/`: 202 passed in 1.57s
   - `doc_lint.py`: passed
   - `check_doc_cpp_samples.py`: 36 files scanned, 51 contracts PASSED, 42 samples PASSED, 0 FAILED
   - `run_web_tests.py`: 103 passed
2. **Native GoogleTests (`pio_test`, `environment="native"`):**
   - `test_unit/test_mcpServer`: **81/81 passed**
   - `test_unit/test_otaUpdateManager`: **40/40 passed**
   - `test_unit/test_bleManager`: **71/71 passed**
   - `test_unit/test_dataManager`: **71/71 passed**
   - `test_unit/test_application`: **54/54 passed**

### Distillation Notes
- **decisions_made:**
  - In `test_bleManager.cpp`, verified non-re-initialization of the BLE stack after `FullTeardown` via `BLEManager` public observables (`getState() == Disabled`, `isAdvertising() == false`, `isOtaBtMemReleased() == true`, and forcing `Idle` + `tick()` still blocks transition to `Starting`/`Active`) without touching out-of-scope `BLEManager.hpp` or including `Application.hpp`.
  - In `test_otaUpdateManager.cpp`, verified `OTA_PREPARING` failure/abort emission via missing `.sig` (`sigLen == 0` -> HTTP 400 in `finaliseSignedUpload()`) and verified invalid `0x00` magic at `index == 0` never emits `OTA_PREPARING` spuriously.
  - Added a compilable `ExampleMcpModule` C++ sample in `docs/developer/performance-guide.md` so `check_doc_cpp_samples.py` validates the `#320` `addTool(..., const char* inputSchemaJson, ...)` API directly against real headers.
- **dead_ends:**
  - None encountered.
