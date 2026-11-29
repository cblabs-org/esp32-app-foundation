---
schema_version: 1
wo_id: WO-335.2
pr_id: PR-335
title: Align hardware OTA test suite and validate on esp32s3nano
complexity: standard
status: PENDING
allowed_files:
- test/test_hardware/test_ota/test_ota.cpp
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
spec_hash: c3115d6cb6e0d6504b7cf4bd366cc74c91893a13388010eac35336e84ffd34fd
completion: null
---

# WO-335.2 — Align hardware OTA test suite and validate on esp32s3nano

## 1. Role & Objective

You are executing `WO-335.2` on branch `feat/pr-335-ota-release-tooling` for `PR-335` (`prog-ota-stabilisation`). Your objective is to update `test/test_hardware/test_ota/test_ota.cpp` so it aligns with the stabilized OTA contracts delivered in `PR-332`–`PR-334` (`OTADownloadEngine`, `PROJECT_VER`, `SECURITY_VERSION`, asset `size` + `sha256`, `OTAManifest` heap allocation, `MbedTLSSignatureVerifier`, OTA partition table readiness, and DRAM/PSRAM headroom), verify it builds cleanly, and run it via `pio_test` on `/dev/cu.usbmodem101` (`esp32s3nano`) as well as running `pio_test` on `native`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `test/test_hardware/test_ota/test_ota.cpp`, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch any files outside `allowed_files` (never modify `platformio.ini`, `src/`, `modules/`, `lib/`, `README.md`, `docs/design_specification.md`, or PR `#292` files).
- **PlatformIO MCP Tooling (`04-mcp-tooling.md`):** ALWAYS use `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`, `pio_devices`, `pio_serial_monitor`, `pio_task_control`) — NEVER invoke raw `pio`, `platformio`, or `esptool` CLI commands!
- **Versioning / Flash Gate (`03-versioning.md`):** Before flashing hardware via `pio_test` (`esp32s3nano`), note that `v1.0.0-beta.5` is already on `22201ca9` (or check `flash-tag-gate` behavior if `HEAD` has untagged commits — if `flash-tag-gate` requires a tag or `noUpload`, report clearly to PA; do NOT push tags to any remote).
- **Gitleaks / Security:** NEVER embed any PEM private key block (`-----BEGIN ... PRIVATE KEY-----`) in `test_ota.cpp`! For `MbedTLSSignatureVerifier` verification tests on hardware, embed ONLY a test-only RSA-2048 **PUBLIC** key PEM and precomputed test signature bytes (or test fail-closed behavior with `nullptr`/malformed inputs + public key verification).
- **Newlib-Nano & Headers:** Follow CB Labs Apache-2.0 file header conventions, and obey Newlib-nano (`%u` + `static_cast<unsigned>`, never `%zu`/`%llu`/`PRI*64`). Note that `esp32s3nano` in `platformio.ini` does NOT define `-D WITH_OTA` by default, so any `OTAUpdateManager`-specific test MUST be guarded with `#ifdef WITH_OTA`, while `OTADownloadEngine`, `OTAManifest`, `MbedTLSSignatureVerifier`, `esp_ota_ops.h`, `esp_app_desc.h`, `PROJECT_VER`, `BUILD_VERSION`, and `SECURITY_VERSION` are compiled unconditionally.

## 3. Technical Specification & Checklist

### 3.1 Update `test/test_hardware/test_ota/test_ota.cpp`
Replace the obsolete `localManager.beginUpdate(1024, ...)` placeholder test with a clean Unity hardware test suite covering the stabilized OTA contracts:
1. **`test_ota_project_ver_matches_build_version`:**
   - Call `esp_app_get_description()` (`<esp_app_desc.h>` / `<esp_ota_ops.h>`).
   - Assert `desc != nullptr`, `desc->magic_word == ESP_APP_DESC_MAGIC_WORD`.
   - When `BUILD_VERSION` is defined, assert `strcmp(desc->version, BUILD_VERSION) == 0` (verifies `inject_version.py` + `CMakeLists.txt` `PROJECT_VER` propagation on live ESP32 hardware).
   - Assert `SECURITY_VERSION >= 1`.
2. **`test_ota_partitions_available`:**
   - Assert `esp_ota_get_running_partition() != nullptr` and `esp_ota_get_next_update_partition(nullptr) != nullptr` (and that the running and next-update partitions are distinct valid OTA app slots).
3. **`test_ota_download_engine_contracts`:**
   - Construct an `OTADownloadEngine` instance:
     - Verify `getLastError() == OTAError::None` and default user-agent `strcmp(engine.getUserAgent(), "ESP32-http-Update") == 0`.
     - Verify `setDeviceIdentity("test-device", BUILD_VERSION)` formats User-Agent cleanly.
     - Verify `setExpectedSize(...)`, `setExpectedSha256(...)`, `setExpectedVersion(...)` do not crash.
     - Verify `OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 512u) == true` and `isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 513u) == false` (uint32 rollover contract).
     - Verify `OTADownloadEngine::compareSha256Hex(...)` (valid lower/upper hex passes; malformed/wrong hex fails closed).
     - Verify `OTADownloadEngine::validateAppDescVersion(...)`:
       - Short `< 288` byte buffer with `0xE9` fails closed (`OTAError::BinaryHeaderInvalid`).
       - Synthetic 288-byte header with `0xE9` + `ESP_APP_DESC_MAGIC_WORD` + matching version passes (`OTAError::None`), and mismatched version fails with `OTAError::BinaryVersionMismatch`.
4. **`test_ota_manifest_heap_allocation_and_parse`:**
   - Heap-allocate `OTAManifest` with `std::unique_ptr<OTAManifest>(new (std::nothrow) OTAManifest{})` (verifying `sizeof(OTAManifest) > 8192` is kept off the 16 KB task stack).
   - Parse a multi-channel manifest JSON containing `stable` and `rc` channels with `securityVersion`, `size`, and `sha256` fields for `BOARD_ID`.
   - Verify `findChannel(*manifest, "rc")` and `findAssetForBoard(*ch, BOARD_ID)` resolve exact `size` and `sha256`.
5. **`test_ota_mbedtls_verifier_hardware`:**
   - Instantiate `MbedTLSSignatureVerifier`.
   - Assert `begin(nullptr)` and `begin("not-a-pem")` fail closed (`false`).
   - Using an embedded test-only RSA-2048 **PUBLIC** key PEM (`const char kTestPublicKeyPem[]`), assert `begin(kTestPublicKeyPem) == true`.
   - Feed a fixed test payload via `update(...)`:
     - Verify `verify(kValidSignature, sizeof(kValidSignature)) == true` (proving real hardware mbedTLS SHA-256 + RSA PKCS#1 v1.5 verification works end-to-end on ESP32-S3!).
     - Re-initialize with `begin(kTestPublicKeyPem)`, feed a tampered payload (or pass a flipped-bit signature), and assert `verify(...) == false` (fail-closed!).
6. **`test_ota_dram_and_psram_headroom`:**
   - Query `heap_caps_get_free_size(MALLOC_CAP_INTERNAL)` and `heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)`.
   - Assert free internal DRAM > 32768 and largest free block > 16384 (confirming OTA task stack + mbedTLS headroom).
   - Under `#ifdef BOARD_HAS_PSRAM`, assert `heap_caps_get_free_size(MALLOC_CAP_SPIRAM) > 0`.
7. **`#ifdef WITH_OTA` (`test_ota_update_manager_contracts`):**
   - Guard with `#ifdef WITH_OTA`: verify `OTAUpdateManager::isValidChannel("rc") == true`, `isValidChannel("invalid") == false`, `mgr.getState() == OTAState::Idle`, `mgr.checkSecurityVersion() == true`, and `mgr.applyDefaults()`.

### 3.2 Build & Hardware / Native Execution
1. Run `pio_test` on `environment="esp32s3nano"` with `filter="test_hardware/test_ota"` (specifying `port="/dev/cu.usbmodem101"` if needed) — check whether it compiles, uploads, and passes all Unity assertions over serial!
2. Also run `pio_test` on `environment="native"` (e.g. `test_unit/test_otaUpdateManager`, `test_unit/test_ota_download_engine`, `test_unit/test_ota_fail_closed`, `test_unit/test_ota_manifest`) to confirm zero regressions.
3. Run `verification_command` and verify exit 0.

## 4. Verification & Acceptance Criteria

1. `test/test_hardware/test_ota/test_ota.cpp` compiles cleanly for `esp32s3nano` and passes all Unity hardware tests on `/dev/cu.usbmodem101`.
2. `verification_command` exits 0 (`check_newlib_printf.py`, `pytest scripts/tests/`, `doc_lint.py`, `check_doc_cpp_samples.py`, `run_web_tests.py`).
3. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, and run `pa wo verify WO-335.2`.

---

## Completion Report
<!-- Populated by Tier 3 Engineer upon completion -->
