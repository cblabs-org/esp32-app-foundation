---
schema_version: 1
pr_id: PR-341
github_pr: null
audit_round: 3
head_sha: 72e136c80f32a237c5e7e14ad695ee29f37dd6c1
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-341 round=3 head_sha=72e136c80f32a237c5e7e14ad695ee29f37dd6c1 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-341 (Round 3)

**Audit Verdict:** APPROVED (0 blocking, 0 non-blocking)

- **PR:** `PR-341` (`feat/pr-341-ota-maintenance-boot`, base `main`)
- **Programme:** `prog-dhcp-ntp-timezone`
- **Round:** 3
- **Evaluated HEAD:** `72e136c80f32a237c5e7e14ad695ee29f37dd6c1`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`


## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | Matches locked Part I Charter in `.agents/plugins/principal-architect-workspace/pr-341-ota-maintenance-boot/PROJECT.md` (`charter_hash: dd10d9ac60a385d6fb11b1f24544fc3789b2ec74c32d0d1f643b3e2749bfc283`) and `WO-341.6` (`wo6-forget-adv-and-hw-test-fix/WORKORDER.md`, `spec_hash: 0c4adb195c0ec9a08ade1eae16bda428e6f5b68079f96130f143cbfbba756975`). All Round 2 PR-341 capabilities remain intact (`OtaBootState` one-shot `RTC_NOINIT_ATTR` mailbox, `AuthManager` session continuity, `bleInUse()` pre-`setup()` BT DRAM release, `BootMode` + `IOtaMaintenanceModule` allowlist filtering, removal of `BLEOtaMode`/`FullTeardown`/`OTA_PREPARING`, `#340` bounded 5 s central connect timeout and `abortActiveCentralOps()`, `OTAUpdateManager` `PullUpdate`/`UploadWindow`/`prepareUpload`/HTTP `409` gate/`markAppValid()` suppression, `ota.js` automation, ADR, and developer docs). `WO-341.6` adds peripheral advertising restart in `BLEManager::dispatchQueueEvents()` under `case BLEQueueMessage::Type::DeviceForgotten:` (`modules/BLEManager/BLEManager.cpp:L1174-1185`), unit tests in `test/test_unit/test_bleManager/test_bleManagerCentral.cpp:L326-360`, and `delay(10);` in `test/test_hardware/test_ble_ota/test_ble_ota.cpp:L556-558`. |
| `invariants` | PASS | `OtaBootState::latchEarly()` and `consumeResult()` unconditionally disarm `RTC_NOINIT_ATTR` state; `markAppValid()` and Golden snapshots run only in `BootMode::Normal`; `AuthManager` session continuity and BSS token scrub intact; `ConfigManifest` preserves all on-disk slots; internal DRAM task stacks and RSA-2048/SHA-256/`SECURITY_VERSION` invariants intact; `check_newlib_printf.py` (`0` violations), `lint_includes.py` (`0` boundary violations, `0` cycles), and GRAVE-05 (`0` `std::function` additions across `include/`, `lib/`, `modules/`, `test/`) all pass. |
| `edge_cases` | PASS | In `modules/BLEManager/BLEManager.cpp:L1177-1185`, `DeviceForgotten` restarts peripheral advertising only when `_state == State::Active`, `BLEAdvertisingDecision::shouldAdvertise(_activeConnections.size(), _config.maxPeripheralConnections, false, _config.enabled)` is true, and `!_stack.isAdvertising()`, matching `PeerDisconnected` (`L967-977`) and recovering cleanly from ESP-IDF 5.5 NimBLE `ble_gap_unpair()` -> `ble_gap_preempt()` -> `ble_gap_adv_stop_no_lock()` (`BLE_HS_EPREEMPTED`) without restarting while `Paused`, disabled, or at connection cap. `test/test_hardware/test_ble_ota/test_ble_ota.cpp:L556-558` adds `delay(10);` in `loop()` so CPU 1 yields to `IDLE1` after `UNITY_END()` without tripping `task_wdt: IDLE1 (CPU 1)`. |
| `test_quality` | PASS | New unit tests `BLEManagerCentralTest.DeviceForgottenRestartsAdvertisingWhenActive` and `BLEManagerCentralTest.DeviceForgottenDoesNotRestartAdvertisingWhenPaused` (`test/test_unit/test_bleManager/test_bleManagerCentral.cpp:L326-360`) exercise real `BLEManager::dispatchQueueEvents()` via `postTestQueueMessage()` + `tick(0)` and verify both positive and negative advertising outcomes without vacuous assertions. Latest native suite (`.pio-mcp-workspace/logs/test/test-2026-12-13T16-58-47-697Z-eeddd527.log`, executed after `72e136c8`) passes `1116/1116` (`test_bleManager` 70/70, `test_otaBootState` 10/10, `test_application` 58/58, `test_otaUpdateManager` 49/49, `test_dataManager` 72/72). `esp32s3nano_ble_ota` firmware build and `test_hardware/test_ble_ota` compile check succeeded on `WO-341.6` source changes (target bench execution of `test_ble_ota` remains to be run on attached hardware). |
| `scope_hygiene` | PASS | All 70 committed files in `git diff main..HEAD --name-only` fall strictly within `charter.allowed_modules` (37 entries) plus PA workspace artifacts (`.agents/plugins/principal-architect-workspace/...`). `WO-341.6` modified only its 3 allowed code/test files (`modules/BLEManager/BLEManager.cpp`, `test/test_unit/test_bleManager/test_bleManagerCentral.cpp`, `test/test_hardware/test_ble_ota/test_ble_ota.cpp`) plus `wo6-forget-adv-and-hw-test-fix/WORKORDER.md`. `include/portal_assets/ota_js.hpp` gunzipped payload (`8235` B compressed) matches `modules/OTAUpdateManager/web/ota.js` (`40925` B) byte-for-byte. |


## 2. Findings

None (`0` blocking, `0` non-blocking).


## 3. Verification Evidence

### Read-Only Audit Checks (Executed at `HEAD` `72e136c80f32a237c5e7e14ad695ee29f37dd6c1`)
- **`git log main..HEAD --oneline`:** 14 commits (`1ae54714`, `d79b5d24`, `4388e8ca`, `59af8990`, `cb048f63`, `844e0c31`, `e1441237`, `f10f9d7d`, `29c8f394`, `2326100b`, `e72451ae`, `62876b3a`, `7283b7bd`, `72e136c8`).
- **`git diff main..HEAD --stat`:** 70 files changed (`4247 insertions(+)`, `1142 deletions(-)`), `0` files outside `charter.allowed_modules` (+ PA workspace).
- **`python3 scripts/check_newlib_printf.py`:** `check_newlib_printf: OK (0 violations)` (exit `0`).
- **`python3 scripts/lint_includes.py`:** `No architectural boundary violations found`, `No circular dependencies found` (exit `0`).
- **`pytest scripts/tests/`:** `226 passed in 1.58s` (exit `0`).
- **`python3 scripts/doc_lint.py`:** exited `0`.
- **`python3 scripts/check_doc_cpp_samples.py`:** `Scanned files: 38`, `Total C++ blocks: 223`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 131 SKIPPED`, `Failed blocks: 0 FAILED` (exit `0`).
- **`python3 scripts/run_web_tests.py`:** `[web-tests] All web tests passed (105 passed)` (exit `0`).
- **GRAVE-05 (`std::function` diff scan):** `0` additions in `include/`, `lib/`, `modules/`, `test/`.
- **Generated Asset Parity Check:** `include/portal_assets/ota_js.hpp` gunzipped payload (`8235` B compressed) matches `modules/OTAUpdateManager/web/ota.js` (`40925` B, `matches: True`).

### Inspected PlatformIO Build & Test Logs (`.pio-mcp-workspace/logs/`)
- **Latest Native Test Suite (Post-`72e136c8`):** `.pio-mcp-workspace/logs/test/test-2026-12-13T16-58-47-697Z-eeddd527.log` — `1116 test cases: 1116 succeeded in 00:00:54.092` (`test_bleManager` 70/70 including `DeviceForgottenRestartsAdvertisingWhenActive` and `DeviceForgottenDoesNotRestartAdvertisingWhenPaused`, `test_otaBootState` 10/10, `test_application` 58/58, `test_otaUpdateManager` 49/49, `test_dataManager` 72/72; `test_native/test_homeassistant` & `test_unit/test_homeassistant` `[SKIPPED]` as configured for native).
- **`WO-341.6` Hardware Test Compile Check (`esp32s3nano_ble_ota`):** `.pio-mcp-workspace/logs/test/test-2026-12-13T16-57-40-370Z-8366ee49.log` — `test_hardware/test_ble_ota` compiled & linked cleanly (`Total image size: 1683020 bytes`, `[SKIPPED]` at upload/execution stage on host; run prior to `7283b7bd`/`72e136c8` metadata commit, no source changes afterward).
- **`WO-341.6` Firmware Build (`esp32s3nano_ble_ota`):** `.pio-mcp-workspace/logs/build/build-2026-12-13T16-56-51-936Z-ba98fd55.log` — `SUCCESS` (`00:00:43.362`, `RAM: 21.9% (71600 bytes from 327680 bytes)`, `Flash: 42.7% (1792643 bytes from 4194304 bytes)`, `[web-tests] All web tests passed (105 passed)`).
- **Earlier Multi-Environment Builds (`2026-12-13`, pre-`WO-341.5`/`WO-341.6`):**
  - `esp32s3nano_ble_ota`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-05-27-960Z-c9f922d1.log` — `SUCCESS` (`00:02:25.019`)
  - `esp32dev`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-21-50-744Z-5606dd75.log` — `SUCCESS` (`00:01:47.404`)
  - `esp32dev_ha`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-23-42-045Z-440e03e3.log` — `SUCCESS` (`00:01:36.295`)
  - `esp32s3nano`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-25-21-674Z-5c9a187a.log` — `SUCCESS` (`00:00:56.847`)
  - `esp32s3nano_ble`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-26-21-731Z-f3f1cc25.log` — `SUCCESS` (`00:00:59.203`)
  - `crowpanel-128-rotary`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-27-27-086Z-c6e0cf12.log` — `SUCCESS` (`00:02:30.249`)
