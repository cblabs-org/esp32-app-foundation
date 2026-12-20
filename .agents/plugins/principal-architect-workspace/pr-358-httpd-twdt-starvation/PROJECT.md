---
schema_version: 1
charter:
  pr_id: PR-358
  programme_id: prog-esp32dev-hardening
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
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: d1ac04492eb582169adcca3bddf72c79599c7c2525affeb159745910fa3ed8e7
status: AUDIT_APPROVED
approved_at: '2026-12-19T23:59:58.122225Z'
github_pr: null
work_orders:
- id: WO-358.1
  slug: wo1-httpd-affinity-and-yield
  title: Pin httpd to CPU 0 at prio 2, add unicore guard, cooperative yield, and unit
    tests
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 7669f463a08ee2050d6acca443ecef133868130c
- id: WO-358.2
  slug: wo2-performance-guide-docs
  title: Document httpd core affinity, task priority, and cooperative yield in performance-guide.md
  complexity: mechanical
  status: COMPLETED
  attempts: 1
  commit_sha: 0f41067089f2ff05b2929d3f9fec42e579b5a2e2
---

# PR-358 — fix(webserver): prevent IDLE1 TWDT starvation under concurrent HTTP load (Resolves #358)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issue Resolved:** `#358` (TWDT reboot `IDLE1` starved under 4 concurrent HTTP clients on `esp32dev`).

### Goals
1. **Fix `httpd` task affinity & priority in `WebServer.cpp`:**
   - Root cause verified on `main`: `U8G2DisplayModule::_renderCurrentBoard()` takes **no mutex** and already calls `vTaskDelay(1)`. `WebServer.cpp` never sets `core_id` or `task_priority`, so ESP-IDF `HTTPD_DEFAULT_CONFIG()` leaves `httpd` at `task_priority = 5` and `core_id = tskNO_AFFINITY`, preempting `loopTask` (CPU 1, prio 1) and starving `IDLE1` (prio 0).
   - Add overridable defaults in `hardware/_common/board_contract.h`:
     - `BOARD_HTTP_TASK_CORE` (default `0` on dual-core ESP32, `tskNO_AFFINITY` only on single-core)
     - `BOARD_HTTP_TASK_PRIORITY` (lowered below default `5`, e.g. `tskIDLE_PRIORITY + 2` or `3`)
   - Apply both on `_httpServer.config` AND `_httpsServer->ssl_config.httpd` (+ `_httpsServer->config`).
   - Add cooperative yield (`vTaskDelay(1)` / `taskYIELD()` — evaluate best minimal yield) on heavy asset serving (`serveGzipAsset` / `/`) so pinning `httpd` to CPU 0 does **not** shift starvation to `IDLE0`.
2. **Keep TWDT intact:** `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` MUST remain enabled.
3. **Tests & Docs:**
   - Add native unit test coverage in `test/test_unit/test_webServer/` asserting `httpd` `core_id` and `task_priority` configuration (and HTTPS mirror parity).
   - Document the tuning knobs and rationale in `docs/developer/performance-guide.md`.

### Non-Goals
- Do NOT touch `modules/U8G2Display/` (escalate to Chief Architect if hardware soak proves a separate display issue remains after `httpd` tuning).
- Do NOT modify `sdkconfig.defaults` to disable or lengthen TWDT.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Single-core safety:** Guard `core_id = 0` properly (`#if CONFIG_FREERTOS_UNICORE` / `tskNO_AFFINITY` fallback if needed) so future C3/C6 targets still compile cleanly.
- **Native + Hardware verification:** Native `pio_test` (`test_webServer`) via MCP tool; **graduation requires** running `tmp/esp32dev-assess/stress.py` (2/4/6 concurrent clients) on physical `esp32dev` (and S3 if attached) confirming zero TWDT aborts on both CPU 0 and CPU 1.
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

### Root Cause & Design Decisions
- On `esp32dev` (dual-core ESP32-D0WD-V3, no PSRAM, `CONFIG_ARDUINO_RUNNING_CORE=1`, `CONFIG_FREERTOS_HZ=1000`), `WebServerManager::begin()` never overrides `httpd_config_t::core_id` or `httpd_config_t::task_priority`. ESP-IDF `HTTPD_DEFAULT_CONFIG()` defaults to `core_id = tskNO_AFFINITY` and `task_priority = tskIDLE_PRIORITY + 5` (5).
- Under 4 concurrent HTTP clients (`GET /`, `/api/system`, `/api/wifi/status`), `httpd` preempts `loopTask` (CPU 1, prio 1) and starves `IDLE1` (prio 0) past `CONFIG_ESP_TASK_WDT_TIMEOUT_S=5`, triggering a Task Watchdog reboot.
- **`modules/U8G2Display/` is intentionally untouched** (per Charter Non-Goals; `_renderCurrentBoard()` takes no mutex and already yields). `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` remain untouched.
- **Board-overridable tuning knobs:**
  - `BOARD_HTTP_TASK_CORE` in `hardware/_common/board_contract.h` (mirrored as `#ifndef` fallback in `modules/WebServer/WebServer.hpp`): default `0` on dual-core targets, `(-1)` sentinel on `CONFIG_FREERTOS_UNICORE` (mapped to `tskNO_AFFINITY` in `WebServer.cpp` so `board_contract.h` stays free of FreeRTOS header dependencies). `board_contract.h` includes `sdkconfig.h` via `#if __has_include("sdkconfig.h")` so `CONFIG_FREERTOS_UNICORE` is visible before the guard.
  - `BOARD_HTTP_TASK_PRIORITY`: default `2` (`tskIDLE_PRIORITY + 2`), lowered from ESP-IDF's default `5`. Keeps HTTP responsive above `loopTask` (`1`) and `IDLE0`/`IDLE1` (`0`) without preempting `DataManager`/`ota_worker`/`ble_worker` (`5`).
  - Applied on `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` in `WebServerManager::begin()` (with an additional `#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE` guard mapping `httpCoreId = tskNO_AFFINITY`).
- **Preventing `IDLE0` starvation on CPU 0:**
  - Pinning `httpd` (prio `2`) to CPU 0 means back-to-back requests could shift starvation to `IDLE0` (prio `0`).
  - **Crucial FreeRTOS invariant:** `taskYIELD()` only yields to equal-or-higher priority tasks and can **never** run `IDLE0`. Use `vTaskDelay(1)` (1 ms at `CONFIG_FREERTOS_HZ=1000`) guarded by `#ifdef ESP_PLATFORM` (note: native stub `vTaskDelay()` throws `StubTaskYieldException`).
  - Add file-local `yieldAfterHttpResponse()` and `serveGzipAssetWithYield()` helpers in `modules/WebServer/WebServer.cpp` (keeping `include/utils/serveGzipAsset.hpp` untouched since it is outside `charter.allowed_modules`). Call `yieldAfterHttpResponse()` after all gzip static asset responses (built-in portal JS/CSS + consumer branding assets) and **after** `activeHighMemRequests--` on `/` and `/api/system`.

### Work Order Decomposition

| WO ID | Slug | Complexity | Depends On | Allowed Files | Verification |
|---|---|---|---|---|---|
| `WO-358.1` | `wo1-httpd-affinity-and-yield` | `standard` | — | `hardware/_common/board_contract.h`, `modules/WebServer/WebServer.hpp`, `modules/WebServer/WebServer.cpp`, `test/stubs/platform/freertos/task.h`, `test/stubs/platform/PsychicHttp.h`, `test/test_unit/test_webServer/test_webServer.cpp` | PA runs `pio_test(native, filter="test_unit/test_webServer")` + `pio_build(esp32dev)` + `check_newlib_printf.py` + `pytest` |
| `WO-358.2` | `wo2-performance-guide-docs` | `mechanical` | `WO-358.1` | `docs/developer/performance-guide.md` | `doc_lint.py` + `check_doc_cpp_samples.py` |

### Verification & Hardware Gate Notes
- `pa-engineer` does not have `pio_test` MCP access; the Tier 2 PA runs `pio_test(environment="native", filter="test_unit/test_webServer")` (confirming non-zero test count in `.pio-mcp-workspace/logs/test/latest-test.log`) and `pio_build(environment="esp32dev")` (compile check only, no flash) after `WO-358.1`, plus the full `verification_floor` (`check_newlib_printf.py`, `python3.13 -m pytest scripts/tests/`, `doc_lint.py`, `check_doc_cpp_samples.py`, `run_web_tests.py`) before Step 6A Cold-Firewall Audit.
- Final human merge / graduation requires physical `esp32dev` soak verification via `tmp/esp32dev-assess/stress.py` (2/4/6 concurrent clients, zero TWDT aborts on CPU 0 and CPU 1).

## 4. Outcome & Session Log

- `2026-12-19`: Claimed `PR-358` on `feat/pr-358-httpd-twdt-starvation` (base `8ff36e65`). Restored historical `pr-144..pr-341` files auto-rewritten by `pa pr claim`. Authored Part II implementation plan and Work Orders `WO-358.1` and `WO-358.2`.
- `2026-12-19`: Ran `pa-critic` pre-approval review (`REVISE` — 3 findings: `task.h` macro typedef order, explicit `PsychicHttp.h` include, `**/sdkconfig*` forbidden glob); resolved all 3 and approved plan (`efd15623`).
- `2026-12-20`: `WO-358.1` completed (`7669f463`). Verified by PA via `pio_test(native, test_unit/test_webServer)` (**37/37 passed** in 3.437s) and `pio_build(esp32dev)` (**succeeded**, RAM 59260 B, Flash 1368111 B). `pa wo verify` scope check blocked by untracked sibling `pr-364-*` / `programme-*` files (preserved per Chief Architect handoff); recorded `receipt_id: null` honestly.
- `2026-12-20`: `WO-358.2` completed (`0f410670`). Full `verification_floor` passed: `check_newlib_printf.py` (`0` violations), `python3.13 -m pytest scripts/tests/` (`233 passed` in 1.94s), `doc_lint.py` (exit `0`), `check_doc_cpp_samples.py` (`50` contracts + `42` samples PASSED, `0` FAILED), `run_web_tests.py` (`111 passed` on retry after 1 transient `display.spec.ts:120` slider flake).
- `2026-12-20`: Step 6A Cold-Firewall Audit Round 1 (`pa-auditor`) on `9e19833ff1f14e7e395dbb6c8b263d9c5a9c85aa`: **`APPROVED`** (0 blocking findings, 5 non-blocking notes recorded in `AUDIT-round-1.md`). Physical `esp32dev` soak (`tmp/esp32dev-assess/stress.py`) remains a mandatory human graduation/merge gate.
