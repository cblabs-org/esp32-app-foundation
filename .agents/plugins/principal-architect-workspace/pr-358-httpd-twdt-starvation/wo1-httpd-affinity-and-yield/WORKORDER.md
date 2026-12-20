---
schema_version: 1
wo_id: WO-358.1
pr_id: PR-358
title: Pin httpd to CPU 0 at prio 2, add unicore guard, cooperative yield, and unit
  tests
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- hardware/_common/board_contract.h
- modules/WebServer/WebServer.hpp
- modules/WebServer/WebServer.cpp
- test/stubs/platform/freertos/task.h
- test/stubs/platform/PsychicHttp.h
- test/test_unit/test_webServer/test_webServer.cpp
forbidden_files:
- include/utils/serveGzipAsset.hpp
- modules/U8G2Display/
- '**/sdkconfig*'
- sdkconfig*
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3.13 -m pytest
  scripts/tests/
max_attempts: 5
max_structural_failures: 2
spec_hash: 0b6ea35fd02610000960f6253efba1f055b82020c252c787ff8193b41abc4076
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: 7669f463a08ee2050d6acca443ecef133868130c
  files_modified:
  - hardware/_common/board_contract.h
  - modules/WebServer/WebServer.hpp
  - modules/WebServer/WebServer.cpp
  - test/stubs/platform/freertos/task.h
  - test/stubs/platform/PsychicHttp.h
  - test/test_unit/test_webServer/test_webServer.cpp
  verification_summary: 'check_newlib_printf.py: OK (0 violations); python3.13 -m pytest scripts/tests/: 233 passed in 1.87s; PA pio_test(native, test_unit/test_webServer): 37/37 passed in 3.437s; PA pio_build(esp32dev): succeeded (RAM 59260 B, Flash 1368111 B). Note: pa wo verify skipped because untracked sibling pr-364-*/programme-* files are preserved per Chief Architect handoff.'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made:
  - Used (-1) sentinel for BOARD_HTTP_TASK_CORE on CONFIG_FREERTOS_UNICORE to keep board_contract.h FreeRTOS-header-free
  - Used vTaskDelay(1) instead of taskYIELD() so IDLE0 (prio 0) is scheduled on CPU 0
  dead_ends: []
---

# WO-358.1 — Pin httpd to CPU 0 at prio 2, add unicore guard, cooperative yield, and unit tests

## 1. Role & Objective

You are a **Tier 3 Execution Worker (`pa-engineer`)** executing `WO-358.1` for `PR-358` (`Resolves #358`).
Fix `IDLE1` Task Watchdog starvation under concurrent HTTP load on dual-core no-PSRAM boards (e.g. `esp32dev`) by:
1. Adding overridable `BOARD_HTTP_TASK_CORE` and `BOARD_HTTP_TASK_PRIORITY` defaults in `hardware/_common/board_contract.h` (mirrored as `#ifndef` fallbacks in `modules/WebServer/WebServer.hpp`).
2. Applying both `core_id` and `task_priority` (with `CONFIG_FREERTOS_UNICORE` safety) to `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` in `WebServerManager::begin()`.
3. Adding a cooperative `vTaskDelay(1)` yield (`#ifdef ESP_PLATFORM`) after serving heavy responses (`/`, static gzip assets, consumer branding assets, and `/api/system`) so pinning `httpd` to CPU 0 cannot shift starvation to `IDLE0`.
4. Extending native stubs (`test/stubs/platform/freertos/task.h`, `test/stubs/platform/PsychicHttp.h`) and adding unit tests in `test/test_unit/test_webServer/test_webServer.cpp`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit ONLY these):**
  - `hardware/_common/board_contract.h`
  - `modules/WebServer/WebServer.hpp`
  - `modules/WebServer/WebServer.cpp`
  - `test/stubs/platform/freertos/task.h`
  - `test/stubs/platform/PsychicHttp.h`
  - `test/test_unit/test_webServer/test_webServer.cpp`
- **Explicitly forbidden:**
  - Do NOT modify `include/utils/serveGzipAsset.hpp` (outside `PR-358` charter).
  - Do NOT modify `modules/U8G2Display/` or any `sdkconfig*` file (`CHECK_IDLE_TASK_CPU0` and `CHECK_IDLE_TASK_CPU1` must stay enabled).
  - Do NOT touch `pr-364-*`, `programme-esp32dev-hardening/`, or `.memory/`.
  - Do NOT run branch/remote/PR git commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`).
  - Do NOT run raw `pio` / `platformio` / `esptool` CLI commands (`04-mcp-tooling.md`). The PA will run `pio_test` (`native`, `test_unit/test_webServer`) and `pio_build` (`esp32dev`) via MCP after you finish.
- **Native test stub safety:** `test/stubs/platform/freertos/task.h` implements `vTaskDelay()` by throwing `StubTaskYieldException`. Always guard `vTaskDelay(1)` with `#ifdef ESP_PLATFORM`.
- **High-mem guard ordering:** In `/` and `/api/system`, call `yieldAfterHttpResponse()` **after** `activeHighMemRequests--` so the high-memory slot is released before blocking for 1 tick.
- **Task stack safety:** Keep `httpd` task stack in internal DRAM (do NOT set `task_caps`).

## 3. Line-Item Instructions

1. **`hardware/_common/board_contract.h`:**
   - Near the top of `// ── WebServer Configuration Fallbacks ───`, ensure `sdkconfig.h` is pulled in when present:
     ```cpp
     #if __has_include("sdkconfig.h")
     #include "sdkconfig.h"
     #endif
     ```
   - Right after `BOARD_HTTPS_MAX_OPEN_SOCKETS`, add:
     ```cpp
     #ifndef BOARD_HTTP_TASK_CORE
     #if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
     #define BOARD_HTTP_TASK_CORE (-1)           // single-core sentinel: mapped to tskNO_AFFINITY in WebServer.cpp
     #else
     #define BOARD_HTTP_TASK_CORE 0              // pin httpd to CPU 0 so loopTask (CPU 1) and IDLE1 stay unstarved
     #endif
     #endif

     #ifndef BOARD_HTTP_TASK_PRIORITY
     #define BOARD_HTTP_TASK_PRIORITY 2          // tskIDLE_PRIORITY + 2 (below ESP-IDF default 5 and worker tasks at 5)
     #endif
     ```
   - Keep `board_contract.h` free of FreeRTOS header includes (use integer sentinel `(-1)` instead of `tskNO_AFFINITY` so pure-C++/host headers stay decoupled).

2. **`modules/WebServer/WebServer.hpp`:**
   - Mirror the same `#ifndef` fallback macros right after `BOARD_HTTPS_MAX_OPEN_SOCKETS` (matching the existing pattern on lines 66–74):
     - Include `#if __has_include("sdkconfig.h") / #include "sdkconfig.h" / #endif` unconditionally before the `BOARD_HTTP_TASK_CORE` fallback (matching `board_contract.h`). Note: `board.h` already includes `board_contract.h`, so these are defensive fallbacks matching `BOARD_HTTP_STACK_SIZE` / `BOARD_HTTP_MAX_OPEN_SOCKETS` / `BOARD_HTTPS_MAX_OPEN_SOCKETS`.
     - Add Doxygen `///<` trailing comments matching the surrounding lines so `doc_lint.py` stays clean.

3. **`test/stubs/platform/freertos/task.h`:**
   - Add guarded FreeRTOS constants matching ESP-IDF (`task.h`) values without depending on `FreeRTOS.h` include order or later typedef declarations (`FreeRTOS.h` includes `task.h` before `typedef int BaseType_t;`, and `UBaseType_t` is declared near line 199 of `task.h`):
     ```cpp
     #ifndef tskIDLE_PRIORITY
     #define tskIDLE_PRIORITY ((unsigned int)0U)
     #endif
     #ifndef tskNO_AFFINITY
     #define tskNO_AFFINITY ((int)0x7FFFFFFF)
     #endif
     ```

4. **`test/stubs/platform/PsychicHttp.h`:**
   - Unambiguously add `#include "freertos/task.h"` so `tskNO_AFFINITY` is visible to `PsychicHttp.h` and consumers such as `test_webServer.cpp`.
   - Add to `struct httpd_config`:
     ```cpp
     unsigned task_priority       = 5;
     int      core_id             = tskNO_AFFINITY;
     ```
   - Mirror ESP-IDF default `HTTPD_DEFAULT_CONFIG()` values so tests actually prove `WebServerManager::begin()` actively overrides them (not passing by zero-initialization).

5. **`modules/WebServer/WebServer.cpp`:**
   - Include `"freertos/FreeRTOS.h"` and `"freertos/task.h"` right next to `esp_task_wdt.h`.
   - Inside the anonymous `namespace { ... }` (around line 158), add:
     ```cpp
     inline void yieldAfterHttpResponse() {
     #ifdef ESP_PLATFORM
         // Yield 1 FreeRTOS tick (1 ms at CONFIG_FREERTOS_HZ=1000) after heavy
         // responses so httpd pinned to CPU 0 (prio > IDLE0) cannot starve IDLE0
         // and trigger TWDT under concurrent HTTP bursts. taskYIELD() only switches
         // to equal-or-higher priority tasks and would never schedule IDLE0.
         vTaskDelay(1);
     #endif
     }

     esp_err_t serveGzipAssetWithYield(PsychicRequest* request, PsychicResponse* response,
                                       const uint8_t* data, size_t len,
                                       const char* etag, const char* mime) {
         esp_err_t err = serveGzipAsset(request, response, data, len, etag, mime);
         yieldAfterHttpResponse();
         return err;
     }
     ```
   - Update `registerConsumerGzipRoute()` to call `serveGzipAssetWithYield(...)`.
   - In `WebServerManager::begin()` where `_httpServer.config` and `_httpsServer->ssl_config.httpd` are configured:
     ```cpp
     #if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
         const BaseType_t httpCoreId = tskNO_AFFINITY;
     #else
         const BaseType_t httpCoreId = (BOARD_HTTP_TASK_CORE < 0)
             ? tskNO_AFFINITY
             : static_cast<BaseType_t>(BOARD_HTTP_TASK_CORE);
     #endif
         const unsigned httpTaskPriority = static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY);

         _httpServer.config.stack_size          = _httpStackSize;
         _httpServer.config.max_open_sockets    = static_cast<uint16_t>(budgets.httpSockets);
         _httpServer.config.core_id             = httpCoreId;
         _httpServer.config.task_priority       = httpTaskPriority;
         ...
         if (useTls && _httpsServer != nullptr) {
             _httpsServer->config.stack_size                     = _httpStackSize;
             _httpsServer->config.core_id                        = httpCoreId;
             _httpsServer->config.task_priority                  = httpTaskPriority;
             _httpsServer->ssl_config.httpd.stack_size           = _httpStackSize;
             _httpsServer->ssl_config.httpd.max_open_sockets     = static_cast<uint16_t>(budgets.httpsSockets);
             _httpsServer->ssl_config.httpd.core_id              = httpCoreId;
             _httpsServer->ssl_config.httpd.task_priority        = httpTaskPriority;
             ...
     ```
   - Update static asset routes (`/app.css`, `/app.js`, `/system.js`, `/wifi.js`, `/utils.js`, `/backup.js`, `/keys.js`, `/appconfig.js`, `/auth.js`, `/credits.js`) to call `serveGzipAssetWithYield(...)`.
   - In `/` route handler: keep `serveGzipAsset(...)` inside the `activeHighMemRequests` bracket and call `yieldAfterHttpResponse();` **immediately after** `activeHighMemRequests--;` before `return err;`.
   - In `/api/system` route handler: call `yieldAfterHttpResponse();` **immediately after** `activeHighMemRequests--;` before `return err;`.
   - Update `ESP_LOGI(TAG, "Configured socket budgets: ...")` or add a concise `ESP_LOGI` line logging `core_id` and `task_priority` (avoid `%zu` / `%llu` — use `%d` / `%u` per `check_newlib_printf.py`).

6. **`test/test_unit/test_webServer/test_webServer.cpp`:**
   - In `BeginEnablesLruPurgeAndTcpKeepAliveOnHttp` (or a new focused test `BeginConfiguresHttpdCoreAffinityAndPriority`):
     - Compute `expectedCoreId = (BOARD_HTTP_TASK_CORE < 0) ? tskNO_AFFINITY : BOARD_HTTP_TASK_CORE;` (also honoring `CONFIG_FREERTOS_UNICORE`).
     - Assert `cfg.core_id == expectedCoreId` and `cfg.task_priority == static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY)` and `EXPECT_LT(cfg.task_priority, 5u)`.
   - In `BeginTlsConfiguresSslConfigHttpdAndPort80Redirect`:
     - Assert `https.config.core_id == expectedCoreId`, `https.config.task_priority == static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY)`, `https.ssl_config.httpd.core_id == expectedCoreId`, `https.ssl_config.httpd.task_priority == static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY)`.
     - Also assert port-80 redirect server (`manager.getHttpServer().config`) has the same `core_id` and `task_priority`.
   - Add a test `HeavyAssetAndSystemRoutes_CallableWithoutYieldThrow` invoking the registered `/` and `/api/system` handlers with dummy `PsychicRequest` / `PsychicResponse` objects and confirming they return `ESP_OK` without throwing `StubTaskYieldException` and send status `200` (resetting heap caps first via `stub_reset_heap_caps()`). Include `"freertos/task.h"` explicitly in `test_webServer.cpp` as well (in addition to `PsychicHttp.h`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/` and verify exit 0.
2. Note in your Completion Report that native `pio_test` (`test_unit/test_webServer`) and `pio_build` (`esp32dev`) must be executed by the PA via MCP tools (since `pa-engineer` does not have `pio_test` MCP access).
3. Stage ONLY the 6 allowed files + this `WORKORDER.md` (after updating Part II `status` and `## Completion Report`), commit on the current branch (`pr-358-httpd-twdt-starvation/wo1-httpd-affinity-and-yield`), and report the commit SHA, changed files, and test output in your Completion Report and `send_message` back to the PA.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Files modified (strict boundary box):**
  - `hardware/_common/board_contract.h` — added `#if __has_include("sdkconfig.h")` guard and overridable `BOARD_HTTP_TASK_CORE` (`0` dual-core, `(-1)` unicore sentinel) and `BOARD_HTTP_TASK_PRIORITY` (`2`) fallbacks without FreeRTOS includes.
  - `modules/WebServer/WebServer.hpp` — mirrored `sdkconfig.h` include and `#ifndef` fallback macros with Doxygen `///<` comments.
  - `test/stubs/platform/freertos/task.h` — added guarded `tskIDLE_PRIORITY` (`((unsigned int)0U)`) and `tskNO_AFFINITY` (`((int)0x7FFFFFFF)`) constants independent of `FreeRTOS.h` typedef order.
  - `test/stubs/platform/PsychicHttp.h` — included `"freertos/task.h"` and added `task_priority = 5` and `core_id = tskNO_AFFINITY` defaults to `struct httpd_config`.
  - `modules/WebServer/WebServer.cpp` — included `"freertos/FreeRTOS.h"` and `"freertos/task.h"`; added `yieldAfterHttpResponse()` (`#ifdef ESP_PLATFORM` `vTaskDelay(1)`) and `serveGzipAssetWithYield()`; wired `core_id` and `task_priority` (with `CONFIG_FREERTOS_UNICORE` and negative-sentinel guards) on `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` plus `ESP_LOGI` telemetry; updated `registerConsumerGzipRoute()` and all 10 built-in gzip static asset routes to call `serveGzipAssetWithYield()`; called `yieldAfterHttpResponse()` immediately after `activeHighMemRequests--` on `/` and `/api/system`.
  - `test/test_unit/test_webServer/test_webServer.cpp` — included `"freertos/task.h"`; added `core_id` and `task_priority` assertions in `BeginEnablesLruPurgeAndTcpKeepAliveOnHttp` (`< 5u`) and `BeginTlsConfiguresSslConfigHttpdAndPort80Redirect` (covering `https.config`, `https.ssl_config.httpd`, and port-80 redirect server); added `HeavyAssetAndSystemRoutes_CallableWithoutYieldThrow` verifying `/`, `/app.css`, and `/api/system` return `ESP_OK` / HTTP `200` without throwing `StubTaskYieldException`.
- **Verification run:**
  - `python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/` → exit `0` (`check_newlib_printf: OK (0 violations)`, `233 passed in 1.87s`).
- **Deferred to PA (MCP tools unavailable to `pa-engineer`):**
  - `pio_test(environment="native", filter="test_unit/test_webServer")`
  - `pio_build(environment="esp32dev")`
