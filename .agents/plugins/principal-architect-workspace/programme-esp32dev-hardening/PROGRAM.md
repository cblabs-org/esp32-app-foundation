---
schema_version: 1
programme_id: prog-esp32dev-hardening
title: 'esp32dev No-PSRAM & OTA Hardening (#355-#360, #364, #367)'
base_branch: main
status: DRAFT
prs:
- id: PR-355
  slug: pr-355-ota-rollback-and-error-recovery
  title: 'fix(ota): predecessor-verified rollback, sync 200/409 ordering, and preserved
    boot-failure error (Resolves #355, #356, #357)'
  branch: feat/pr-355-ota-rollback-and-error-recovery
  base_branch: main
  depends_on: []
  allowed_modules:
  - lib/OTADownloadEngine/
  - modules/OTAUpdateManager/
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_ota_fail_closed/
  - test/web/
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-360
  slug: pr-360-ota-upload-hardening
  title: 'fix(ota): early upload rejection, drop duplicate snapshot, and clarify single-worker
    409 doc (Resolves #360, #359)'
  branch: feat/pr-360-ota-upload-hardening
  base_branch: feat/pr-355-ota-rollback-and-error-recovery
  depends_on:
  - PR-355
  allowed_modules:
  - modules/OTAUpdateManager/
  - include/portal_assets/ota_js.hpp
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/web/
  - docs/developer/ota-e2e-test-plan.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-358
  slug: pr-358-httpd-twdt-starvation
  title: 'fix(webserver): prevent IDLE1 TWDT starvation under concurrent HTTP load
    (Resolves #358)'
  branch: feat/pr-358-httpd-twdt-starvation
  base_branch: main
  depends_on: []
  allowed_modules:
  - hardware/_common/board_contract.h
  - modules/WebServer/
  - test/stubs/
  - test/test_unit/test_webServer/
  - docs/developer/performance-guide.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-364
  slug: pr-364-esp32dev-config-and-wifi-test
  title: 'fix(esp32dev,test): rewrite stale test_wifi for ConfigManager and enable
    Boya flash support (Resolves #364, #367)'
  branch: feat/pr-364-esp32dev-config-and-wifi-test
  base_branch: main
  depends_on: []
  allowed_modules:
  - test/test_hardware/test_wifi/
  - test/test_unit/test_wifiManager/
  - hardware/esp32dev/sdkconfig.defaults
  - platformio.ini
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-368
  slug: pr-368-zero-debt-polish
  title: 'fix(ota,app,ci,tests): close all audit non-blocking items and tech debt
    from esp32dev hardening'
  branch: feat/pr-368-zero-debt-polish
  base_branch: test/esp32dev-verify-all
  depends_on: []
  allowed_modules:
  - platformio.ini
  - modules/Application/
  - modules/OTAUpdateManager/
  - lib/OTADownloadEngine/
  - test/stubs/platform/esp_partition.h
  - test/test_unit/test_application/
  - test/test_unit/test_ota_download_engine/
  - test/test_unit/test_otaUpdateManager/
  - test/test_hardware/test_wifi/
  - test/web/tests/display.spec.ts
  - scripts/read_boot_log.py
  - scripts/check_firmware_size.py
  - scripts/tests/
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-362
  slug: pr-362-tickable-names-and-budgets
  title: 'feat(app,display): add optional ITickable::tickName(), rate-limit budget
    logs, and tune U8G2 budget (Resolves #362)'
  branch: feat/pr-362-tickable-names-and-budgets
  base_branch: feat/pr-363-dx-and-log-noise
  depends_on:
  - PR-363
  allowed_modules:
  - include/interfaces/ITickable.hpp
  - modules/Application/
  - modules/U8G2Display/
  - modules/TimeManager/
  - modules/WifiManager/
  - modules/OTAUpdateManager/
  - modules/WebServer/
  - test/stubs/
  - test/test_unit/test_application/
  - test/test_unit/test_u8g2Display/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: AUDIT_APPROVED
  github_pr: null
---

# esp32dev No-PSRAM & OTA Hardening (#355-#360, #364, #367)

## 1. Architectural Vision & System Invariants

Remediate all 8 T2 findings from the 2026-12-18 `esp32dev` (ESP32-D0WD-V3, 4 MB flash, no PSRAM) hardware assessment (`#355–#360`, `#364`, `#367`) under Three-Tier Split-Authority governance.

### Programme Invariants
1. **Fail-Closed Rollback (`PR-355`):** Manual rollback MUST never boot a stale, unverified, wrong-project, or half-written inactive OTA partition. Only the SHA-256-verified predecessor recorded by this firmware on OTA commit may be selected via `POST /api/ota {"action":"rollback","confirm":"ROLLBACK"}`. Forced security-version rollback inside `markAppValid()` retains its direct bypass so a downgraded image cannot remain stuck.
2. **Truthful HTTP Contracts (`PR-355`, `PR-360`):** `POST /api/ota rollback` MUST never return HTTP `200` before `esp_ota_set_boot_partition()` succeeds. Single-worker `httpd` streaming limits are documented accurately (`#359`).
3. **Preserved Maintenance-Boot Error Visibility (`PR-357`):** A recovered `OtaBootResult` failure reason MUST survive the default `checkOnBoot` and daily automatic checks until an explicit user action or successful OTA clears it.
4. **Watchdog Integrity (`PR-358`):** `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1` MUST remain enabled. Fixing IDLE1 starvation under concurrent HTTP load is done via `httpd` task scheduling/affinity and yielding — never by weakening TWDT.
5. **Hardware Verification Gate:** Host unit tests (`pio test -e native`) and `verification_floor` are mandatory per WO/PR, **and** `PR-355`, `PR-360`, and `PR-358` require physical `esp32dev` re-verification (`tmp/esp32dev-assess/ota_e2e.py`, `stress.py`) before final human merge.
6. **In Scope (Expanded 2026-12-20):** Originally excluded T1s (`#363`, `#366` — absorbed after `bug-fixer` stalled on plugin CSRF) and T4s (`#361`, `#362`, `#365`) were added as `PR-363`, `PR-362`, and `PR-361`, plus `PR-368` closing all remaining non-blocking audit items and tech debt before `v1.0.1-beta.12` dual-hardware (`esp32dev` + `esp32s3nano`) verification. *(Breaking `partitions.csv` resize and external releases-repo push remain out of scope.)*

## 2. Cross-PR Contracts & Interfaces

- **`PR-355` → `PR-360` (stacked):** Both modify `modules/OTAUpdateManager/` and `docs/developer/ota-e2e-test-plan.md`. `PR-360` builds on `PR-355`'s split rollback helper, sector-0 erase on abort, and preserved boot-error fields.
- **`PR-358` (independent on `main`):** Touches `modules/WebServer/` and `hardware/_common/board_contract.h`. No overlap with OTA PRs.
- **`PR-364` (independent on `main`):** Touches `test/test_hardware/test_wifi/`, `hardware/esp32dev/sdkconfig.defaults`, and `platformio.ini`. No overlap with OTA or WebServer PRs.
- **Pre-existing dirty tree:** `.memory/` contains uncommitted `repo-memory` Stop-hook updates; do not mix them into PR commits or discard them.

## 3. Programme Session Log

- `2026-12-19`: Programme `prog-esp32dev-hardening` initialized and 4 PR charters (`PR-355`, `PR-360`, `PR-358`, `PR-364`) locked by Tier 1 Chief Architect (after rebuilding broken `pa-daemon` Python 3.14 `.venv` to Python 3.11.16 via `pa doctor --fix`).
- `2026-12-19`: `PR-355` (`feat/pr-355-ota-rollback-and-error-recovery`) completed `WO-355.1..4` and passed Step 6A Cold-Firewall Audit **Round 2 `APPROVED`** (`0ac9345d`, `HEAD` `6fd510df`). OTA native tests: `19/19`, `10/10`, `63/63`. Held unmerged pending `esp32dev` hardware verification.
- `2026-12-19`: `PR-360` (`feat/pr-360-ota-upload-hardening`, stacked on `PR-355`) completed `WO-360.1..2` and passed Step 6A Cold-Firewall Audit **Round 1 `APPROVED`** (`5581fae6`, `HEAD` `cf35fd5e`). `test_otaUpdateManager`: `68/68`; `esp32dev` compile check GREEN. Held unmerged pending `esp32dev` hardware verification.
- `2026-12-20`: `PR-358` (`feat/pr-358-httpd-twdt-starvation`, base `main`) completed `WO-358.1..2` and passed Step 6A Cold-Firewall Audit **Round 1 `APPROVED`** (`9e19833f`, `HEAD` `97c462f5`). `test_webServer`: `37/37`; `esp32dev` compile check GREEN. Held unmerged pending `esp32dev` `stress.py` soak.
- `2026-12-20`: `PR-364` (`feat/pr-364-esp32dev-config-and-wifi-test`, base `main`) completed `WO-364.1..2` and passed Step 6A Cold-Firewall Audit **Round 1 `APPROVED`** (`3e300338`, `HEAD` `482eb7c7`). `test_wifiManager`: `57/57`; `test_hardware/test_wifi` compiles cleanly; Boya flash delta `RAM +132 B / Flash -36 B`. Held unmerged pending `esp32dev` verification.
- `2026-12-20`: All 8 PRs (`#369`–`#376`) merged into `main` (`99f23cc0`); tagged **`v1.0.1-beta.12`** and published signed OTA binaries (`esp32dev_ota`, `esp32s3nano_ble_ota`) and manifest (`6f4a28323f50` on `cblabs-org/esp32-app-foundation-releases`). Restored the 4 session-log entries above from `tmp/PROGRAM.md.bak` and removed the backup file; all merged branches and redundant stashes cleared.
