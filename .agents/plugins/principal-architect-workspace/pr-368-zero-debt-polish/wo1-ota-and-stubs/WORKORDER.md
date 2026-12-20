---
schema_version: 1
wo_id: WO-368.1
pr_id: PR-368
title: Scrub inactive slot on pull-OTA aborts, investigate 409 flush, fix esp_partition_t
  linkage
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- lib/OTADownloadEngine/OTADownloadEngine.cpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- test/stubs/platform/esp_partition.h
- test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
- test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
forbidden_files: []
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 6d1b347ab614f73201d4d7f79c4e201b21a4c2f98e0e3984cd57725b9dee4155
completion:
  commit_sha: be13c76fdb17e38023bd6aebca18c9fe28bcc55a
  receipt_id: null
  files_modified:
  - lib/OTADownloadEngine/OTADownloadEngine.cpp
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - test/stubs/platform/esp_partition.h
  - test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
  verification_summary: "check_newlib_printf: OK (0 violations); grep Update.abort confirms single call inside abortAndScrubInactiveSlot() (line 212). pio_test/pio_build and git commit delegated to PA per Wave 1 coordination."
---

# WO-368.1 — Scrub inactive slot on pull-OTA aborts, investigate 409 flush, fix esp_partition_t linkage

## 1. Role & Objective

Close Charter Goal 1 of `PR-368` by:
1. Adding an internal `abortAndScrubInactiveSlot()` helper in `lib/OTADownloadEngine/OTADownloadEngine.cpp` matching `OTAUpdateManager::abortAndScrubInactiveSlot_()` and invoking it on all 7 pull-OTA `Update.abort()` failure paths.
2. Investigating `NormalBootUploadRejectHandler::handleRequest()` in `modules/OTAUpdateManager/OTAUpdateManager.cpp` so the HTTP `409` JSON body (`code: "ota_boot_required"`) is flushed cleanly before socket close (or documenting clearly if kernel TCP RST on unread request bytes is unavoidable after `httpd_resp_send()` + `Connection: close`).
3. Fixing `-Wnon-c-typedef-for-linkage` in `test/stubs/platform/esp_partition.h`.
4. Adding native unit test coverage for inactive-slot sector-0 scrub on pull-OTA abort in `test_ota_download_engine.cpp` (and any `NormalBootUploadRejectHandler` behavior change in `test_otaUpdateManager.cpp` if applicable).

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** ONLY modify the 5 files listed in `allowed_files` above.
- **Forbidden actions:** Do NOT run `pio`, `platformio`, or `esptool` CLI (`04-mcp-tooling.md` — PA runs `pio_test`/`pio_build` via MCP). Do NOT touch `.memory/`, `PROGRAM.md`, or any file outside `allowed_files`. Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, or `git merge`.
- **No `std::function` / heap bloat / `printf` float pitfalls:** Follow repo conventions (fixed-size buffers, `ESP_LOG*`, C++17).
- **Minimal diff:** Do not change unrelated lines in `OTADownloadEngine.cpp` or `OTAUpdateManager.cpp`.

## 3. Line-Item Instructions

1. **`lib/OTADownloadEngine/OTADownloadEngine.cpp`:**
   - Include `<esp_ota_ops.h>` and `<esp_partition.h>` inside the hardware implementation section (around lines 166-176; both exist in ESP-IDF and in `test/stubs/platform/`).
   - In the anonymous namespace near lines 178-210, add:
     ```cpp
     void abortAndScrubInactiveSlot() {
         Update.abort();
         const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
         if (next != nullptr && next->size >= 4096u) {
             esp_err_t err = esp_partition_erase_range(next, 0, 4096u);
             if (err != ESP_OK) {
                 ESP_LOGW(TAG, "abortAndScrubInactiveSlot: failed to erase first sector of '%s' (%d)",
                          next->label ? next->label : "unknown", static_cast<int>(err));
             }
         }
     }
     ```
   - Replace all 7 `Update.abort();` calls in `downloadAndFlash()` (lines 656, 697, 714, 747, 758, 770, 777) with `abortAndScrubInactiveSlot();`.
   - Verify no remaining bare `Update.abort();` calls exist inside `downloadAndFlash()` after `Update.begin()`.

2. **`modules/OTAUpdateManager/OTAUpdateManager.cpp`:**
   - Inspect `NormalBootUploadRejectHandler::handleRequest()` (~lines 3419-3431) and PsychicHttp's `PsychicResponse::send()` (`.pio/libdeps/esp32dev_ota/PsychicHttp/src/PsychicResponse.cpp` if present, or headers).
   - Remember: `PsychicResponse::send()` calls `httpd_resp_send(...)` synchronously. Returning `ESP_FAIL` immediately causes ESP-IDF `httpd` to close the socket while the client may still be writing the multipart upload body, which on TCP/LWIP can emit RST when unread bytes remain in the RX buffer (`curl rc=56`).
   - Check whether adding `response->send()` flush / `lwip_shutdown(fd, SHUT_WR)` (only if safe and exposed via public `request->client()->socket()` / `httpd_req_to_sockfd(response->request())`) or `Connection: close` with `ESP_OK` vs `ESP_FAIL` is safe without jamming single-worker `httpd` with unread multipart bytes.
     - **CRITICAL invariant (`#359`/`PR-360`):** Never leave a keep-alive socket open with an unread multipart body jamming the single `httpd` worker!
     - If you can safely half-close TX (`shutdown(fd, SHUT_WR)`) or otherwise flush without blocking `httpd` or risking keep-alive jams, implement it minimally (guarded cleanly with `#ifdef ESP_PLATFORM` so native stubs compile cleanly) and explain the exact mechanism.
     - If kernel TCP RST on immediate unread request bytes is unavoidable after synchronous `httpd_resp_send()` + `Connection: close` + `return ESP_FAIL;` (RFC 7230 §6.6 / LWIP behavior), keep the `ESP_FAIL` safety guard and write a crisp, accurate technical comment documenting why `curl rc=56` can occur when a client keeps streaming multipart bytes after the early `409` rejection.
   - Ensure `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` stays green (add/update test only if `NormalBootUploadRejectHandler` behavior changes).

3. **`test/stubs/platform/esp_partition.h`:**
   - Line 18: Replace:
     ```cpp
     typedef struct {
         const char* label;
         uint32_t address = 0;
         uint32_t size = 0;
     } esp_partition_t;
     ```
     with:
     ```cpp
     struct esp_partition_t {
         const char* label;
         uint32_t address = 0;
         uint32_t size = 0;
     };
     ```
   - This eliminates `-Wnon-c-typedef-for-linkage` in C++17 while remaining source-compatible everywhere `esp_partition_t` is used.

4. **`test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`:**
   - Note: `test/stubs/platform/esp_ota_ops.h` initializes `updatePartition.size = 0` by default.
   - Add a test (or assert in `DownloadAndFlash_MidStreamFailureUnsubscribesTwdtViaRaii` and/or a dedicated test `DownloadAndFlash_AbortScrubsInactiveSlotFirstSector`) that sets:
     ```cpp
     _mockOtaOpsState().updatePartition.address = 0x190000u;
     _mockOtaOpsState().updatePartition.size = 0x180000u;
     ```
     triggers a pull-OTA abort failure path (e.g., `StreamReadTimeout` and/or `SignatureVerifyFailed`), and asserts:
     - `_mockPartitionState().eraseCalls == 1`
     - `_mockPartitionState().lastErasedPartition == &_mockOtaOpsState().updatePartition`
     - `_mockPartitionState().lastEraseOffset == 0u`
     - `_mockPartitionState().lastEraseSize == 4096u`
   - Also check one case where `updatePartition.size < 4096u` (or `returnNullUpdatePartition = true`) ensures `eraseCalls == 0` (no crash/out-of-bounds erase).
   - Verify any existing tests in `test_ota_download_engine.cpp` still cleanly reset `_mockOtaOpsState()` and `_mockPartitionState()` in `SetUp()`/`TearDown()`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/check_newlib_printf.py`.
- Confirm via `grep -n "Update.abort" lib/OTADownloadEngine/OTADownloadEngine.cpp` that only `abortAndScrubInactiveSlot()` calls `Update.abort()`.
- Record clearly in `## Completion Report` that `pio_test` (`native`: `test_ota_download_engine`, `test_otaUpdateManager`) and `pio_build` (`esp32dev_ota`, `esp32s3nano_ble_ota`) are delegated to the PA via MCP (`04-mcp-tooling.md`).
- Note `receipt_id: null` honestly if `pa wo verify` cannot pass due to pre-existing dirty `PROGRAM.md`/`pr-362`/`pr-363` files.
- Stage and commit ONLY your `allowed_files` + your `WORKORDER.md` (if in a branch workspace). Do NOT touch `.memory/`.
- Fill out `## Completion Report` in Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata).

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes

1. **`lib/OTADownloadEngine/OTADownloadEngine.cpp`**
   - Added `<esp_ota_ops.h>` and `<esp_partition.h>` includes in the hardware implementation section.
   - Added `abortAndScrubInactiveSlot()` in the anonymous namespace (line 211), calling `Update.abort()` and erasing sector 0 (4096 bytes) of `esp_ota_get_next_update_partition(nullptr)` when `next != nullptr && next->size >= 4096u`, logging a warning on erase failure (matching `OTAUpdateManager::abortAndScrubInactiveSlot_()`).
   - Replaced all 7 `Update.abort();` calls in `downloadAndFlash()` (`Update.write()` first chunk, `StreamReadTimeout`, `Update.write()` loop chunk, `SizeMismatch`, `Sha256Mismatch`, `SignatureFetchFailed`, `SignatureVerifyFailed`) with `abortAndScrubInactiveSlot();`.

2. **`modules/OTAUpdateManager/OTAUpdateManager.cpp`**
   - Included `<sys/socket.h>` under `#ifdef ESP_PLATFORM`.
   - Investigated `NormalBootUploadRejectHandler::handleRequest()` against `PsychicResponse::send()`, `httpd_main.c`, `api_msg.c`, and lwIP `tcp.c`:
     - On `return ESP_FAIL;`, `httpd_sess_delete()` calls `close(fd)` (`shut_close = 1`) -> `tcp_close_ext(tpcb, /*rst_on_unacked_data=*/1)` -> `tcp_close_shutdown()`, which emits an immediate **TCP RST** while `pcb->state == ESTABLISHED` whenever unread multipart bytes remain in RX (`refused_data != NULL || rcv_wnd != TCP_WND_MAX(pcb)`), racing with the client's read of the queued `409` JSON body (`curl rc=56`).
     - Added `#ifdef ESP_PLATFORM` `shutdown(fd, SHUT_WR)` (via `httpd_req_to_sockfd(response->request())`) immediately after a successful `response->send(409, ...)` and before `return ESP_FAIL;`. This invokes `tcp_shutdown(tpcb, 0, 1)` -> `tcp_close_shutdown(tpcb, 0)` -> `tcp_close_shutdown_fin()`, flushing the queued `409` response + `FIN` via `tcp_output()` and transitioning `ESTABLISHED -> FIN_WAIT_1` so the subsequent `close(fd)` skips the immediate RST-on-unread-data branch while still immediately closing the session (preventing single-worker keep-alive jams).
     - Documented that RFC 7230 §6.6 still permits RST if the client keeps sending data segments after the socket is closed.
   - `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp` was not modified because native behavior is unchanged (`#ifdef ESP_PLATFORM` guard).

3. **`test/stubs/platform/esp_partition.h`**
   - Replaced anonymous `typedef struct { ... } esp_partition_t;` with `struct esp_partition_t { ... };` to eliminate `-Wnon-c-typedef-for-linkage` in C++17.

4. **`test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`**
   - Added `DownloadAndFlash_AbortScrubsInactiveSlotFirstSector` verifying:
     - `StreamReadTimeout` and `SignatureVerifyFailed` both erase sector 0 (`offset = 0`, `size = 4096`) of `&_mockOtaOpsState().updatePartition` exactly once when `updatePartition.size = 0x180000u`.
     - Partition size `< 4096u` (`4095u`) and `returnNullUpdatePartition = true` both leave `eraseCalls == 0` with no crash.

### Verification

- `python3 scripts/check_newlib_printf.py`: `check_newlib_printf: OK (0 violations)`
- `grep -n "Update.abort" lib/OTADownloadEngine/OTADownloadEngine.cpp`:
  - `212:    Update.abort();` (only inside `abortAndScrubInactiveSlot()`).
- **Delegated to PA via MCP (`04-mcp-tooling.md`):**
  - `pio_test` (`native`: `test_ota_download_engine`, `test_otaUpdateManager`)
  - `pio_build` (`esp32dev_ota`, `esp32s3nano_ble_ota`)
- **Git / Receipt:** `commit_sha: null`, `receipt_id: null` — edits left clean in the shared workspace per PA Wave 1 coordination notes so PA runs MCP verification and creates the atomic commit for `WO-368.1`.
