---
schema_version: 1
wo_id: WO-341.4
pr_id: PR-341
title: Architecture Decision Record, developer docs sync, hardware test update, and
  full verification floor
complexity: standard
status: COMPLETED
allowed_files:
- docs/developer/adr/adr-ota-maintenance-boot.md
- docs/developer/ota-update-system.md
- docs/developer/bluetooth.md
- docs/developer/ota-e2e-test-plan.md
- docs/developer/architecture-overview.md
- docs/developer/performance-guide.md
- test/test_hardware/test_ble_ota/test_ble_ota.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/
- lib/
- include/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  && python3 scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: d0bad6017226a510298b0ca04181f9251e0dcf1a354a85015282a480a757cc38
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_5a33bc2c262d
  commit_sha: 59af89906493cef9204844d3143c43e847a3cc35
  files_modified:
  - docs/developer/adr/adr-ota-maintenance-boot.md
  - docs/developer/architecture-overview.md
  - docs/developer/bluetooth.md
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/ota-update-system.md
  - docs/developer/performance-guide.md
  - test/test_hardware/test_ble_ota/test_ble_ota.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
    && python3 scripts/run_web_tests.py: [web-tests] All web tests passed (104 passed)'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-341.4 — Architecture Decision Record, developer docs sync, hardware test update, and full verification floor

## 1. Role & Objective

You are executing `WO-341.4` on branch `feat/pr-341-ota-maintenance-boot` for `PR-341`. Following `WO-341.3`, your objective is to commit the Architecture Decision Record, bring all developer documentation into sync with `BootMode::OtaMaintenance`, update `test/test_hardware/test_ble_ota/test_ble_ota.cpp` for the new architecture, and verify all full-repo quality gates and multi-environment builds.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify/create ONLY the files listed in `allowed_files` frontmatter above plus Part II (`status`, `completion`, `## Completion Report`) of this `WORKORDER.md`.
- **No Production Code Changes:** All production/unit-test changes are complete in `WO-341.1`–`WO-341.3`.
- **Doc Lint Compliance (`scripts/doc_lint.py` & `scripts/check_doc_cpp_samples.py`):**
  - Never use banned identifiers (`AsyncWebServer`, `NATIVE_BUILD`, `reapplyConfig`, etc.) outside historical context lines.
  - Ensure any C++ snippets adhere to `check_doc_cpp_samples.py`.
- **PlatformIO MCP Tooling (`.agents/rules/04-mcp-tooling.md`):** Use `pio_test` (`native`, and `esp32s3nano_ble_ota` if hardware attached) and `pio_build` (`esp32dev`, `esp32dev_ha`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary`) via MCP tools — never raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 Architecture Decision Record (`docs/developer/adr/adr-ota-maintenance-boot.md`)
1. Author `docs/developer/adr/adr-ota-maintenance-boot.md` documenting the accepted decision (`Status: Accepted`) from `/Users/mcneillm/.gemini/antigravity/brain/004043f9-3165-453f-a5fa-25ba69123737/ota_maintenance_boot_design.md`:
   - Context (runtime NimBLE teardown fragility across `#339`/`#340`/`#342`, heap fragmentation on non-PSRAM boards, SPI XIP cache constraints during flash writes).
   - Decision (`BootMode::OtaMaintenance`, `RTC_NOINIT_ATTR` one-shot `OtaBootState` mailbox with immediate disarm + CRC-32 + `ESP_RST_SW` check, `bleInUse()`, `IOtaMaintenanceModule` allowlist, single universal flashing path including Portal `prepareUpload` -> poll -> `/api/ota/upload` + `HTTP 409` Normal-boot guard, `markAppValid()` suppression, 45 s Wi-Fi STA timeout, 120 s idle `UploadWindow`).
   - Rejected alternatives (runtime `FullTeardown`, conditional threshold-only reboot).
   - Consequences and module allowlist table.

### 3.2 Update Developer Guides
1. **`docs/developer/ota-update-system.md`:**
   - Replace the `OTA_PREPARING` / `BLEOtaMode::Pause` / `FullTeardown` section with the `BootMode::OtaMaintenance` architecture, `POST /api/ota {"action":"prepareUpload"}`, `HTTP 409` Normal-boot upload guard, `GET /api/ota` maintenance fields, and cross-reboot `OtaBootResult` error reporting.
2. **`docs/developer/bluetooth.md`:**
   - Remove `BLEOtaMode` (`Pause` / `FullTeardown`) and `otaTeardownThresholdBytes` documentation; document early `bleInUse()` BT DRAM release during `BootMode::OtaMaintenance` and bounded `NimBLEClient` 5 s connect timeout.
3. **`docs/developer/ota-e2e-test-plan.md`:**
   - Update Phase 1 (Manual Signed Upload via `prepareUpload` -> maintenance boot -> `/api/ota/upload`), Phase 3/4 (Live Pull-OTA maintenance boot + timeout/bad-sig fallback returning cleanly to Normal boot with `lastError` populated), and remove obsolete `FullTeardown` config toggles.
4. **`docs/developer/architecture-overview.md` & `docs/developer/performance-guide.md`:**
   - Document `BootMode::OtaMaintenance` / `IOtaMaintenanceModule` allowlist in `architecture-overview.md` and update `performance-guide.md` to explain pre-`setup()` `bleInUse()` BT controller release replacing runtime `FullTeardown`.

### 3.3 Hardware Test Update (`test/test_hardware/test_ble_ota/test_ble_ota.cpp`)
1. Update `test/test_hardware/test_ble_ota/test_ble_ota.cpp` so it compiles and tests the new architecture cleanly (note: remove calls to deleted `BLEManager::setOtaMode`, `setOtaTeardownThresholdBytes`, `isOtaBtMemReleased`, `DataManager::isOtaPaused`, and `ApplicationEvents::OTA_PREPARING`!):
   - Verify BLE operational + RSA-2048 + `OTAManifest` + LittleFS safety in Normal boot.
   - Verify `OTAUpdateManager` rejects un-prepared `/api/ota/upload` cleanly in Normal boot (`HTTP 409` / fail-closed) and handles `OtaBootState` arm + one-shot latch/disarm semantics + `OtaBootResult` persistence across simulated/real state checks cleanly without triggering an unintended mid-Unity reboot unless explicitly tested in a controlled boot flow.
   - Keep central peer reconnect active (`hwTestClientProvider` / unreachable peer) during `bleManager.pause()` / `forget()` to verify non-blocking cancellation.

### 3.4 Multi-Env Builds & Full Verification
1. Run all native unit tests via `pio_test` (`environment: "native"`).
2. Compile `esp32dev`, `esp32dev_ha`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, and `crowpanel-128-rotary` via `pio_build` (and `test/test_hardware/test_ble_ota` compile/run if device attached).
3. Run `pa_wo_verify` (`wo_id: "WO-341.4"`).

## Completion Report
<!-- Populated by pa_wo_verify / pa-engineer -->

### Implementation Summary (WO-341.4)
- **ADR authored:** [`docs/developer/adr/adr-ota-maintenance-boot.md`](../../../../docs/developer/adr/adr-ota-maintenance-boot.md) (`Status: Accepted`) covering the `BootMode::OtaMaintenance` architecture, `OtaBootState` one-shot `RTC_NOINIT_ATTR` mailbox + immediate disarm, `bleInUse()` early BT DRAM release, `IOtaMaintenanceModule` allowlist table, unified `PullUpdate` (45 s STA timeout) & `UploadWindow` (120 s idle window + Normal-boot `HTTP 409` `ota_boot_required` gate), `markAppValid()` suppression, rejected alternatives, and consequences.
- **Developer docs updated:**
  - [`docs/developer/ota-update-system.md`](../../../../docs/developer/ota-update-system.md): replaced `OTA_PREPARING` / `BLEOtaMode` documentation with `BootMode::OtaMaintenance`, `POST /api/ota {"action":"prepareUpload"}`, `HTTP 409` Normal-boot upload gate, `GET /api/ota` maintenance fields, `ota.js` automated flow, and `OtaBootResult` cross-reboot error reporting.
  - [`docs/developer/bluetooth.md`](../../../../docs/developer/bluetooth.md): removed `BLEOtaMode` / `otaTeardownThresholdBytes` documentation; documented `bleInUse()` pre-`setup()` BT DRAM release during `BootMode::OtaMaintenance` and bounded `NimBLEClient` 5 s connect timeout (`setConnectTimeout(5000)`, `setConnectRetries(0)`) + `abortActiveCentralOps()`.
  - [`docs/developer/ota-e2e-test-plan.md`](../../../../docs/developer/ota-e2e-test-plan.md): updated Phase 1 (`prepareUpload` → `UploadWindow` → `/api/ota/upload` + Normal-boot `409` gate), Phase 3 (`BootMode::OtaMaintenance` Pull-OTA), and Phase 4 (maintenance DRAM delta + failure/timeout `OtaBootResult` recovery), removing obsolete `FullTeardown` config toggles.
  - [`docs/developer/architecture-overview.md`](../../../../docs/developer/architecture-overview.md) & [`docs/developer/performance-guide.md`](../../../../docs/developer/performance-guide.md): documented `BootMode::Normal` vs `BootMode::OtaMaintenance` / `IOtaMaintenanceModule` allowlist and pre-`setup()` `bleInUse()` BT controller release.
- **Hardware test updated:** [`test/test_hardware/test_ble_ota/test_ble_ota.cpp`](../../../../test/test_hardware/test_ble_ota/test_ble_ota.cpp) updated for `#341` (removed deleted `BLEOtaMode` / `OTA_PREPARING` / `isOtaPaused` / `isOtaBtMemReleased` references; verifies Normal-boot `bleInUse()`, RSA-2048 + `OTAManifest` + LittleFS safety, non-blocking `pause()` / `forget()` cancellation of an unreachable central peer via `HwTestClientProvider`, Normal-boot `/api/ota/upload` fail-closed rejection, `OTA_PROGRESS` burst, and `OtaBootState` arm/clear/`OtaBootResult` semantics).
- **Verification Floor (exit 0):**
  - `python3 scripts/check_newlib_printf.py`: OK (0 violations)
  - `python3 scripts/lint_includes.py`: OK (no boundary or circular violations)
  - `pytest scripts/tests/`: 226 passed
  - `python3 scripts/doc_lint.py`: OK
  - `python3 scripts/check_doc_cpp_samples.py`: 50 contracts + 42 samples passed (0 failed)
  - `python3 scripts/run_web_tests.py`: 104 passed
- **Pending PA handoff:** `pio-antigravity_pio` (`pio_test`/`pio_build`) and `pa-daemon_pa` (`pa_wo_verify`) are not enabled in this subagent environment; YAML frontmatter (`status: PENDING`, `completion: null`) remains untouched for PA execution of native `pio_test`, multi-env `pio_build`, and `pa_wo_verify`.
