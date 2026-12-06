---
schema_version: 1
wo_id: WO-332.3
pr_id: PR-332
title: Add comprehensive unit tests, pytest suite, Playwright tests, and developer
  docs for PR-332
complexity: standard
status: COMPLETED
allowed_files:
- scripts/tests/
- test/test_unit/test_otaUpdateManager/
- test/test_unit/test_ota_fail_closed/
- test/test_unit/test_ota_download_engine/
- test/test_unit/test_ota_manifest/
- test/test_unit/test_webServer/
- test/web/tests/ota.spec.ts
- docs/developer/ota-update-system.md
- docs/developer/security.md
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
spec_hash: 1fd86bc8abe1118af9b1d38279b7b18b4fd748638e64221f6b517e423816bd49
completion:
  status: COMPLETED
  attempt_num: 3
  receipt_id: rcpt_0aa457490a7e
  commit_sha: a68f68ff01e83bf7e418bee76756d728d8c61a51
  files_modified:
  - docs/developer/ota-update-system.md
  - docs/developer/security.md
  - scripts/tests/test_inject_version.py
  - test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
  - test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
  - test/test_unit/test_ota_fail_closed/test_ota_fail_closed.cpp
  - test/test_unit/test_ota_manifest/test_ota_manifest.cpp
  - test/test_unit/test_webServer/application_impl.cpp
  - test/test_unit/test_webServer/test_webServer.cpp
  - test/web/tests/ota.spec.ts
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py &&
    python3 scripts/run_web_tests.py: [web-tests] All web tests passed (100 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-332.3 — Add comprehensive unit tests, pytest suite, Playwright tests, and developer docs for PR-332

## 1. Role & Objective

You are executing `WO-332.3` on branch `feat/pr-332-ota-core-safety` for `PR-332` (`prog-ota-stabilisation`), stacked after `WO-332.2`. Your objective is to add comprehensive native GoogleTest unit tests, pytest coverage for `scripts/inject_version.py`, Playwright E2E coverage in `test/web/tests/ota.spec.ts`, and synchronize `docs/developer/ota-update-system.md` and `docs/developer/security.md`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files/directories listed in `allowed_files` frontmatter above, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** Never touch `docs/design_specification.md`, `README.md`, `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Tooling & Git Discipline:**
  - Read every file inside `.agents/rules/` in filename order before making edits.
  - NEVER use `*` or `**` globs in `run_command`.
  - NEVER mention protected filenames in `run_command`.
  - NEVER run raw `pio`, `platformio`, or `esptool` CLI in `run_command`. Use `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`) for all PlatformIO builds and unit tests.
  - NEVER run branch/remote/PR git commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr`, `gh issue`).
  - Obey Newlib-nano (`%u` + `static_cast<unsigned>(...)`, never `%zu`/`%llu`/`PRI*64`), GRAVE-05, and Apache-2.0 file headers on new files.

## 3. Line-Item Instructions

### 3.1 `test/test_unit/test_webServer/test_webServer.cpp`
Add unit tests covering:
- `WebServerManager::begin()` sets `maxUploadSize` dynamically from `ESP.getFreeSketchSpace()` (e.g. `freeSketch + 4096`, capped at 4 MiB).
- Contributor `getUploadPath()` (`/api/ota/upload`) and `getMaxUploadSize()` defaults (`nullptr` / `0`), and `OTAUpdateManager` overriding `getUploadPath()` == `"/api/ota/upload"`.
- Global middleware / `s_bodyLimits` vs `s_uploadLimits` behavior (verify `/api/ota/upload` exemption while `/api/ota`, `/api/ota/check`, `/api/ota/rollback`, `/api/ota/upload/sig` retain the 4096 B cap — invoke middleware or test helper cleanly using `PsychicHttp` stubs).

### 3.2 `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp`
Add unit tests covering:
- **Manual upload `_uploadAborted` reset & retry:** Simulate failed upload (e.g. invalid magic byte `0x00` at `index == 0`), verify `_state == OTAState::Error` and `finaliseSignedUpload` returns `400`; then start a second upload with valid `0xE9` header at `index == 0` and verify it succeeds (NOT permanently bricked) and clears `_uploadSigLen`.
- **Manual upload stale signature clearing:** Verify `_uploadSigLen` is cleared to `0` after completion and after abort/error.
- **Manual upload concurrency rejection:** Put `OTAUpdateManager` into `OTAState::Downloading` (pull-OTA in progress), invoke manual upload, verify `finaliseSignedUpload` returns `409` without mutating active OTA state or `Update`.
- **Manual upload lifecycle events & pre-reboot hook:** Verify `ota.progress` EventBus events fire on upload start/chunks/completion (or failure), `ConfigManifest::snapshotActiveToPrevious()` runs, and `_preRebootHook` executes on success.
- **`setChannel()` allowlist:** Verify `"stable"`, `"beta"`, `"rc"`, `"dev"` succeed (200) and invalid channels (`"nightly"`, `""`, `"../evil"`) return `400` without mutating `_channel`.
- **`SECURITY_VERSION` anti-rollback:** Using `Preferences` stub (`sec_ver`), verify `checkSecurityVersion()` returns `false` and refuses to bless when `SECURITY_VERSION < stored`, and succeeds when `>= stored`.
- **`rollbackFirmware()` validation:** Verify `rollbackFirmware()` returns `false` when no valid bootable partition exists (e.g. invalid `magic_word` or `nullptr`), and returns `true` + invokes `_preRebootHook` when a valid bootable partition is present.
- **`ota_signature` precondition:** Verify `"ota_signature"` reports `met == false` and `Cause::NotConfigured` when `otaPublicKey == nullptr` (without `OTA_ALLOW_UNSIGNED`), and `Cause::Met` when `otaPublicKey != nullptr`.
- **`GET /api/ota` & `status` `release_notes_url`:** Verify `release_notes_url` is omitted when `FrameworkConfig::otaReleaseNotesUrl == nullptr` and present when configured.

### 3.3 `test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp`, `test/test_unit/test_ota_fail_closed/test_ota_fail_closed.cpp`, & `test/test_unit/test_ota_manifest/test_ota_manifest.cpp`
1. In `test_ota_download_engine.cpp` & `test_ota_fail_closed.cpp`:
   - Cover `OTAError::SizeMismatch` (`-17`) and `OTAError::Sha256Mismatch` (`-18`) in `otaErrorToString()` tests.
   - Test `setExpectedSize()` and `setExpectedSha256()`.
   - Test `isTimeoutElapsed()` across `UINT32_MAX` `millis()` rollover boundary (e.g., `startMs = 0xFFFFFF00u`, `nowMs = 0x00000100u` -> elapsed `512 ms`, NOT expired for `8000 ms`, expired for `256 ms`).
   - Test `validateAppDescVersion()` with `< 288 B` buffer (fail closed, NOT skipped!), invalid `ESP_APP_DESC_MAGIC_WORD` (fail closed), matching version (`0.1.0` / `v0.1.0`), and mismatched version (`BinaryVersionMismatch`).
   - Test `compareSha256Hex()` (matching lowercase/uppercase, mismatch, invalid/short hex).
2. In `test_ota_manifest.cpp`:
   - Verify `sizeof(OTAManifest)` and `std::unique_ptr<OTAManifest>` heap parse + compact `ResolvedOtaAsset`-style extraction, plus `rc` channel parsing.

### 3.4 `scripts/tests/test_inject_version.py`
Create a pytest suite with Apache-2.0 header covering:
- `_parse_tag()` for `v1.2.3` (channel 3), `v1.2.3-rc.1` (channel 2), `v1.2.3-beta.2` (channel 1), `v1.2.3-dev.4` (channel 0), and invalid tags.
- `inject_version()` fallback channel is `3` (NOT `15`) when no git tags exist.
- `write_cmake_project_ver()` creates `<dir>/.pio/ota_project_ver.cmake` with `set(PROJECT_VER "<version>")` and skips rewriting when unchanged (idempotency / mtime check).

### 3.5 `test/web/tests/ota.spec.ts`
Update and expand Playwright E2E tests in `test/web/tests/ota.spec.ts` (note: remember `ota.js` no longer renders a hardcoded `cblabs-org` release notes URL when unconfigured!):
- Update `'firmware info card renders version...'`:
  - When `release_notes_url` is omitted/null -> renders `v1.0.0-test` as plain text with ZERO `<a>` release notes links (`locator('a[href*="releases"]').count() === 0`).
  - When `release_notes_url` IS configured (test via `/api/ota` AND via `/api/system`) -> renders `<a href="https://example.com/releases/v1.0.0-test" target="_blank" rel="noopener noreferrer">`.
  - Verify `sys.ota_running_partition` takes precedence over `sys.partition` (e.g. `ota_running_partition: 'app1'`, `partition: 'app0'` displays `app1`), and falls back to `sys.partition` when `ota_running_partition` is absent.
- Test `<option value="rc">` exists in `#ota-channel` and selecting `'rc'` posts `{ action: 'setChannel', channel: 'rc' }`.
- Test DRAM headroom warning:
  - When `sys.heap_max_alloc` is below `ota.ota_stack_bytes` (e.g. `12000 < 16384`), `#ota-low-memory-warning` is visible, displays largest free DRAM block, and does NOT claim `"PSRAM fallback enabled"`.
  - When `sys.heap_max_alloc >= ota.ota_stack_bytes` (even if `dram_free_bytes` differs), warning stays hidden.
- Test HTML escaping of `ota.lastError`: mock `lastError: '<img id="xss-probe" src=x onerror="window.__xss=1">'` and assert `#xss-probe` count is `0`, `window.__xss` is `undefined`, and literal text is rendered inside `#ota-firmware-info`.

### 3.6 Developer Documentation (`docs/developer/ota-update-system.md` & `docs/developer/security.md`)
1. `docs/developer/ota-update-system.md`:
   - Document `rc` channel in channel tables and examples.
   - Document `FrameworkConfig::otaReleaseNotesUrl` in §15 and `release_notes_url` in `GET /api/ota` & `POST /api/ota` `status` (§12).
   - Document `SizeMismatch` (`-17`) and `Sha256Mismatch` (`-18`) in §16 Error Code Reference.
   - Document `PROJECT_VER` propagation via `.pio/ota_project_ver.cmake` and `SECURITY_VERSION` anti-rollback enforcement (pre-flash manifest check + `checkSecurityVersion()` fail-closed rollback).
2. `docs/developer/security.md`:
   - Update `include/publicKey.hpp` generation snippet (`scripts/generate_keys.sh` / `const unsigned char public_key_pem[]` with trailing `0x00` null terminator in `.rodata`) and document anti-rollback / fail-closed `ota_signature` precondition.
   - Ensure `python3 scripts/doc_lint.py` and `python3 scripts/check_doc_cpp_samples.py` pass with zero errors!

## 4. Verification, Cryptographic Receipt & Completion Report

1. Run `pio_test(environment="native", projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation")` on `test_webServer`, `test_otaUpdateManager`, `test_ota_fail_closed`, `test_ota_download_engine`, `test_ota_manifest`, `test_application`.
2. Run `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py` and confirm exit `0`.
3. Clean any `.memory/` drift, write `## Completion Report`, and run `/Users/mcneillm/.gemini/config/plugins/pa-daemon/bin/pa wo verify WO-332.3`.
4. Report commit SHA, receipt ID, modified files, and all test counts back to the Principal Architect via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->
