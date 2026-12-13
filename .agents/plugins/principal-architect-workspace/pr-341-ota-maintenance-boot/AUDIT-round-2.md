---
schema_version: 1
pr_id: PR-341
github_pr: null
audit_round: 2
head_sha: 2326100b6862f07fc276acdd86e1cd73a66c02a4
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-341 round=2 head_sha=2326100b6862f07fc276acdd86e1cd73a66c02a4 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-341 (Round 2)

**Audit Verdict:** APPROVED (0 blocking, 0 non-blocking)

- **PR:** `PR-341` (`feat/pr-341-ota-maintenance-boot`, base `main`)
- **Programme:** `prog-dhcp-ntp-timezone`
- **Round:** 2
- **Evaluated HEAD:** `2326100b6862f07fc276acdd86e1cd73a66c02a4`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`



## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | Matches locked Part I Charter in `.agents/plugins/principal-architect-workspace/pr-341-ota-maintenance-boot/PROJECT.md` (`charter_hash: dd10d9ac60a385d6fb11b1f24544fc3789b2ec74c32d0d1f643b3e2749bfc283`): `OtaBootState` (`RTC_NOINIT_ATTR` one-shot mailbox with magic, schemaVersion, CRC-32, `ESP_RST_SW`, optional 16-byte portal session token), `AuthManager` session continuity, `bleInUse()` pre-`setup()` BT DRAM release, `BootMode::Normal`/`OtaMaintenance` + `IOtaMaintenanceModule` filtering in `Application::registerModule<T>()`, allowlist tagging and excluded-module guards (`BLEManager`, `DataManager`, `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, `DisplayServiceHelper`), removal of `BLEOtaMode`/`FullTeardown`/`OTA_PREPARING`, `#340` central client timeout (`5000` ms, `0` retries) and `abortActiveCentralOps()`, `OTAUpdateManager` `PullUpdate` (45 s Wi-Fi timeout) / `UploadWindow` (120 s idle window) / `prepareUpload` / HTTP `409` Normal-boot upload gate / `markAppValid()` suppression, `ota.js` automation, ADR, developer docs, and `test_ble_ota.cpp`. Round 1 `NON-BLOCKING-3` is resolved in `docs/developer/adr/adr-ota-maintenance-boot.md:L69`, accurately documenting removal of runtime `BLEManager::performOtaFullTeardown_()`, `WorkerCommand::Type::Shutdown`, and OTA-triggered `NimBLEDevice::deinit()` / `esp_bt_mem_release(ESP_BT_MODE_BTDM)` while noting `BLEStack::deinit()` remains defined solely for `~BLEStack()`. |
| `invariants` | PASS | Pre-`setup()` `latchEarly()` unconditionally zeroes `s_rtcRequest` in `RTC_NOINIT_ATTR` and `consumeResult()` unconditionally zeroes `s_rtcResult` (zero flash/NVS wear, impossible to bootloop); `markAppValid()` and Golden snapshots run only in `BootMode::Normal`; `AuthManager::applyConfig()` preserves restored `_sessionToken` and `clearLatchedSessionToken()` scrubs BSS RAM; `ConfigManifest` preserves all on-disk slots from `/config_manifest.json`; `ota_task`/`httpd`/`loopTask` internal DRAM placement and RSA-2048/SHA-256/`SECURITY_VERSION` invariants intact; `check_newlib_printf.py` (`0` violations), `lint_includes.py` (`0` boundary violations, `0` cycles), and GRAVE-05 (`0` `std::function` additions across `include/`, `lib/`, `modules/`, `test/`) all pass. |
| `edge_cases` | PASS | Rejects non-`ESP_RST_SW` resets, invalid magic/schema/intent/outcome, and corrupted CRC-32; Normal-boot `POST /api/ota/upload` drains cleanly without touching flash and returns HTTP `409` (`code: "ota_boot_required"`); `prepareUpload` honors `_deferralCheck` and is idempotent inside an active `UploadWindow`; every failure/timeout path in `OtaMaintenance` (`WifiTimeout` 45 s, `UploadTimeout` 120 s, manifest/sig/flash/stall failures) writes `OtaBootResult`, flushes `AUDIT_SYNC`, and reboots to `BootMode::Normal`; legacy `otaMode`/`otaTeardownThresholdBytes` JSON keys are ignored on load and omitted on serialize. Round 1 `NON-BLOCKING-1` is resolved in `modules/OTAUpdateManager/web/ota.js:L507-L513` (and `include/portal_assets/ota_js.hpp`) by keeping polling active when `rebootingForOta && response.otaMaintenanceMode === true` during `state === 'idle'`. Round 1 `NON-BLOCKING-2` is resolved in `modules/OTAUpdateManager/OTAUpdateManager.cpp:L2656-L2668` by checking `!this->_updatesEnabled.load()` and returning `403` before mutating `this->_availableUpdate.updateAvailable`. |
| `test_quality` | PASS | Non-vacuous unit and E2E tests cover `OtaBootState` (`10/10`), `Application` maintenance allowlist & session continuity (`58/58`), `OTAUpdateManager` maintenance lifecycle/timeouts/409 gate (`49/49`, including new `NormalBoot_CachedInstallRejected403_PreservesAvailableUpdate`), `BLEManager` (`68/68`), `DataManager` (`72/72`), Playwright E2E (`105 passed`, including new `pull-OTA confirm install keeps polling when maintenance boot initially reports state idle`), and `test_ble_ota.cpp` (compiled cleanly on `esp32s3nano_ble_ota`; target bench execution remains to be run on attached hardware). |
| `scope_hygiene` | PASS | All 67 committed files in `git diff main..HEAD` fall strictly within `charter.allowed_modules` (37 entries) plus PA workspace artifacts (`.agents/plugins/principal-architect-workspace/...`). `include/portal_assets/ota_js.hpp` is gitignored and its gunzipped payload (`8235` B) matches `modules/OTAUpdateManager/web/ota.js` (`40925` B) byte-for-byte. |



## 2. Findings

None (`0` blocking, `0` major, `0` minor). All 3 non-blocking findings from Round 1 (`NON-BLOCKING-1`, `NON-BLOCKING-2`, `NON-BLOCKING-3`) were remediated in `WO-341.5` (`29c8f394`) with regression coverage and verified at `HEAD` `2326100b6862f07fc276acdd86e1cd73a66c02a4`.



## 3. Verification Evidence

### Read-Only Audit Checks (Executed at `HEAD` `2326100b6862f07fc276acdd86e1cd73a66c02a4`)
- **`git log main..HEAD --oneline`:** 10 commits (`1ae54714`, `d79b5d24`, `4388e8ca`, `59af8990`, `cb048f63`, `844e0c31`, `e1441237`, `f10f9d7d`, `29c8f394`, `2326100b`).
- **`git diff main..HEAD --stat`:** 67 files changed (`4020 insertions(+)`, `1142 deletions(-)`), `0` files outside `charter.allowed_modules` (+ PA workspace).
- **`python3 scripts/check_newlib_printf.py`:** `check_newlib_printf: OK (0 violations)` (exit `0`).
- **`python3 scripts/lint_includes.py`:** `No architectural boundary violations found`, `No circular dependencies found` (exit `0`).
- **`pytest scripts/tests/`:** `226 passed in 1.67s` (exit `0`).
- **`python3 scripts/doc_lint.py`:** exited `0`.
- **`python3 scripts/check_doc_cpp_samples.py`:** `Scanned files: 38`, `Total C++ blocks: 223`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 131 SKIPPED`, `Failed blocks: 0 FAILED` (exit `0`).
- **`python3 scripts/run_web_tests.py`:** `[web-tests] All web tests passed (105 passed)` (exit `0`).
- **Generated Asset Parity Check:** `include/portal_assets/ota_js.hpp` gunzipped payload (`8235` B compressed) matches `modules/OTAUpdateManager/web/ota.js` (`40925` B, `matches: True`).

### Inspected PlatformIO Build & Test Logs (`.pio-mcp-workspace/logs/`)
- **Latest Native Test Suite (Post-`WO-341.5`):** `.pio-mcp-workspace/logs/test/test-2026-12-13T16-14-33-394Z-5f1993d3.log` — `1114 test cases: 1114 succeeded in 00:00:57.320` (`test_otaBootState` 10/10, `test_application` 58/58, `test_otaUpdateManager` 49/49, `test_bleManager` 68/68, `test_dataManager` 72/72; `test_native/test_homeassistant` & `test_unit/test_homeassistant` `[SKIPPED]` as configured for native).
- **Latest Firmware Build (Post-`WO-341.5`):** `.pio-mcp-workspace/logs/build/build-2026-12-13T16-15-34-728Z-c994fa08.log` — `esp32s3nano_ble_ota` `SUCCESS` (`00:01:05.807`, `RAM: 21.9% (71600 bytes from 327680 bytes)`, `Flash: 42.8% (1793247 bytes from 4194304 bytes)`).
- **Earlier Multi-Environment Builds & Hardware Test Build (`2026-12-13`, pre-`WO-341.5`):**
  - `test/test_hardware/test_ble_ota` (`esp32s3nano_ble_ota`): `.pio-mcp-workspace/logs/test/test-2026-12-13T14-32-05-887Z-dff2b9b9.log` — compiled & linked cleanly (`[SKIPPED]` at upload/execution stage on host).
  - `esp32s3nano_ble_ota`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-05-27-960Z-c9f922d1.log` — `SUCCESS` (`00:02:25.019`)
  - `esp32dev`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-21-50-744Z-5606dd75.log` — `SUCCESS` (`00:01:47.404`)
  - `esp32dev_ha`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-23-42-045Z-440e03e3.log` — `SUCCESS` (`00:01:36.295`)
  - `esp32s3nano`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-25-21-674Z-5c9a187a.log` — `SUCCESS` (`00:00:56.847`)
  - `esp32s3nano_ble`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-26-21-731Z-f3f1cc25.log` — `SUCCESS` (`00:00:59.203`)
  - `crowpanel-128-rotary`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-27-27-086Z-c6e0cf12.log` — `SUCCESS` (`00:02:30.249`)
