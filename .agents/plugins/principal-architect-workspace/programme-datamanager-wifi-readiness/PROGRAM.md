---
schema_version: 1
programme_id: prog-datamanager-wifi-readiness
title: DataManager WiFi/lwIP Readiness Gate (#380)
base_branch: main
status: DRAFT
prs:
- id: PR-385
  slug: pr-385-datamanager-wifi-readiness
  title: 'fix(DataManager): gate background fetches on WiFi readiness (Resolves #380)'
  branch: fix/pr-385-datamanager-wifi-readiness
  base_branch: main
  depends_on: []
  allowed_modules:
  - modules/DataManager/
  - modules/Application/
  - test/test_unit/test_dataManager/
  - test/test_unit/test_application/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
---

# DataManager WiFi/lwIP Readiness Gate (#380)

## 1. Architectural Vision & System Invariants

Standalone single-PR fix programme for **`cblabs-org/esp32-app-foundation#380`** (`https://github.com/cblabs-org/esp32-app-foundation/issues/380`) on `main` @ `4513fcc640f0007a7a6c27b2b50b678cf4d82af0`, keeping `prog-u8g2gl-display` (`PR-380..PR-384`) completely untouched.

### Invariants
1. **Default-Open Standalone Behavior:** `DataManager::_networkReady` defaults to `true` so standalone unit tests and `wifiEnabled == false` apps continue dispatching immediately with zero behavior change.
2. **Fail-Closed Before WiFi/lwIP Ready:** When `wifiEnabled == true`, `Application::begin()` Step 12 MUST call `_dataManager.setNetworkReady(false)` **before** `_dataManager.begin()` spawns the worker task so `fetchUpdate()` never calls lwIP before `WifiManager::tick()` initializes `tcpip_mbox`.
3. **Preserve Queued Intent & CG-17/#146:** Early returns in `drainJobs()` and `executeLoop()` MUST execute **before** acquiring `_registryMutex` and **before** clearing `priorityRequested`. Self-healing in `CONFIGURING` remains intact whenever WiFi is connected.
4. **Teardown Safety:** `DataManager::~DataManager()` MUST unsubscribe from `WifiEvents::WIFI_CONNECTED` / `WIFI_DISCONNECTED` before `vTaskDelete(_workerTask)` so callbacks cannot race task destruction.
5. **No Side-Effects on `prog-u8g2gl-display`:** Branch `fix/pr-385-datamanager-wifi-readiness` is rooted directly on `main` (`4513fcc640f0007a7a6c27b2b50b678cf4d82af0`).

## 2. Cross-PR Contracts & Interfaces

- Single-PR programme (`PR-385`, `fix/pr-385-datamanager-wifi-readiness`, base: `main`).
- Contracts: `DataManager::setNetworkReady(bool)`, `DataManager::isNetworkReady() const`, `WifiEvents::WIFI_CONNECTED` / `WIFI_DISCONNECTED` subscription lifecycle in `setEventBus()` and `~DataManager()`.

## 3. Programme Session Log

- `2026-12-27`: Filed GitHub issue `#380` (`https://github.com/cblabs-org/esp32-app-foundation/issues/380`) from `esp32s3nano` (`v1.0.2-dev.5`) decoded lwIP bootloop backtrace. Initialized `prog-datamanager-wifi-readiness` and chartered `PR-385` off `main` @ `4513fcc640f0007a7a6c27b2b50b678cf4d82af0`.
- `2026-12-27`: `PR-385` (`fix/pr-385-datamanager-wifi-readiness`) reached **`AUDIT_APPROVED`** (Round 1: 0 blocking, 0 major, 3 non-blocking) at `c9f249f3ef473241d31a7d31382f0f7463adecf1` (audited code `WO-385.1`: `66b18b63a0d70d114a4c565153bed9b15a2b594d`). This commit updates only `PROGRAM.md`.

### `PR-385` Verification Matrix
| Check / Target | Result |
|---|---|
| `native` unit tests | `1187/1187` passed |
| `native_ha` unit tests | `1211/1211` passed |
| `esp32dev` firmware | `1,370,544 B` (`87.1%`) |
| `esp32s3nano` firmware | `1,401,104 B` (`33.4%`) |
| `sample-app esp32s3nano` firmware | `1,480,176 B` (`35.3%`) |
| `scripts/check_newlib_printf.py` | OK |
| Cold-Firewall Audit (Round 1) | `APPROVED` (0 blocking, 0 major, 3 non-blocking) |

- **Next Step:** Tag `v1.0.2-dev.6`, run live `sample-app esp32s3nano` bench verification on `/dev/cu.usbmodem101`, then push and open PR resolving `#380` with live hardware evidence.
