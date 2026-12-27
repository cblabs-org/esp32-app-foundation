---
schema_version: 1
charter:
  pr_id: PR-385
  programme_id: prog-datamanager-wifi-readiness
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
  verification_floor:
  - python3 scripts/check_newlib_printf.py
  charter_locked: true
  charter_hash: 4887a3527c8ccc7e7342b8f305ebced8ac0441f38a40515c1be01fc2b2173f70
status: AUDIT_APPROVED
approved_at: '2026-12-27T19:50:26.610120Z'
github_pr: null
work_orders:
- id: WO-385.1
  slug: wo1-wifi-readiness-gate
  title: Gate DataManager background fetches and queued jobs on WiFi readiness
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: null
---

# PR-385 — fix(DataManager): gate background fetches on WiFi readiness (Resolves #380)

## 1. PR Charter: Scope, Goals, & Non-Goals

Resolves **`cblabs-org/esp32-app-foundation#380`** (`https://github.com/cblabs-org/esp32-app-foundation/issues/380`). Rooted on `main` @ `4513fcc640f0007a7a6c27b2b50b678cf4d82af0` — completely independent of `prog-u8g2gl-display` (`PR-380..PR-384`).

### Locked Design & Goals
1. **`modules/DataManager/`:**
   - Public API: `void setNetworkReady(bool ready);` and `bool isNetworkReady() const;`.
   - Private state & callbacks: `std::atomic<bool> _networkReady{true};`, `bool _wifiSubscribed = false;`, and static `_onWifiConnected` / `_onWifiDisconnected` callbacks.
   - In `setEventBus(EventBus*)`: subscribe/unsubscribe cleanly to `WifiEvents::WIFI_CONNECTED` and `WifiEvents::WIFI_DISCONNECTED` (handle null/re-bind cleanly).
   - In `~DataManager()`: unsubscribe cleanly **before** `vTaskDelete(_workerTask)`.
   - On `false -> true` transition in `setNetworkReady(true)`: wake `_workerTask` via `xTaskNotifyGive(_workerTask)` (when `_workerTask != nullptr`).
   - Early return when `!_networkReady.load(...)` in **both** `drainJobs()` and `executeLoop()`, **before** acquiring `_registryMutex` and **before** clearing `priorityRequested`.
   - Preserves CG-17 / `#146` self-healing in `CONFIGURING` whenever WiFi is connected.
2. **`modules/Application/`:**
   - In `Application::begin()` Step 12: when `wifiEnabled == true`, call `_dataManager.setNetworkReady(false)` **before** `_dataManager.begin()`.
3. **Native Unit Tests:**
   - `test/test_unit/test_dataManager/test_main.cpp`: 5 targeted unit tests covering default-true readiness, gating `drainJobs()` and `executeLoop()` while preserving `priorityRequested`, `WifiEvents::WIFI_CONNECTED`/`WIFI_DISCONNECTED` transitions & wake behavior, `setEventBus()` re-bind/unsubscribe hygiene, and clean teardown.
   - `test/test_unit/test_application/test_application.cpp`: 2 targeted unit tests verifying `wifiEnabled == true` starts `_dataManager` with `isNetworkReady() == false` and `wifiEnabled == false` keeps `isNetworkReady() == true`.

### Explicit Non-Goals
- **DO NOT** touch `PR-380..PR-384`, `programme-u8g2gl-display/PROGRAM.md`, `sample-app/`, `modules/U8G2GLDisplay/`, or any files outside `allowed_modules`.
- **DO NOT** revert CG-17 / `#146` (`CONFIGURING` fetches remain enabled once WiFi is connected).
- **DO NOT** flash hardware, tag, or push inside `PR-385`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_test`, `pio_build`) — never raw `pio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py`
  - Plus `pio_test` (`native`: `test_dataManager`, `test_application`) and `pio_build` verification on `esp32dev` / `esp32s3nano`.

## 3. Implementation Plan & Work Order Breakdown

### Execution Wave 1 (Sequential / Single Atomic WO)
- **`WO-385.1` (`wo1-wifi-readiness-gate`)** — *complexity: `standard`*
  - **Files:** `modules/DataManager/DataManager.hpp`, `modules/DataManager/DataManager.cpp`, `modules/Application/Application.cpp`, `test/test_unit/test_dataManager/test_main.cpp`, `test/test_unit/test_application/test_application.cpp`
  - **Design Summary:**
    1. Add atomic `_networkReady` gate (default `true`) plus `setNetworkReady(bool)` / `isNetworkReady()` to `DataManager`.
    2. Subscribe/unsubscribe `WifiEvents::WIFI_CONNECTED` and `WifiEvents::WIFI_DISCONNECTED` cleanly in `DataManager::setEventBus(EventBus*)` (handling null/re-bind and partial subscribe failure safely) and unsubscribe in `~DataManager()` **before** `vTaskDelete(_workerTask)`.
    3. On `false -> true` transition in `setNetworkReady(true)`, wake `_workerTask` via `xTaskNotifyGive(_workerTask)` if non-null.
    4. Early-return in both `DataManager::drainJobs()` and `DataManager::executeLoop()` when `!_networkReady.load(std::memory_order_acquire)`, before acquiring `_registryMutex` and before clearing `r.priorityRequested`. Preserve CG-17 (`#146`) `CONFIGURING` self-healing once WiFi is connected.
    5. In `Application::begin()` Step 12, call `_dataManager.setNetworkReady(false)` when `wifiEnabled == true`, after `_dataManager.setEventBus(&_eventBus)` and before `_dataManager.begin()`.
    6. Add 5 unit tests in `test_dataManager/test_main.cpp` and 2 unit tests in `test_application/test_application.cpp`.
  - **Verification:** `python3 scripts/check_newlib_printf.py`, `pio_test` (`native`, `native_ha`), `pio_build` (`esp32dev`, `esp32s3nano`, `sample-app esp32s3nano`) + `python3 scripts/check_firmware_size.py`.

## 4. Outcome & Session Log

- `2026-12-27`: Claimed `PR-385` on `fix/pr-385-datamanager-wifi-readiness` (base `main` @ `4513fcc640f0007a7a6c27b2b50b678cf4d82af0`). Authored Part II plan and `WO-385.1` specification.
- `2026-12-27`: `WO-385.1` implemented by `pa-engineer` (`flash`) and verified by PA (`check_newlib_printf`: 0 violations; `native`: 1187/1187; `native_ha`: 1211/1211; `esp32dev`: 87.1% warn; `esp32s3nano`: 33.4% OK; `sample-app esp32s3nano`: 35.3% OK). Proceeding to Step 6A Cold-Firewall Audit (`pa-auditor`).
