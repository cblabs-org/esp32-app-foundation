---
schema_version: 1
wo_id: WO-355.1
pr_id: PR-355
title: Add OTADownloadEngine pre-commit hook and extend native OTA/partition/NVS stubs
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- lib/OTADownloadEngine/OTADownloadEngine.hpp
- lib/OTADownloadEngine/OTADownloadEngine.cpp
- test/stubs/platform/esp_partition.h
- test/stubs/platform/esp_ota_ops.h
- test/stubs/platform/esp_image_format.h
- test/stubs/platform/Preferences.h
- test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
forbidden_files:
- modules/OTAUpdateManager/OTAUpdateManager.hpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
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
spec_hash: 1e70909141c10bfe570abc9d526da01518a91fbe1efc668ae38ec6081065e38c
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_7cfee0fe5776
  commit_sha: 5efb9ef9ed4be14af2bf9d457f01b78130a5a9bc
  files_modified:
  - lib/OTADownloadEngine/OTADownloadEngine.cpp
  - lib/OTADownloadEngine/OTADownloadEngine.hpp
  - test/stubs/platform/Preferences.h
  - test/stubs/platform/esp_image_format.h
  - test/stubs/platform/esp_ota_ops.h
  - test/stubs/platform/esp_partition.h
  - test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py:
    All include linting checks passed!'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-355.1 — Add OTADownloadEngine pre-commit hook and extend native OTA/partition/NVS stubs

## 1. Role & Objective

Prepare the decoupled pull-OTA commit hook and native unit-test stubs required by `WO-355.2`:
1. Expose a typed function-pointer + `void*` pre-commit hook (`OTAPreCommitCallback`) on `OTADownloadEngine`, invoked immediately before `Update.end()` (after size, SHA-256, and cryptographic signature checks all pass). Keep `OTADownloadEngine` completely free of Arduino `Preferences` and `std::function`.
2. Extend the native platform stubs in `test/stubs/platform/` (`Preferences.h`, `esp_partition.h`, `esp_ota_ops.h`, and new `esp_image_format.h`) to mirror the ESP-IDF APIs needed for predecessor-verified rollback, image verification, and sector-0 abort scrubbing, while keeping 100% backward compatibility with all existing tests.

## 2. Strict Boundary Box & Constraints

- **Allowed files only:** listed in frontmatter `allowed_files`.
- **No `Preferences` coupling in `OTADownloadEngine`** and **no `std::function`**.
- **Do NOT touch** `modules/OTAUpdateManager/`, `platformio.ini`, `hardware/`, or `.memory/`.
- **Test tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tool (`pio_test`, `environment: "native"`, `filter: "test_ota_download_engine"`) — never raw `pio` CLI.
- **No branch/remote/PR git commands** (Rule R4).

## 3. Line-Item Instructions

1. **`lib/OTADownloadEngine/OTADownloadEngine.hpp` & `.cpp`:**
   - Define `using OTAPreCommitCallback = void(*)(void* context);` right alongside `OTAProgressCallback`.
   - Add public method `void setPreCommitCallback(OTAPreCommitCallback cb, void* context = nullptr);`.
   - Add private members `OTAPreCommitCallback _preCommitCb = nullptr;` and `void* _preCommitCtx = nullptr;`.
   - Initialize both in `OTADownloadEngine::OTADownloadEngine()`.
   - Implement `setPreCommitCallback()` to assign `_preCommitCb` and `_preCommitCtx`.
   - In `OTADownloadEngine::downloadAndFlash()`, in Step 11 immediately before `if (!Update.end())`, invoke:
     ```cpp
     if (_preCommitCb) {
         _preCommitCb(_preCommitCtx);
     }
     ```
     (After `_expectedSize`, `shaGuard`, and `_verifier->verify(...)` checks have all passed — never on aborted/rejected downloads. Returning `void` is intentional so a best-effort predecessor snapshot hiccup does not block an otherwise verified upgrade.)
   - Update file header comment list if appropriate.
2. **`test/stubs/platform/Preferences.h`:**
   - Add `bool clear()`: if `_readOnly` return `false`; clear `_sharedStore()[_namespace]` and return `true`.
   - Add `bool remove(const char* key)`: if `!key || _readOnly` return `false`; erase `key` from `_sharedStore()[_namespace]` and return `true` if erased (or `false` if not found).
3. **`test/stubs/platform/esp_partition.h`:**
   - Keep `esp_partition_t` aggregate-initializable with `{"label"}` by giving `address` and `size` default member initializers:
     ```cpp
     typedef struct {
         const char* label;
         uint32_t address = 0;
         uint32_t size = 0;
     } esp_partition_t;

     typedef struct {
         uint32_t offset;
         uint32_t size;
     } esp_partition_pos_t;
     ```
   - Add resettable `MockPartitionState` + `inline MockPartitionState& _mockPartitionState()`:
     - `bool returnNullRunningPartition = false;`
     - `esp_err_t getSha256Result = ESP_OK;`
     - `uint8_t runningSha256[32] = {};`
     - `uint8_t updateSha256[32] = {};`
     - `esp_err_t readResult = ESP_OK;`
     - `uint8_t firstByte = 0xE9;`
     - `esp_err_t eraseResult = ESP_OK;`
     - `int eraseCalls = 0;`
     - `uint32_t lastEraseOffset = 0;`
     - `uint32_t lastEraseSize = 0;`
     - `const esp_partition_t* lastErasedPartition = nullptr;`
   - Include `<cstddef>`, `<cstring>`, and `"esp_system.h"`. Declare `typedef int esp_err_t;` unconditionally (matching `Arduino.h`, `PsychicHttp.h`, `esp_task_wdt.h`) and guard `#ifndef ESP_OK` (`0`) / `#ifndef ESP_FAIL` (`-1`) independently — do NOT nest `esp_err_t` inside `#ifndef ESP_OK`.
   - Update `esp_ota_get_running_partition()` inside `esp_partition.h` to return `nullptr` when `_mockPartitionState().returnNullRunningPartition` is `true`, otherwise return the static `{"native"}` partition pointer (avoids circular include with `esp_ota_ops.h` and keeps standalone `esp_partition.h` consumers working).
   - Implement:
     - `inline esp_err_t esp_partition_get_sha256(const esp_partition_t* partition, uint8_t* sha_256)` — returns `-1` if null; returns `st.getSha256Result` if `!= ESP_OK`; copies `st.runningSha256` if `partition == esp_ota_get_running_partition()` else `st.updateSha256`.
     - `inline esp_err_t esp_partition_read(const esp_partition_t* partition, size_t src_offset, void* dst, size_t size)` — returns `-1` if null; returns `st.readResult` if `!= ESP_OK`; zero-fills `dst` and sets `bytes[0] = st.firstByte` when `src_offset == 0 && size > 0`.
     - `inline esp_err_t esp_partition_erase_range(const esp_partition_t* partition, size_t offset, size_t size)` — returns `-1` if null; increments `eraseCalls`, records `lastErasedPartition`/`lastEraseOffset`/`lastEraseSize`, returns `st.eraseResult`.
4. **`test/stubs/platform/esp_ota_ops.h`:**
   - Extend `MockOtaOpsState` with backward-compatible defaulted fields (do NOT put `returnNullRunningPartition` here — it lives in `MockPartitionState` in `esp_partition.h` to avoid circular includes):
     - `esp_err_t getRunningPartitionDescResult = ESP_OK;`
     - `esp_app_desc_t runningPartitionDesc{};`
   - Update `esp_ota_get_partition_description()` so if `partition == esp_ota_get_running_partition()`, it checks `st.getRunningPartitionDescResult` and copies `st.runningPartitionDesc`; otherwise preserves existing behavior for `st.getPartitionDescResult` and `st.partitionDesc`.
5. **`test/stubs/platform/esp_image_format.h` (new file):**
   - Mirror ESP-IDF minimal API:
     - `#include "esp_partition.h"` and `#include "esp_app_format.h"`
     - `#ifndef ESP_IMAGE_HEADER_MAGIC` / `#define ESP_IMAGE_HEADER_MAGIC 0xE9` / `#endif`
     - `typedef enum { ESP_IMAGE_VERIFY = 0, ESP_IMAGE_VERIFY_SILENT = 1, ESP_IMAGE_VERIFY_CHIP_ID = 2 } esp_image_verify_mode_t;`
     - `typedef struct { uint32_t start_addr; uint32_t image_len; } esp_image_metadata_t;`
     - `struct MockImageFormatState { esp_err_t verifyResult = ESP_OK; int verifyCalls = 0; bool lastDataWasNonNull = false; uint32_t lastOffset = 0; uint32_t lastSize = 0; };`
     - `inline MockImageFormatState& _mockImageFormatState()`
     - `inline esp_err_t esp_image_verify(esp_image_verify_mode_t mode, const esp_partition_pos_t* part, esp_image_metadata_t* data)` — increments `verifyCalls`, records `lastDataWasNonNull = (data != nullptr)` and `part->offset`/`part->size`, returns `verifyResult` (returns `-1` if `part == nullptr || data == nullptr`).
6. **`test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`:**
   - Add a focused unit test verifying `setPreCommitCallback` stores/accepts a typed function pointer + context and compiles cleanly on native without `Preferences` or `std::function` (and verifies `OTAError` / stub defaults work as expected).
   - Also check `test_ota_fail_closed` builds/passes without modification!

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `pio_test` (`environment: "native"`, `filter: "test_ota_download_engine"`) and `pio_test` (`environment: "native"`, `filter: "test_ota_fail_closed"`) via `pio-antigravity_pio` MCP tool — confirm 100% pass (and release any held lock via `pio_task_control` only if one remains stuck after your run).
2. Run `~/.local/bin/pa wo verify WO-355.1` (note: use CLI fallback if `pa_wo_verify` MCP fails with Python 3.14 `pydantic_core`).
3. Fill out `## Completion Report` below and confirm clean commit trailers.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** Completed within strict `allowed_files` boundary.
- **Files modified/created:**
  - `lib/OTADownloadEngine/OTADownloadEngine.hpp`
  - `lib/OTADownloadEngine/OTADownloadEngine.cpp`
  - `test/stubs/platform/Preferences.h`
  - `test/stubs/platform/esp_partition.h`
  - `test/stubs/platform/esp_ota_ops.h`
  - `test/stubs/platform/esp_image_format.h` (new)
  - `test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`
- **Verification:**
  - `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py` — exit 0 (0 violations).
  - Native unit tests executed by Tier 2 PA via `pio-antigravity_pio` `pio_test` (server not enabled in Tier 3 worker subagent context):
    - `pio_test(environment: "native", filter: "test_ota_download_engine")` — `Tests passed (native).`
    - `pio_test(environment: "native", filter: "test_ota_fail_closed")` — `Tests passed (native).`
