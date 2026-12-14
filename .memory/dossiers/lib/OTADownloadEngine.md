# lib/OTADownloadEngine

## Invariants & contracts

### [docseed-535b800e] **Create download engine** — configure `OTADownloadEngine` (expected version, expected `size`, expected `sha256`, device User-Agent, progress callback, and rollover-safe 32-bit timeouts via `isTimeoutElapsed()`).
`invariant · kind: semantic · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9005ed3e] **Gate 3 (`PROJECT_VER` & `esp_app_desc_t.version`):** At build time, `scripts/inject_version.py` writes `.pio/ota_project_ver.cmake` (`set(PROJECT_VER "<version>")`), which `CMakeLists.txt` includes before `project.cmake` so ESP-IDF embeds `BUILD_VERSION` in `esp_app_desc_t.version`. During download, `OTADownloadEngine::validateAppDescVersion()` buffers at least `288` bytes before any flash wr...
`invariant · kind: semantic · anchors: scripts/inject_version.py, .pio/ota_project_ver.cmake, CMakeLists.txt, include/BUILD_VERSION.h, lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

## Ruled out, failure signatures and gotchas

### [docseed-0a5636a3] **Streaming SHA-256 check:** When the signed manifest asset provides `sha256`, `OTADownloadEngine::setExpectedSha256()` computes a streaming SHA-256 digest over the downloaded binary and validates it via `OTADownloadEngine::compareSha256Hex()` before `Update.end()`, rejecting mismatches or malformed hex with `OTAError::Sha256Mismatch` (`-18`).
`failure-signature · kind: procedural · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-a4936cde] **Expected size check:** When the signed manifest asset provides `size`, `OTADownloadEngine::setExpectedSize()` rejects mismatched `Content-Length` pre-flash and mismatched total bytes post-download with `OTAError::SizeMismatch` (`-17`).
`failure-signature · kind: procedural · anchors: lib/OTADownloadEngine/OTADownloadEngine.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`
