---
schema_version: 1
pr_id: PR-338
github_pr: null
audit_round: 1
head_sha: 2561178192e1c86de06993211247461cc7a8549a
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-338 round=1 head_sha=2561178192e1c86de06993211247461cc7a8549a verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-338 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 0 non-blocking)

- **PR:** `PR-338` (`feat/pr-338-ble-ota-hardware-tests`, base `feat/pr-337-ota-test-clock-determinism`)
- **Programme:** `prog-ota-stabilisation`
- **Round:** 1
- **Evaluated HEAD:** `2561178192e1c86de06993211247461cc7a8549a`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`



## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | Matches `PROJECT.md` Part I Charter (`charter_hash: 0c174632aca60f9d5a14475f60acfb849091660611d5da3824c666a1090b471a`): `[env:esp32s3nano_ble_ota]` added directly below `[env:esp32s3nano_ble]` in `platformio.ini` (lines 148–158) extending `env:esp32s3nano_ble` with `-D WITH_OTA` and `OTAUpdateManager`, while preserving `[env:esp32s3nano_ble]` (lines 138–146) and `[platformio] default_envs` (`esp32dev, esp32s3nano`, line 21). `test/test_hardware/test_ble_ota/test_ble_ota.cpp` implements all 4 `#ifdef WITH_OTA` hardware Unity tests plus `#else` `test_ble_pause_resume_without_ota` (`3/3` on `esp32s3nano_ble`). All Charter §2 build, size, hardware test, live flash + >35s serial monitor, native unit, verification floor, and `gitleaks` items are backed by verified logs and fresh audit checks. |
| `invariants` | PASS | Exclusion zones (`modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`), protected docs (`docs/design_specification.md`, `README.md`), and `hardware/_common/sdkconfig.ble.defaults` are untouched. Production `modules/` and `lib/` are unmodified (existing tag `v1.0.0-beta.5` remains valid). Newlib-nano `%u` + `static_cast<unsigned>(...)` contract passes (`check_newlib_printf: OK (0 violations)`). GRAVE-05 static function pointer + `void* ctx` respected (`setDeferralCheck` at lines 337–345). EventBus async payload lifetime preserved via static BSS ring buffers (`g_preparingRing[8]`, `g_progressRing[24]`). Working tree is clean (`git status -u --porcelain` empty). |
| `edge_cases` | PASS | `#if defined(ESP_PLATFORM) && defined(UNIT_TEST) / #undef UNIT_TEST / #endif` at `test_ble_ota.cpp:20-22` prevents the 12-byte `EventBus` ABI mismatch between `test/` (`-DUNIT_TEST` injected by PlatformIO) and `modules/Application/Application.cpp` without modifying out-of-charter `modules/EventBus/EventBus.hpp`. BLE config is applied in RAM only (`applyConfig` at lines 508–511), avoiding NVS/LittleFS bench drift. `BOARD_HAS_PSRAM` and `BUILD_VERSION` are `#ifdef`-guarded; DRAM delta checks guard against unsigned underflow (lines 437–439); `test_ble_ota_full_teardown_reclaims_dram` runs last and omits post-teardown abort/failure events so `UNITY_END()` completes without recovery reboot (lines 462–463). Minor non-blocking observation: on `esp32s3nano_ble` (`test_hardware/test_ota`, pre-existing file untouched by PR-338), test 1 (`test_ota_project_ver_matches_build_version`) ran during the initial 2s USB CDC attach window so PlatformIO parsed `5/5` (`PASSED`) instead of `6/6`, whereas `esp32s3nano_ble_ota` printed all `7/7` and `test_ble_ota` printed `3/3` and `4/4` cleanly. |
| `test_quality` | PASS | Tests boot real `Application`, FreeRTOS `esp_event` `EventBus`, NimBLE host task + GATT/DIS + active advertising, `OTAUpdateManager`, `DataManager`, hardware `MbedTLSSignatureVerifier`, `OTAManifest`, and LittleFS on real SPI flash with zero mocks or relaxed assertions. Exercises negative crypto cases (tampered payload, flipped signature bit), invalid OTA channel, 16-event progress burst (`getDroppedEventsCount() == 0`), admin-pause protection, safe no-op `resume()` after `FullTeardown`, and >20 KB DRAM reclamation (`49548` B reclaimed on ESP32-S3 hardware). |
| `scope_hygiene` | PASS | Cumulative source diff touches only `platformio.ini` (`+12` lines) and `test/test_hardware/test_ble_ota/test_ble_ota.cpp` (`+526` lines), strictly within `charter.allowed_modules`, plus PA workspace files (`PROGRAM.md`, `PROJECT.md`, `wo1-esp32s3nano-ble-ota-env/WORKORDER.md`, `wo2-hardware-ble-ota-suite/WORKORDER.md`). |



## 2. Findings

_No blocking or non-blocking findings._



## 3. Verification Evidence

### Read-Only Audit Checks (Executed at `HEAD` `2561178192e1c86de06993211247461cc7a8549a`)
- **`git status -u --porcelain`:** exited 0 with empty output (clean working tree).
- **`git diff feat/pr-337-ota-test-clock-determinism..HEAD --stat`:** 6 files changed (`977 insertions(+)`): `platformio.ini` (`+12`), `test/test_hardware/test_ble_ota/test_ble_ota.cpp` (`+526`), and 4 PA workspace files (`PROGRAM.md`, `PROJECT.md`, `WO-338.1/WORKORDER.md`, `WO-338.2/WORKORDER.md`).
- **`python3 scripts/check_newlib_printf.py`:** `check_newlib_printf: OK (0 violations)` (exit 0).
- **`pytest scripts/tests/`:** `220 passed in 2.22s` (exit 0).
- **`python3 scripts/doc_lint.py`:** exited 0.
- **`python3 scripts/check_doc_cpp_samples.py`:** `Scanned files: 36`, `Total C++ blocks: 224`, `Contracts verified: 51 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 131 SKIPPED`, `Failed blocks: 0 FAILED` (exit 0).
- **`python3 scripts/run_web_tests.py`:** `[web-tests] All web tests passed (103 passed)` (exit 0).
- **`gitleaks detect --no-git -s test/test_hardware/test_ble_ota`:** `scanned ~21048 bytes (21.05 KB) in 24.9ms`, `no leaks found` (exit 0).
- **`git describe --tags --abbrev=0`:** `v1.0.0-beta.5`.

### Inspected PlatformIO Build, Hardware Test, Flash & Serial Logs (`.pio-mcp-workspace/logs/`)
- **Firmware Builds (`pio_build`):**
  - `esp32s3nano_ble`: `.pio-mcp-workspace/logs/build/build-2026-11-29T21-59-42-491Z-a8625001.log` — `SUCCESS` (`00:03:26.471`, `RAM: 19.7% (used 64616 bytes from 327680 bytes)`, `Flash: 40.6% (used 1703091 bytes from 4194304 bytes)`, `103` web tests passed).
  - `esp32s3nano_ble_ota` (WO1): `.pio-mcp-workspace/logs/build/build-2026-11-29T22-05-50-789Z-562b656d.log` — `SUCCESS` (`00:03:47.173`, `RAM: 21.7% (used 71264 bytes from 327680 bytes)`, `Flash: 42.6% (used 1786907 bytes from 4194304 bytes)`, `103` web tests passed).
  - `esp32s3nano_ble_ota` (post-WO2 pre-flash): `.pio-mcp-workspace/logs/build/build-2026-11-29T22-53-57-626Z-8a34ac8d.log` — `SUCCESS` (`00:01:49.556`, `RAM: 21.7% (used 71252 bytes from 327680 bytes)`, `Flash: 42.5% (used 1784371 bytes from 4194304 bytes)`).
- **Hardware Unity Runs (`/dev/cu.usbmodem101`, `pio_test`):**
  - `esp32s3nano_ble` — `test_hardware/test_ota`: `.pio-mcp-workspace/logs/test/test-2026-11-29T22-49-06-677Z-17990009.log` — `PASSED` (`5 test cases: 5 succeeded in 00:00:35.795`, image `487415` B; test 1 ran in 2s USB CDC attach window).
  - `esp32s3nano_ble_ota` — `test_hardware/test_ota`: `.pio-mcp-workspace/logs/test/test-2026-11-29T22-49-46-721Z-7ead2a9b.log` — `PASSED` (`7 test cases: 7 succeeded in 00:01:03.238`, image `702503` B, including `test_ota_project_ver_matches_build_version`).
  - `esp32s3nano_ble` — `test_hardware/test_ble_ota`: `.pio-mcp-workspace/logs/test/test-2026-11-29T22-50-53-285Z-161c5126.log` — `PASSED` (`3 test cases: 3 succeeded in 00:00:44.829`, image `1593884` B).
  - `esp32s3nano_ble_ota` — `test_hardware/test_ble_ota`: `.pio-mcp-workspace/logs/test/test-2026-11-29T22-51-41-357Z-d21fb551.log` — `PASSED` (`4 test cases: 4 succeeded in 00:00:42.685`, image `1673528` B); verbose run `.pio-mcp-workspace/logs/test/test-2026-11-29T22-53-17-050Z-7416515b.log` (`4 Tests 0 Failures 0 Ignored` in `00:00:35.713`, `App version: 1.0.0-beta.5`, `[test_ble_ota] app_desc.version=1.0.0-beta.5 BUILD_VERSION=1.0.0-beta.5`, `operational DRAM free=153935 largest_block=81920 min_free=121808 PSRAM free=8386124`, `FullTeardown DRAM before=155535 (largest=77824) after=205083 (largest=77824) reclaimed=49548 PSRAM before=8386124 after=8386124`).
- **Live Firmware Flash & >35s Serial Monitor Telemetry (`/dev/cu.usbmodem101`):**
  - Flash: `.pio-mcp-workspace/logs/upload/upload-2026-11-29T22-55-53-890Z-ea45dd6e.log` — `Wrote 1784768 bytes (1195603 compressed) at 0x00010000 in 10.3 seconds`, `Hash of data verified.`
  - Serial capture: `.pio-mcp-workspace/logs/serial/a3a10fad-d69e-4ce0-99dc-f6bc30dd749c.log` (188 lines, `uptime=90s` / `120s` / `150s` heartbeats: `free_heap=8481379B  dram=112919B  dram_min=80240B`).
- **Native Regression Suites (`pio_test`):**
  - `test_unit/test_bleManager`: `.pio-mcp-workspace/logs/test/test-2026-11-29T23-02-17-801Z-2ddae300.log` — `PASSED` (`71 test cases: 71 succeeded in 00:00:11.488`).
  - `test_unit/test_otaUpdateManager`: `.pio-mcp-workspace/logs/test/test-2026-11-29T23-03-23-642Z-fc60130c.log` — `PASSED` (`40 test cases: 40 succeeded in 00:00:04.159`).
