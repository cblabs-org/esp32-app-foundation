---
schema_version: 1
wo_id: WO-335.3
pr_id: PR-335
title: Sync OTA, security, performance developer docs and CHANGELOG.md [Unreleased]
complexity: standard
status: COMPLETED
allowed_files:
- docs/developer/ota-update-system.md
- docs/developer/security.md
- docs/developer/performance-guide.md
- CHANGELOG.md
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
spec_hash: 635ce8f7014544b384265dd48780ae0c6cca9c1cd454e22129148a5fb281cf58
completion:
  status: COMPLETED
  attempt_num: 2
  receipt_id: rcpt_1d4a0217cfa9
  commit_sha: 10f18645c8eddfde10f25425d7448a6231f76202
  files_modified:
  - CHANGELOG.md
  - docs/developer/ota-update-system.md
  - docs/developer/performance-guide.md
  - docs/developer/security.md
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py: [web-tests] All web tests passed (103 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-335.3 — Sync OTA, security, performance developer docs and CHANGELOG.md [Unreleased]

## 1. Role & Objective

You are executing `WO-335.3` on branch `feat/pr-335-ota-release-tooling` for `PR-335` (`prog-ota-stabilisation`). Your objective is to synchronize `docs/developer/ota-update-system.md`, `docs/developer/security.md`, `docs/developer/performance-guide.md`, and `CHANGELOG.md` (`## [Unreleased]`) so every feature, fix, CLI flag, API, and invariant delivered across `PR-332`–`PR-335` is documented accurately, stale references (e.g. `GithubClient`, `setInsecure()` OTA claims, `%zu` in doc snippets) are fixed, and `doc_lint.py` + `check_doc_cpp_samples.py` pass with 0 errors.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `docs/developer/ota-update-system.md`, `docs/developer/security.md`, `docs/developer/performance-guide.md`, and `CHANGELOG.md`, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `README.md`, `docs/design_specification.md`, source files, or any file outside `allowed_files`.
- **Accuracy:** Verify every symbol name, REST route, MCP tool, config field, CLI flag, and file path against the actual codebase in the workspace (`scripts/deploy_release.py`, `scripts/generate_manifest.py`, `modules/OTAUpdateManager/`, `lib/OTADownloadEngine/`, `lib/OTAManifest/`, `include/types/FrameworkConfig.hpp`, `include/interfaces/IWebContributor.hpp`, `modules/WebServer/`, `modules/MCPServer/`, `modules/DataManager/`, `modules/BLEManager/`, `hardware/*/sdkconfig.defaults`). Never invent unverified symbols or claims.
- **Doc & C++ Sample Linting:** Any C++ block in `docs/developer/*.md` MUST either compile cleanly under `scripts/check_doc_cpp_samples.py` or be explicitly annotated with `// no-compile` when illustrative, and MUST satisfy `scripts/doc_lint.py`.

## 3. Technical Specification & Checklist

### 3.1 `docs/developer/ota-update-system.md`
Inspect and update so all `PR-332`..`PR-335` deliverables are accurately and consistently documented:
1. **Deploy tooling (`§4.1`, `§11`, `§17`):**
   - Document `scripts/deploy_release.py` `--boards` flag (comma-separated, auto-detects `[platformio] default_envs` from `platformio.ini`, falls back to `esp32dev,esp32s3nano`).
   - Document `--security-version` flag (auto-extracts `-DSECURITY_VERSION=N` from `platformio.ini`, falls back to `0`) and propagation into manifest channel `securityVersion`.
   - Document `hashlib.sha256` (cross-platform macOS/Linux, no `sha256sum` dependency), manifest asset `size` (bytes) + `sha256` hex digest emission, and deterministic multi-tag HEAD / `preflight_gates()` ordering.
   - Ensure `§4.1` / `§11.2` accurately describe `deploy_release.py` (risk-floor scanning of existing manifest channels + merging the deployed channel + signing + pushing `manifest.json` / `manifest.json.sig` via `releases_dir`).
2. **Manual Upload Lifecycle & `IWebContributor` (`§12` + upload notes):**
   - Document `POST /api/ota/upload` (exempt from `getMaxPostBody()` via `IWebContributor::getUploadPath()`, capped dynamically via partition-aware `getMaxUploadSize()` to prevent HTTP 413, fail-closed `otaPublicKey` check unless `OTA_ALLOW_UNSIGNED`, `0xE9` magic validation, `OTA_PREPARING`, streaming SHA-256/RSA verification, and clean `_uploadAborted` / `OTAState::Error` reset on retry).
3. **Header & Schema Accuracy Check:**
   - Verify `OTAManifest` heap allocation (`performUpdateTask` allocates `OTAManifest` on the heap via `new (std::nothrow)` rather than the 16 KB task stack), `OTADownloadEngine` rollover-safe timeouts & 288-byte `esp_app_desc_t` header accumulation + `PROJECT_VER` CMake injection, `FrameworkConfig::otaReleaseNotesUrl`, two-step `checkForUpdate()` flow, `#226` `setDeferralCheck` + `setDefaultAutoCheck`/`setDefaultCheckOnBoot` + scheduled-check `Error` recovery, `#227` ring buffers & throttling, and `#230` `OTA_PREPARING` are all consistent with zero contradictions across sections.

### 3.2 `docs/developer/security.md`
1. **Remove stale `GithubClient` reference (`§7` line 264):** Replace the outdated "`GithubClient` uses explicit CA pinning via `setCACert()`" sentence with the actual transport reality (`FrameworkSecureClient` + pinned roots in `lib/OTACerts/OTACerts.h` for OTA manifests/signatures, ESP-IDF root CA bundle for firmware downloads and `DataManager`/`IDataSource` external HTTPS calls).
2. **Sync `PR-332`..`PR-335` security enhancements (`§8`):**
   - Mention `IWebContributor::getUploadPath()` / `getMaxUploadSize()` partition-aware upload sizing alongside fail-closed `POST /api/ota/upload` verification and retry reset.
   - Mention Gate 3 (`PROJECT_VER` CMake injection + 288-byte `esp_app_desc_t.version` check) plus manifest `size` (`SizeMismatch`) and streaming SHA-256 (`Sha256Mismatch`) checks in `OTADownloadEngine`.
   - Mention `deploy_release.py --security-version` (auto-extracted from `-DSECURITY_VERSION=N` in `platformio.ini`) in the anti-rollback / release workflow.

### 3.3 `docs/developer/performance-guide.md`
1. **Fix stale `GithubClient` / `setInsecure()` claim (`§4` line 261):** Replace `(`GithubClient` pins its CA; OTA uses `setInsecure()` with payload verification)` with accurate current behavior (OTA manifest/signature fetches pin roots in `lib/OTACerts/OTACerts.h`, firmware downloads and `DataManager` fetches use the ESP-IDF root CA bundle via `FrameworkSecureClient`; `DEFAULT_NONE` remains the default when apps don't need the full Mozilla bundle globally, or note `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE` usage).
2. **Newlib-nano snippet hygiene (`§3` line 125 & `§9` line 546):** Update `%zu` in `logHeapStatus` (`performance-guide.md:125`) to `%u` + `static_cast<unsigned>(...)` so developers copying doc snippets follow the Newlib-nano `CONFIG_NEWLIB_NANO_FORMAT=y` contract! (Also check `%lld` or any other non-Newlib-nano format specifiers in `performance-guide.md`.)
3. **Verify `#320` & `#321` sections (`§5`, `§6`, `§7`):** Confirm all symbol names, config keys, and stack sizes match the committed code.

### 3.4 `CHANGELOG.md`
Populate `## [Unreleased]` with clean Keep-a-Changelog subsections (`Added`, `Changed`, `Fixed`, `Performance`, `Security`) summarizing all deliverables from `PR-332`, `PR-333`, `PR-334`, and `PR-335`:
- **`PR-332`:** Manual upload HTTP 413 fix (`IWebContributor::getUploadPath()` / `getMaxUploadSize()`), full manual upload lifecycle & retry reset, `OTAManifest` heap allocation in `performUpdateTask`, `include/publicKey.hpp` null-terminated `.rodata`, CMake `PROJECT_VER` injection (`esp_app_desc_t.version`), `#104` `_lastCheckedChannel` persistence + allowlist + `rc` channel, `downloadRawFile_()` HTTP/1.0 & partial-read fixes, `OTADownloadEngine` uint32 rollover + 288 B header accumulation + asset `size`/`sha256` verification, `SECURITY_VERSION` anti-rollback enforcement, `rollbackFirmware()` validation, `ota_signature` precondition fix, `FrameworkConfig::otaReleaseNotesUrl`, and `ota.js` UI fixes.
- **`PR-333`:** `#227` EventBus publisher ring buffers & `ota.progress` throttling + `DataManager` payload race fix + `BLEManager` `// FALLBACK(#227)` removal, cross-task atomic/mutex synchronization in `OTAUpdateManager` and `ConfigManifest`, non-flashing `checkForUpdate()` + two-step Check → Confirm → Install flow in portal & MCP (`ota_check_now`, `POST /api/ota/check`), `#226` Part 2 runtime deferral veto (`setDeferralCheck`), boot-default setters (`setDefaultAutoCheck`, `setDefaultCheckOnBoot`), and scheduled-check `Error` recovery.
- **`PR-334`:** `#320` PROGMEM pre-serialized `const char*` MCP tool schemas + streaming `tools/list` + Serial input overflow error (`-32600`), `#321` ESP32-S3 PSRAM offload (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`) keeping NimBLE & flash-writing stacks in internal DRAM + `Application::_reportHeap()` DRAM/PSRAM telemetry, and `#230` `ApplicationEvents::OTA_PREPARING` coordinator (`DataManager` fetch pause & idle TLS release; `BLEManager` `Pause` vs `FullTeardown` with `esp_bt_mem_release` + safe recovery reboot).
- **`PR-335`:** Consumer-ready `scripts/deploy_release.py` & `scripts/generate_manifest.py` (`--boards` with `platformio.ini` `default_envs` auto-detection, `--security-version` with `-DSECURITY_VERSION=N` auto-extraction, cross-platform `hashlib.sha256` + asset `size`/`sha256` emission, fixed `preflight_gates`/`ensure_tag_on_head` ordering, deterministic multi-tag HEAD resolution), expanded `test_deploy_release.py`, aligned `test/test_hardware/test_ota/test_ota.cpp`, and developer documentation sync.

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` — must exit 0 with 0 errors and 0 failed C++ sample blocks.
2. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, and run `pa wo verify WO-335.3`.

---

## Completion Report

### Summary of Changes
Synchronized the OTA, security, and performance developer documentation and `CHANGELOG.md` (`## [Unreleased]`) across `PR-332`–`PR-335`, verified directly against the committed implementation:

1. **[docs/developer/ota-update-system.md](../../../../docs/developer/ota-update-system.md):**
   - Updated §1, §4.1, §4.2, §7.2, §8.1, §11.1–§11.2, and §17 to reflect the git-managed `manifest.json` workflow (`raw.githubusercontent.com/<owner>/<repo>/main/manifest.json` + `--releases-dir`), `.github/workflows/ci.yml`, `scripts/deploy_release.py` `--boards` (`[platformio] default_envs` auto-detection, fallback `esp32dev,esp32s3nano`), `--security-version` (`-DSECURITY_VERSION=N` auto-extraction, fallback `0`), Python `hashlib.sha256` (no `sha256sum`), asset `size`/`sha256` emission, `preflight_gates()` / `ensure_tag_on_head()` ordering, and deterministic multi-tag `HEAD` resolution (`git tag --points-at HEAD`).
   - Updated §3.2 to document `OTAManifest` heap allocation (`std::unique_ptr<OTAManifest>(new (std::nothrow) OTAManifest{})`) inside `performUpdateTask()`, `FrameworkSecureClient` (`OTA_CA_BUNDLE` + `useDefaultCertBundle()`), 288-byte `esp_app_desc_t.version` + `PROJECT_VER` Gate 3 validation, `isTimeoutElapsed()` rollover-safe timeouts, and `SizeMismatch` / `Sha256Mismatch` checks; removed stale `GithubClient` / `manifest-latest` references from active flow descriptions.
   - Added `POST /api/ota/upload` and **Manual Signed Upload** in §12 documenting `IWebContributor::getUploadPath()` / `getMaxUploadSize()` partition-aware dynamic sizing (`min(ESP.getFreeSketchSpace() + 4096, 4 MiB)`), fail-closed `otaPublicKey` check unless `OTA_ALLOW_UNSIGNED`, `0xE9` magic validation, `DeepStackExecutor::awaitAllIdle()` + `OTA_PREPARING`, streaming SHA-256/RSA verification, and clean `_uploadAborted` / `OTAState::Error` reset on retry (`index == 0`).

2. **[docs/developer/security.md](../../../../docs/developer/security.md):**
   - Replaced the stale `GithubClient` reference in §7 with `FrameworkSecureClient` (`setCACert(OTA_CA_BUNDLE)` for OTA manifests/signatures with `useDefaultCertBundle()` fallback, and `FrameworkSecureClient::useDefaultCertBundle()` for OTA firmware downloads and `DataManager` / `IDataSource` external HTTPS calls).
   - Documented Gate 3 (`scripts/inject_version.py` `.pio/ota_project_ver.cmake` `PROJECT_VER` injection + 288-byte `esp_app_desc_t.version` check) plus manifest `size` (`SizeMismatch`) and streaming SHA-256 (`Sha256Mismatch`) verification in `OTADownloadEngine`.
   - Documented `deploy_release.py --security-version` propagation in Anti-Rollback Protection and `IWebContributor::getUploadPath()` / `getMaxUploadSize()` + clean retry reset in Upload Security.

3. **[docs/developer/performance-guide.md](../../../../docs/developer/performance-guide.md):**
   - Replaced the stale §4 line 261 claim (`GithubClient` + `setInsecure()`) and updated §4 table row `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_NONE=y` to match `OTA_CA_BUNDLE` + `FrameworkSecureClient::useDefaultCertBundle()`.
   - Fixed Newlib-nano format specifiers in §3 (`logHeapStatus()`: `%zu` → `%u` + `static_cast<unsigned>(...)`) and §9 (`%lld` → `%u` + `static_cast<unsigned>(elapsed)`).
   - Verified `#320` (`MCPToolRegistry` / `MCPServer`) and `#321` (`sdkconfig.defaults` PSRAM offload + `Application::_reportHeap()` + `DEFAULT_WORKER_STACK_SIZE` / `BOARD_HTTP_STACK_SIZE` / `OTA_TASK_STACK_BYTES`) symbols and values against the codebase.

4. **[CHANGELOG.md](../../../../CHANGELOG.md):**
   - Populated `## [Unreleased]` with Keep-a-Changelog subsections (`Added`, `Changed`, `Fixed`, `Performance`, `Security`) covering all deliverables across `PR-332`, `PR-333`, `PR-334`, and `PR-335`.

### Modified Files
- `docs/developer/ota-update-system.md`
- `docs/developer/security.md`
- `docs/developer/performance-guide.md`
- `CHANGELOG.md`

### Verification Results
- `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`: exited `0` (`check_newlib_printf`: 0 violations; `pytest`: 220 passed; `doc_lint`: 0 errors; `check_doc_cpp_samples`: 36 files, 51 contracts passed, 42 samples passed, 131 skipped, 0 failed; `run_web_tests`: 103 passed).
- `python3 scripts/check_doc_cpp_samples.py --verbose docs/developer/ota-update-system.md docs/developer/security.md docs/developer/performance-guide.md`: exited `0` (23 blocks scanned: 5 contracts passed, 2 samples passed, 16 skipped, 0 failed).

### Decisions Made (`decisions_made`)
- Updated `docs/developer/ota-update-system.md` manifest URL examples from the superseded `manifest-latest` release tag to the git-managed `raw.githubusercontent.com/<owner>/<repo>/main/manifest.json` URL emitted by `scripts/deploy_release.py` so every section matches the actual release script behavior.
- Fixed `%lld` in `docs/developer/performance-guide.md` §9 alongside `%zu` in §3 (`logHeapStatus()`) so all C++ profiling snippets follow Newlib-nano `CONFIG_NEWLIB_NANO_FORMAT=y`.

### Dead Ends (`dead_ends`)
- None.
