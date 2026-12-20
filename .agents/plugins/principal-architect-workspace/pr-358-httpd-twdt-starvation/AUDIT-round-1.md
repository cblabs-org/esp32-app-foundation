# AuditReport — PR-358 (Step 6A Round 1)

- **PR:** `PR-358` (`fix(webserver): prevent IDLE1 TWDT starvation under concurrent HTTP load (Resolves #358)`)
- **Programme:** `prog-esp32dev-hardening`
- **Branch:** `feat/pr-358-httpd-twdt-starvation`
- **Base (`main`):** `8ff36e657530f417efe9e25c5f70b54fdd6fd697`
- **Audited `HEAD` SHA:** `9e19833ff1f14e7e395dbb6c8b263d9c5a9c85aa`
- **Verdict:** `APPROVED` (0 blocking findings; 5 non-blocking / gate notes)

## 5-Axis Evaluation

| Axis | Result | Summary |
| :--- | :--- | :--- |
| `correctness` | `PASS` | `BOARD_HTTP_TASK_CORE` (`0` dual-core / `(-1)` unicore sentinel -> `tskNO_AFFINITY`) and `BOARD_HTTP_TASK_PRIORITY` (`2`, below default `5`) wired onto `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd`; `vTaskDelay(1)` under `#ifdef ESP_PLATFORM` called via `serveGzipAssetWithYield()` and strictly after `activeHighMemRequests--` on `/` and `/api/system`; `%d`/`%u` newlib-nano safe. |
| `architecture_charter` | `PASS` | All 7 changed source/test/doc files strictly inside `charter.allowed_modules`. `modules/U8G2Display/`, `include/utils/serveGzipAsset.hpp`, and all `sdkconfig*` files (`CHECK_IDLE_TASK_CPU0`, `CHECK_IDLE_TASK_CPU1`) untouched. No `.memory/` churn in `main..HEAD`. |
| `tests_verification` | `PASS` | Native stubs mirror ESP-IDF `HTTPD_DEFAULT_CONFIG()` (`task_priority = 5`, `core_id = tskNO_AFFINITY`) without typedef-order traps. `native:test_unit/test_webServer`: **37/37 passed** (`00:00:03.437`). `esp32dev` build: **SUCCESS** (`RAM 59260 B`, `Flash 1368111 B`). `verification_floor`: `check_newlib_printf.py` (`0` violations), `python3.13 -m pytest scripts/tests/` (`233 passed`), `doc_lint.py` (exit `0`), `check_doc_cpp_samples.py` (`50` contracts + `42` samples PASSED, `0` FAILED), `run_web_tests.py` (`111 passed` on retry after 1 transient `display.spec.ts:120` flake). |
| `security_safety` | `PASS` | `httpd` stack remains internal DRAM (no `task_caps` change); TWDT checks remain enabled on CPU 0 and CPU 1; `CONFIG_FREERTOS_UNICORE` safely maps to `tskNO_AFFINITY`. |
| `docs_hygiene` | `PASS` | `docs/developer/performance-guide.md:323-336` matches exact macros, defaults, HTTPS parity, `vTaskDelay(1)` vs `taskYIELD()` rationale, worker task priorities (`5`), and TWDT integrity note. |

## Non-Blocking Notes & Mandatory Merge Gate

- **`NB-1`:** Recorded exact verified audited SHA `9e19833ff1f14e7e395dbb6c8b263d9c5a9c85aa`.
- **`NB-2` (Physical Hardware Gate):** Because `vTaskDelay(1)` is `#ifdef ESP_PLATFORM`, host tests confirm non-throwing execution rather than yield invocation count. **Physical `esp32dev` soak (`tmp/esp32dev-assess/stress.py`, 2/4/6 concurrent clients, zero TWDT aborts on CPU 0 & CPU 1) remains a mandatory human graduation/merge gate.**
- **`NB-3`:** `receipt_id: null` honestly documented because `pa wo verify` scope hygiene blocked on untracked sibling `pr-364-*` / `programme-*` files preserved per Chief Architect handoff.
- **`NB-4`:** `.memory/` dirty files are pre-existing Stop-hook churn outside `main..HEAD`; `esp32dev` build log line 32 shows pre-existing `Flash memory size mismatch detected. Expected 4MB, found 2MB!` unrelated to `PR-358`.
- **`NB-5`:** `serveGzipAssetWithYield()` also yields 1 tick after `304 Not Modified` / error paths (conservative and harmless).
