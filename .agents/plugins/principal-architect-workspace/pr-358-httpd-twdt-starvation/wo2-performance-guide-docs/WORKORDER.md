---
schema_version: 1
wo_id: WO-358.2
pr_id: PR-358
title: Document httpd core affinity, task priority, and cooperative yield in performance-guide.md
complexity: mechanical
depends_on:
- WO-358.1
status: COMPLETED
allowed_files:
- docs/developer/performance-guide.md
forbidden_files:
- hardware/
- modules/
- test/
required_skills:
- framework-expert
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 976a79b3b196cc743ef8ed66c22931d73e4f772f17d31df0f6a8129041e2ab58
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: 0f41067089f2ff05b2929d3f9fec42e579b5a2e2
  files_modified:
  - docs/developer/performance-guide.md
  verification_summary: 'doc_lint.py: exit 0; check_doc_cpp_samples.py: 38 files, 224 blocks, 50 PASSED contracts, 42 PASSED samples, 0 FAILED; full PR verification_floor passed (including run_web_tests.py: 111/111 on retry after 1 transient display.spec.ts:120 flake). Note: pa wo verify skipped because untracked sibling pr-364-*/programme-* files are preserved per Chief Architect handoff.'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-358.2 — Document httpd core affinity, task priority, and cooperative yield in performance-guide.md

## 1. Role & Objective

You are a **Tier 3 Execution Worker (`pa-engineer`)** executing `WO-358.2` for `PR-358` (`Resolves #358`).
Document the new `httpd` task scheduling knobs and cooperative yielding rationale introduced in `WO-358.1` inside Section 5 of `docs/developer/performance-guide.md`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit ONLY this):**
  - `docs/developer/performance-guide.md`
- **Explicitly forbidden:**
  - Do NOT touch any source, test, header, or `sdkconfig*` file.
  - Do NOT touch `pr-364-*`, `programme-esp32dev-hardening/`, or `.memory/`.
  - Do NOT run branch/remote/PR git commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`).

## 3. Line-Item Instructions

1. Read `docs/developer/performance-guide.md` around Section 5 (`## 5. HTTP Server Stack & Deep-Stack DRAM Optimization`).
2. Add a concise subsection `### HTTP Task Affinity, Priority & Cooperative Yielding (#358)` covering:
   - The problem: ESP-IDF `HTTPD_DEFAULT_CONFIG()` defaults to `core_id = tskNO_AFFINITY` and `task_priority = tskIDLE_PRIORITY + 5` (5). On dual-core no-PSRAM boards (e.g. `esp32dev`, `CONFIG_ARDUINO_RUNNING_CORE=1`), concurrent HTTP bursts can preempt `loopTask` (CPU 1, priority 1) and starve `IDLE1` (priority 0) past the 5 s Task Watchdog timeout.
   - The overridable board knobs in `hardware/_common/board_contract.h` (with `#ifndef` fallbacks in `modules/WebServer/WebServer.hpp`), presented in a compact Markdown table:
     - `BOARD_HTTP_TASK_CORE`: default `0` on dual-core targets; `(-1)` sentinel on `CONFIG_FREERTOS_UNICORE` (mapped to `tskNO_AFFINITY` in `WebServer.cpp`).
     - `BOARD_HTTP_TASK_PRIORITY`: default `2` (`tskIDLE_PRIORITY + 2`), lowered from ESP-IDF's default `5` so HTTP remains responsive above `loopTask` (`1`) and `IDLE` (`0`) without preempting `DataManager`, `ota_worker`, or `ble_worker` (`5`).
   - HTTPS parity: `WebServerManager::begin()` applies both fields to `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd`.
   - Cooperative yield on CPU 0: `WebServer.cpp` calls `vTaskDelay(1)` (1 ms at `CONFIG_FREERTOS_HZ=1000`, guarded by `#ifdef ESP_PLATFORM`) after serving static gzip assets (including consumer branding assets) and after releasing `activeHighMemRequests` on `/` and `/api/system` so pinning `httpd` to CPU 0 cannot shift starvation to `IDLE0`. Explicitly note that `taskYIELD()` only switches to equal-or-higher priority tasks and would never schedule `IDLE0`.
   - Watchdog integrity note: `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` remain enabled; TWDT is never disabled or lengthened to mask stalls.
3. Keep all C++ code snippets (if any) compliant with `scripts/check_doc_cpp_samples.py` and all links/headings compliant with `scripts/doc_lint.py`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` and verify exit 0.
2. Stage ONLY `docs/developer/performance-guide.md` + this `WORKORDER.md` (after updating Part II `status` and `## Completion Report`), commit on the current branch (`pr-358-httpd-twdt-starvation/wo2-performance-guide-docs`), and report the commit SHA, changed lines, and verification output in your Completion Report and `send_message` back to the PA.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Files modified (strict boundary box):**
  - `docs/developer/performance-guide.md` (+15 lines) — added `### HTTP Task Affinity, Priority & Cooperative Yielding (#358)` in Section 5 documenting the ESP-IDF `HTTPD_DEFAULT_CONFIG()` starvation root cause, the overridable `BOARD_HTTP_TASK_CORE` / `BOARD_HTTP_TASK_PRIORITY` table, HTTPS config parity across `_httpServer.config` / `_httpsServer->config` / `_httpsServer->ssl_config.httpd`, `yieldAfterHttpResponse()` (`vTaskDelay(1)` vs `taskYIELD()`), and TWDT integrity (`CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0/1=y`).
- **Verification run:**
  - `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` → exit `0`
    - `doc_lint.py`: exit `0` (0 errors)
    - `check_doc_cpp_samples.py`: `Scanned files: 38`, `Total C++ blocks: 224`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 132 SKIPPED`, `Failed blocks: 0 FAILED`, `Elapsed time: 9.10s`.
- **Commit:** See `git log -1` on `pr-358-httpd-twdt-starvation/wo2-performance-guide-docs` (trailer `PA-WorkOrder: WO-358.2`).
