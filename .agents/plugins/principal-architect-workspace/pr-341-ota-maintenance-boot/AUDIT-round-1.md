---
schema_version: 1
pr_id: PR-341
github_pr: null
audit_round: 1
head_sha: 844e0c31be519113961a6e8087836750b7114fc6
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: edge_cases
  file_path: modules/OTAUpdateManager/web/ota.js
  line_range: L507-L528
  summary: In pollOtaStatus(), state === 'idle' stops polling and displays '✓ Firmware
    update finished' whenever rebootingForOta is true, without checking response.otaMaintenanceMode
    === true. If a status poll hits during BootMode::OtaMaintenance (PullUpdate) before
    tick() invokes performUpdate(), polling would terminate prematurely.
  remediation: Keep polling when rebootingForOta && response.otaMaintenanceMode ===
    true && state === 'idle' until the maintenance pull-update transitions through
    checking/downloading or reboots back to BootMode::Normal.
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L2656-L2680
  summary: In POST /api/ota action "install", _availableUpdate.updateAvailable is
    cleared on L2663 before checking _updatesEnabled.load() on L2676, so a 403 rejection
    when updates are disabled mutates cached update availability.
  remediation: Check _updatesEnabled.load() before clearing _availableUpdate.updateAvailable.
- id: NON-BLOCKING-3
  axis: spec_alignment
  file_path: docs/developer/adr/adr-ota-maintenance-boot.md
  line_range: L69
  summary: Consequences bullet states PR-341 deletes BLEStack::deinit(), BLEStack::disconnectAllCentralClients(),
    and WorkerCommand::Type::Teardown; BLEStack::deinit() remains defined (used by
    ~BLEStack()), the removed worker enum variant was WorkerCommand::Type::Shutdown,
    and disconnectAllCentralClients() was not present on main.
  remediation: Update L69 to state that runtime BLEManager::performOtaFullTeardown_(),
    WorkerCommand::Type::Shutdown, and OTA-triggered esp_bt_mem_release(ESP_BT_MODE_BTDM)
    calls were removed.
---

<!-- pa:audit pr_id=PR-341 round=1 head_sha=844e0c31be519113961a6e8087836750b7114fc6 verdict=APPROVED blocking=0 major=0 minor=3 -->

# Cold-Firewall Audit — PR-341 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 3 non-blocking)

- **PR:** `PR-341` (`feat/pr-341-ota-maintenance-boot`, base `main`)
- **Programme:** `prog-dhcp-ntp-timezone`
- **Round:** 1
- **Evaluated HEAD:** `844e0c31be519113961a6e8087836750b7114fc6`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`


## 1. Audit Scorecard

| Axis | Status | Summary |
|---|---|---|
| `spec_alignment` | PASS | Matches locked Part I Charter in `.agents/plugins/principal-architect-workspace/pr-341-ota-maintenance-boot/PROJECT.md` (`charter_hash: dd10d9ac60a385d6fb11b1f24544fc3789b2ec74c32d0d1f643b3e2749bfc283`): `OtaBootState` (`RTC_NOINIT_ATTR` one-shot mailbox with magic, schemaVersion, CRC-32, `ESP_RST_SW`, optional 16-byte portal session token), `AuthManager` session continuity, `bleInUse()` pre-`setup()` BT DRAM release, `BootMode::Normal`/`OtaMaintenance` + `IOtaMaintenanceModule` filtering in `Application::registerModule<T>()`, allowlist tagging and excluded-module guards (`BLEManager`, `DataManager`, `MCPServer`, `HomeAssistantModule`, `ButtonModule`, `EncoderModule`, `DisplayServiceHelper`), removal of `BLEOtaMode`/`FullTeardown`/`OTA_PREPARING`, `#340` central client timeout (`5000` ms, `0` retries) and `abortActiveCentralOps()`, `OTAUpdateManager` `PullUpdate` (45 s Wi-Fi timeout) / `UploadWindow` (120 s idle window) / `prepareUpload` / HTTP `409` Normal-boot upload gate / `markAppValid()` suppression, `ota.js` automation, ADR, developer docs, and `test_ble_ota.cpp`. Minor ADR wording discrepancy noted in `NON-BLOCKING-3`. |
| `invariants` | PASS | Pre-`setup()` `latchEarly()` unconditionally zeroes `s_rtcRequest` in `RTC_NOINIT_ATTR` and `consumeResult()` unconditionally zeroes `s_rtcResult` (zero flash/NVS wear, impossible to bootloop); `markAppValid()` and Golden snapshots run only in `BootMode::Normal`; `AuthManager::applyConfig()` preserves restored `_sessionToken` and `clearLatchedSessionToken()` scrubs BSS RAM; `ConfigManifest` preserves all on-disk slots from `/config_manifest.json`; `ota_task`/`httpd`/`loopTask` internal DRAM placement and RSA-2048/SHA-256/`SECURITY_VERSION` invariants intact; `check_newlib_printf.py` (`0` violations), `lint_includes.py` (`0` boundary violations, `0` cycles), and GRAVE-05 (`0` `std::function` additions) all pass. |
| `edge_cases` | PASS | Rejects non-`ESP_RST_SW` resets (`ESP_RST_POWERON`, `ESP_RST_PANIC`), invalid magic/schema/intent/outcome, and corrupted CRC-32; Normal-boot `POST /api/ota/upload` drains cleanly without touching flash and returns HTTP `409` (`code: "ota_boot_required"`); `prepareUpload` honors `_deferralCheck` and is idempotent inside an active `UploadWindow`; every failure/timeout path in `OtaMaintenance` (`WifiTimeout` 45 s, `UploadTimeout` 120 s, manifest/sig/flash/stall failures) writes `OtaBootResult`, flushes `AUDIT_SYNC`, and reboots to `BootMode::Normal`; legacy `otaMode`/`otaTeardownThresholdBytes` JSON keys are ignored on load and omitted on serialize. Two minor edge cases noted in `NON-BLOCKING-1` and `NON-BLOCKING-2`. |
| `test_quality` | PASS | Non-vacuous tests cover `OtaBootState` (`10/10`), `Application` maintenance allowlist & session continuity (`58/58`), `OTAUpdateManager` maintenance lifecycle/timeouts/409 gate (`48/48`), `BLEManager` (`68/68`), `DataManager`, Playwright E2E (`104 passed` including `prepareUpload` transient-disconnect polling and in-maintenance rejection), and `test_ble_ota.cpp` (compiled cleanly for `esp32s3nano_ble_ota`; target bench execution remains to be run on attached hardware). |
| `scope_hygiene` | PASS | All 65 committed files in `git diff main..HEAD` fall strictly within `charter.allowed_modules` (41 entries) plus PA workspace docs (`.agents/plugins/principal-architect-workspace/...`). `include/portal_assets/ota_js.hpp` is gitignored and matches `modules/OTAUpdateManager/web/ota.js` byte-for-byte (`40604` B). |


## 2. Findings

- **NON-BLOCKING-1** (`edge_cases` — `modules/OTAUpdateManager/web/ota.js:L507-L528`): In `pollOtaStatus()`, `if (state === 'idle')` stops polling and displays `'✓ Firmware update finished'` when `rebootingForOta` is true without checking `response.otaMaintenanceMode === true`. Guarding on `!(rebootingForOta && response.otaMaintenanceMode === true)` prevents premature completion if a status poll lands in maintenance boot before `tick()` starts `performUpdate()`.
- **NON-BLOCKING-2** (`edge_cases` — `modules/OTAUpdateManager/OTAUpdateManager.cpp:L2656-L2680`): In `POST /api/ota` (`action == "install"`), `_availableUpdate.updateAvailable = false` is cleared on L2663 before checking `_updatesEnabled.load()` on L2676, clearing cached availability on a `403` disabled response.
- **NON-BLOCKING-3** (`spec_alignment` — `docs/developer/adr/adr-ota-maintenance-boot.md:L69`): Line 69 cites deletion of `BLEStack::deinit()`, `BLEStack::disconnectAllCentralClients()`, and `WorkerCommand::Type::Teardown`; `BLEStack::deinit()` remains defined (called by `~BLEStack()`), the deleted worker enum was `WorkerCommand::Type::Shutdown`, and `disconnectAllCentralClients()` did not exist on `main`.


## 3. Verification Evidence

### Read-Only Audit Checks (Executed at `HEAD` `844e0c31be519113961a6e8087836750b7114fc6`)
- **`git log main..HEAD --oneline`:** 6 commits (`1ae54714`, `d79b5d24`, `4388e8ca`, `59af8990`, `cb048f63`, `844e0c31`).
- **`git diff main..HEAD --stat`:** 65 files changed (`3658 insertions(+)`, `1142 deletions(-)`), 0 files outside `charter.allowed_modules` (+ PA workspace).
- **`python3 scripts/check_newlib_printf.py`:** `check_newlib_printf: OK (0 violations)` (exit `0`).
- **`python3 scripts/lint_includes.py`:** `No architectural boundary violations found`, `No circular dependencies found` (exit `0`).
- **`pytest scripts/tests/`:** `226 passed in 2.01s` (exit `0`).
- **`python3 scripts/doc_lint.py`:** exited `0`.
- **`python3 scripts/check_doc_cpp_samples.py`:** `Scanned files: 38`, `Total C++ blocks: 223`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 131 SKIPPED`, `Failed blocks: 0 FAILED` (exit `0`).
- **`python3 scripts/run_web_tests.py`:** `[web-tests] All web tests passed (104 passed)` (exit `0`).
- **Generated Asset Parity Check:** `include/portal_assets/ota_js.hpp` gunzipped payload matches `modules/OTAUpdateManager/web/ota.js` (`40604` bytes, `MATCHES: True`).

### Inspected PlatformIO Build & Test Logs (`.pio-mcp-workspace/logs/`)
- **Native Test Suite (`2026-12-13`):** `.pio-mcp-workspace/logs/test/test-2026-12-13T14-20-36-973Z-2848f272.log` — `1113 test cases: 1113 succeeded in 00:01:09.810` (`test_otaBootState` 10/10, `test_application` 58/58, `test_otaUpdateManager` 48/48, `test_bleManager` 68/68, `test_dataManager` passed; `test_native/test_homeassistant` & `test_unit/test_homeassistant` `[SKIPPED]` as configured for native).
- **Hardware Test Build (`esp32s3nano_ble_ota` — `test_hardware/test_ble_ota`):** `.pio-mcp-workspace/logs/test/test-2026-12-13T14-32-05-887Z-dff2b9b9.log` — compiled & linked cleanly (`Total image size: 1683168 bytes`; `[SKIPPED]` at upload/execution stage with `0 test cases` executed on host).
- **Multi-Environment Firmware Builds (`2026-12-13`):**
  - `esp32s3nano_ble_ota`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-05-27-960Z-c9f922d1.log` — `SUCCESS` (`00:02:25.019`, `RAM: 21.9% (71600 B)`, `Flash: 42.8% (1793227 B)`)
  - `esp32dev`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-21-50-744Z-5606dd75.log` — `SUCCESS` (`00:01:47.404`, `RAM: 18.0% (58844 B)`, `Flash: 86.2% (1355439 B)`)
  - `esp32dev_ha`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-23-42-045Z-440e03e3.log` — `SUCCESS` (`00:01:36.295`, `RAM: 18.1% (59220 B)`, `Flash: 89.5% (1408123 B)`)
  - `esp32s3nano`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-25-21-674Z-5c9a187a.log` — `SUCCESS` (`00:00:56.847`, `RAM: 18.7% (61224 B)`, `Flash: 33.0% (1386195 B)`)
  - `esp32s3nano_ble`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-26-21-731Z-f3f1cc25.log` — `SUCCESS` (`00:00:59.203`, `RAM: 19.8% (64736 B)`, `Flash: 40.7% (1705407 B)`)
  - `crowpanel-128-rotary`: `.pio-mcp-workspace/logs/build/build-2026-12-13T14-27-27-086Z-c6e0cf12.log` — `SUCCESS` (`00:02:30.249`, `RAM: 19.9% (65336 B)`, `Flash: 45.8% (1921355 B)`)
