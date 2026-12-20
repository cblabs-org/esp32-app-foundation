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
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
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

## 4. Outcome & Session Log
