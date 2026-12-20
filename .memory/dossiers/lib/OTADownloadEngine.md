# lib/OTADownloadEngine

## Invariants & contracts

### [docseed-1ba1b0fe] **SHA-256 match:** Target partition SHA-256 (`esp_partition_get_sha256()`) matches recorded `"ota_rollback"/"sha256"`.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-1ecf8a5e] **Predecessor record exists:** `"ota_rollback"` has `"valid" == 1` and a 32-byte `"sha256"`.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-535b800e] **Create download engine** — configure `OTADownloadEngine` (expected version, expected `size`, expected `sha256`, device User-Agent, progress callback, and rollover-safe 32-bit timeouts via `isTimeoutElapsed()`).
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-76a639a7] **Forced `markAppValid()` Bypass:** If `checkSecurityVersion()` fails during post-boot blessing, `markAppValid()` calls `rollbackFirmware(true)` (`securityBypass = true`), bypassing checks 2–5 so the unblessed firmware can still recover to the inactive slot (check 1 still applies).
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9005ed3e] **Gate 3 (`PROJECT_VER` & `esp_app_desc_t.version`):** At build time, `scripts/inject_version.py` writes `.pio/ota_project_ver.cmake` (`set(PROJECT_VER "<version>")`), which `CMakeLists.txt` includes before `project.cmake` so ESP-IDF embeds `BUILD_VERSION` in `esp_app_desc_t.version`. During download, `OTADownloadEngine::validateAppDescVersion()` buffers at least `288` bytes before any flash wr...
`invariant · kind: semantic · anchors: scripts/inject_version.py, .pio/ota_project_ver.cmake, CMakeLists.txt, include/BUILD_VERSION.h, lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-91ff4b45] **Abort Scrub Hygiene:** When an upload fails, is rejected, or hits the 30 s chunk-stall timeout, `abortAndScrubInactiveSlot_()` calls `Update.abort()` and erases sector 0 (first 4 KB) of the inactive OTA slot.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9709cd7d] **Non-regressing security version:** When `targetSecureVersion > 0`, requires `targetSecureVersion >= getStoredSecurityVersion()`. When `targetSecureVersion == 0` (the default with `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` unset) and `storedSecurityVersion > 0`, requires recorded `"ota_rollback"/"sec_ver" >= getStoredSecurityVersion()`.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-c85bb523] **Valid target image:** Inactive OTA partition exists, has a valid `esp_app_desc_t` magic word, starts with `0xE9` (`ESP_IMAGE_HEADER_MAGIC`), and passes `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, ...)`.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ded6db82] **Project match:** Target `esp_app_desc_t.project_name` matches the running app and recorded `"proj"` (when non-empty).
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ede4fa1e] **Clear on Manual Rollback:** After a manual rollback succeeds (`esp_ota_set_boot_partition()` returns `ESP_OK`), the `"ota_rollback"` namespace is cleared so subsequent rollback calls return HTTP `409` instead of ping-ponging back to the reverted image.
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Ruled out, failure signatures and gotchas

### [docseed-0a5636a3] **Streaming SHA-256 check:** When the signed manifest asset provides `sha256`, `OTADownloadEngine::setExpectedSha256()` computes a streaming SHA-256 digest over the downloaded binary and validates it via `OTADownloadEngine::compareSha256Hex()` before `Update.end()`, rejecting mismatches or malformed hex with `OTAError::Sha256Mismatch` (`-18`).
`failure-signature · kind: procedural · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-a4936cde] **Expected size check:** When the signed manifest asset provides `size`, `OTADownloadEngine::setExpectedSize()` rejects mismatched `Content-Length` pre-flash and mismatched total bytes post-download with `OTAError::SizeMismatch` (`-17`).
`failure-signature · kind: procedural · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-8e9943ee] **Warning:** Incrementing `SECURITY_VERSION` is a **one-way operation**. Once devices update past this barrier, manual rollback cannot revert to any firmware with a lower security version — even via the web portal rollback button.
`gotcha · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp, platformio.ini · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`
