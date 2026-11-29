---
schema_version: 1
charter:
  pr_id: PR-335
  programme_id: prog-ota-stabilisation
  slug: pr-335-ota-release-tooling
  title: 'feat(release,ota): consumer-ready deploy_release.py, hardware OTA test suite,
    and documentation sync'
  branch: feat/pr-335-ota-release-tooling
  base_branch: feat/pr-334-ota-memory-headroom
  depends_on:
  - PR-334
  allowed_modules:
  - scripts/deploy_release.py
  - scripts/generate_manifest.py
  - scripts/tests/
  - test/test_hardware/test_ota/
  - docs/developer/ota-update-system.md
  - docs/developer/security.md
  - docs/developer/performance-guide.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: e45089d03c0cf4117fca9105f4a709c99032ef6cce2c7df8eb46f37ae8e474e6
status: GRADUATED
approved_at: '2026-11-29T02:31:24.354776Z'
github_pr: null
work_orders:
- id: WO-335.1
  slug: wo1-deploy-release-consumer-ready
  title: Consumer-ready deploy_release.py, generate_manifest.py, and hermetic pytest
    suite
  complexity: architect
  status: COMPLETED
  attempts: 3
  commit_sha: 9d6afd733b5b896abc7eec529e8baf17df1d1152
- id: WO-335.2
  slug: wo2-hardware-ota-test-suite
  title: Align hardware OTA test suite and validate on esp32s3nano
  complexity: standard
  status: COMPLETED
  attempts: 3
  commit_sha: 971076cc9e1fec87b29bc9418d2168bbb7ab8288
- id: WO-335.3
  slug: wo3-docs-and-changelog-sync
  title: Sync OTA, security, performance developer docs and CHANGELOG.md [Unreleased]
  complexity: standard
  status: COMPLETED
  attempts: 2
  commit_sha: 10f18645c8eddfde10f25425d7448a6231f76202
---

# PR-335 — feat(release,ota): consumer-ready deploy_release.py, hardware OTA test suite, and documentation sync

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Complete consumer-ready release tooling (`#103` prerequisites), hardware OTA test coverage, and developer documentation alignment:
1. **Consumer-Ready `scripts/deploy_release.py` & `scripts/generate_manifest.py`:**
   - Add `--boards` CLI flag (auto-detecting `[platformio] default_envs` from `platformio.ini`, falling back to `esp32dev,esp32s3nano`) so consumers like Echenon (`ex3-waveshare-nano`) run `deploy_release.py` without code edits.
   - Add `--security-version` CLI flag (auto-extracting `-DSECURITY_VERSION=N` from `platformio.ini`, falling back to `0`) and propagate `security_version` into manifest channel metadata.
   - Replace external `sha256sum` dependency with Python `hashlib.sha256` and emit `size` (bytes) and `sha256` hex digest on every manifest board asset.
   - Fix `preflight_gates()` vs `ensure_tag_on_head()` ordering and multi-tag HEAD resolution (`git tag --points-at HEAD` sorted deterministically).
2. **Release Script Tests & Hardware OTA Test Suite:**
   - Expand `scripts/tests/test_deploy_release.py` covering `--boards`, `platformio.ini` `default_envs` auto-detection, `--security-version` auto-extraction, `hashlib.sha256` + `size` manifest fields, multi-tag HEAD handling, and preflight ordering (ephemeral temp keys in pytest only).
   - Update `test/test_hardware/test_ota/test_ota.cpp` for stabilized OTA contracts (`OTADownloadEngine`, `PROJECT_VER`, security version checks, manual upload reset behavior).
3. **Documentation & Changelog Sync:**
   - Update `docs/developer/ota-update-system.md`, `docs/developer/security.md`, `docs/developer/performance-guide.md`, and `CHANGELOG.md` (`[Unreleased]`) to reflect all APIs, `FrameworkConfig::otaReleaseNotesUrl`, two-step check, `#226` deferral veto + defaults, `#227` ring buffers, `#230` `OTA_PREPARING` / teardown, `#320` PROGMEM schemas, `#321` S3 PSRAM config, `PROJECT_VER` CMake injection, and `deploy_release.py` flags.
   - Ensure `doc_lint.py` and `check_doc_cpp_samples.py` pass with zero errors.

### Non-Goals
- Do NOT execute `deploy_release.py` against any live releases repository or prompt for production signing passphrases (human action after bench review).
- Do NOT modify `README.md`, `docs/design_specification.md`, or PR `#292` files.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Python CLI Safety:** All updates to `scripts/deploy_release.py` must be clean cross-platform Python (macOS/Linux, no GNU-only external tools like `sha256sum`) and preserve fail-closed signature/tag/floor validation.
- **Hardware Verification:** If `/dev/cu.usbmodem101` is attached (`esp32s3nano`), execute final end-to-end bench verification on the stacked tip (`PR-335`), capturing fresh evidence (boot version match, DRAM/PSRAM telemetry, signed upload rejection/recovery, and rollback check if two OTA partitions are populated) without pushing tags or modifying `main`.
- **Verification Floor:** `check_newlib_printf.py`, `pytest scripts/tests/`, `doc_lint.py`, `check_doc_cpp_samples.py`, and `run_web_tests.py` must all pass.

## 3. Implementation Plan & Work Order Breakdown

PR-335 is decomposed into 3 sequential, single-writer Work Orders:

1. **`WO-335.1` (`wo1-deploy-release-consumer-ready`, complexity: `architect`):**
   - Make `scripts/deploy_release.py` and `scripts/generate_manifest.py` consumer-ready: add `--boards` (auto-detecting `[platformio] default_envs` from `platformio.ini`, fallback `esp32dev,esp32s3nano`), add `--security-version` (auto-extracting `-DSECURITY_VERSION=N` from `platformio.ini`, fallback `0`, propagated into manifest channel `securityVersion`), replace external `sha256sum` with Python `hashlib.sha256` and emit asset `size` + `sha256`, fix `preflight_gates()` vs `ensure_tag_on_head()` ordering and deterministic multi-tag HEAD resolution (`git tag --points-at HEAD`), and expand `scripts/tests/test_deploy_release.py` with hermetic pytest coverage.
2. **`WO-335.2` (`wo2-hardware-ota-test-suite`, complexity: `standard`):**
   - Align `test/test_hardware/test_ota/test_ota.cpp` with stabilized OTA contracts (`OTADownloadEngine`, `PROJECT_VER`, `SECURITY_VERSION`, `OTAManifest` heap allocation + `size`/`sha256`/`rc`, real hardware `MbedTLSSignatureVerifier`, OTA partition availability, and DRAM/PSRAM headroom), build & run via `pio_test` on `/dev/cu.usbmodem101` (`esp32s3nano`) and verify `native` OTA tests + `verification_command`.
3. **`WO-335.3` (`wo3-docs-and-changelog-sync`, complexity: `standard`):**
   - Sync `docs/developer/ota-update-system.md`, `docs/developer/security.md`, `docs/developer/performance-guide.md`, and `CHANGELOG.md` (`[Unreleased]`) across `PR-332`–`PR-335`, fixing stale `GithubClient`/`setInsecure()`/`%zu` doc snippets and ensuring `doc_lint.py` + `check_doc_cpp_samples.py` pass with 0 errors.

## 4. Outcome & Session Log

<!-- pa:graduation-summary start -->
### Graduation Summary (`PR-335` / `pr-335-ota-release-tooling` — `GRADUATED`)

- **Completed Date:** 2026-11-29
- **Graduation Mode:** `builtin`
- **Latest Audit:** Round 1 — `APPROVED` (`7e0edb219d7c`)

| WO-ID | Status | Attempts | Commit SHA |
|---|---|---|---|
| WO-335.1 | COMPLETED | 3 | `9d6afd733b5b` |
| WO-335.2 | COMPLETED | 3 | `971076cc9e1f` |
| WO-335.3 | COMPLETED | 2 | `10f18645c8ed` |
<!-- pa:graduation-summary end -->
