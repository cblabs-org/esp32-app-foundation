---
schema_version: 1
charter:
  pr_id: PR-363
  programme_id: prog-esp32dev-hardening
  slug: pr-363-dx-and-log-noise
  title: 'fix(app,scripts): deduplicate precondition unsatisfied logs and add classic
    devkit reset mode (Resolves #363, #366)'
  branch: feat/pr-363-dx-and-log-noise
  base_branch: main
  depends_on: []
  allowed_modules:
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - test/test_unit/test_application/
  - scripts/read_boot_log.py
  - scripts/tests/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  charter_locked: true
  charter_hash: 7c3afaba2afb12e37fe8c8f6775e30e09d78fbda27395bd4e0d6b2cdc1e02999
status: STAGED_FOR_AUDIT
approved_at: '2026-12-20T10:13:18.397813Z'
github_pr: null
work_orders:
- id: WO-363.1
  slug: wo1-precondition-log-dedup
  title: Deduplicate Application precondition unsatisfied logs (#363)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 8add03a2347fee343ad65adbe354e81c67dea1dd
- id: WO-363.2
  slug: wo2-read-boot-log-reset-modes
  title: Add --reset modes and pyserial hint to scripts/read_boot_log.py (#366)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: ed3dad7a2dbc7c03df64b3f8424d52e6ce1af48c
---

# PR-363 — fix(app,scripts): deduplicate precondition unsatisfied logs and add classic devkit reset mode (Resolves #363, #366)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issues Resolved:** `#363` (precondition log spam every 500 ms in setup mode), `#366` (`scripts/read_boot_log.py` leaves classic CP210x/CH340 devkits in download mode).

*(Note: Both were previously T1 in `bug-fixer`, which flipped them to `bug-fixer:human:needs-intervention` due to plugin CSRF blockage; absorbed into `prog-esp32dev-hardening`.)*

### Goals
1. **Deduplicate precondition logs (`#363`):**
   - In `Application::_publishConfiguringEvent()` (`modules/Application/Application.cpp:828`), keep `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload)` **unchanged**.
   - Log `ESP_LOGI(TAG, "Precondition unsatisfied: ...")` only when the blocking precondition name, cause, severity, or `isRegression` changes, **or** after a slow reminder interval (e.g. `60000 ms`).
   - Add native unit test coverage in `test/test_unit/test_application/` verifying repeated identical calls suppress log/state chatter while transitions and 60 s reminders emit.
2. **Fix classic devkit reset in `scripts/read_boot_log.py` (`#366`):**
   - Add `--reset {classic,usb-cdc,none}` (auto-selecting `classic` for `usbserial`/`wchusbserial` ports, preserving current `usb-cdc` sequence for `usbmodem` ports).
   - Verified `classic` sequence: open with `dtr=False, rts=False`, set `rts=True` (EN low, IO0 high) for 200 ms, then `rts=False` to release into `SPI_FAST_FLASH_BOOT`.
   - Catch `ImportError`/`ModuleNotFoundError` for `serial` and print a clear `pip install pyserial` hint on stderr with exit code 1.
   - Add unit tests in `scripts/tests/` mocking `serial.Serial` to verify all 3 reset modes, auto-detection by port name, and missing-pyserial error message.

### Non-Goals
- Do NOT touch `ITickable` or tick budget warnings (`PR-362`).
- Do NOT alter `APP_CONFIGURING` EventBus payload or publish cadence.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Stacking note:** `PR-362` stacks on `feat/pr-363-dx-and-log-noise` because both touch `modules/Application/`.
- **Native/host tests:** Run `pio_test(environment: "native", filter: "test_unit/test_application")` via MCP tool (confirm non-zero test count) and `python3.13 -m pytest scripts/tests/`.
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

Two disjoint, single-writer Work Orders (Wave 1, parallel-safe — zero overlapping `allowed_files`):

| WO | Slug | Issue | Complexity | Allowed Files | Verification |
|---|---|---|---|---|---|
| `WO-363.1` | `wo1-precondition-log-dedup` | `#363` | `standard` (`flash`) | `modules/Application/Application.hpp`, `modules/Application/Application.cpp`, `test/test_unit/test_application/test_application.cpp` | Host script gates + PA MCP `pio_test(environment: "native", filter: "test_unit/test_application")` |
| `WO-363.2` | `wo2-read-boot-log-reset-modes` | `#366` | `standard` (`flash`) | `scripts/read_boot_log.py`, `scripts/tests/test_read_boot_log.py` | `python3.13 -m pytest scripts/tests/test_read_boot_log.py` |

### Key Design Notes
- **`WO-363.1` root-cause observation:** In `Application::tick()` (`modules/Application/Application.cpp:442-454`), AP mode sets `_deviceIPBuf` to `"192.168.4.1"` while `WiFi.localIP()` returns `0.0.0.0`, so `tick()` calls `_publishConfiguringEvent(false)` every 500 ms indefinitely. Per Charter Non-Goal, `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload)` and lines 442–454 remain unchanged; deduplication is placed cleanly inside `_publishConfiguringEvent()` with a 60 000 ms wrap-safe reminder interval and state reset when transitioning `Configuring → Running`.
- **`WO-363.2` reset handling:** Defer `import serial` into `main()` so `--help` works without `pyserial` and missing `pyserial` prints a `pip install pyserial` hint to `stderr` with exit code `1`. Open `classic` ports with `dtr=False, rts=False` *before* `ser.open()`, pulse `rts=True` (EN low, IO0 high) for 200 ms, then release `rts=False`. Auto-detect `usbserial`/`wchusbserial` (case-insensitive) → `classic`; default everything else (including `usbmodem`) → `usb-cdc`. Preserve `usb-cdc` sequence verbatim; `none` skips all DTR/RTS toggling.

### Execution & Audit Plan
1. Pre-approval adversarial review via `pa-critic`.
2. Lock `spec_hash` via `pa pr approve-plan PR-363`.
3. Execute `WO-363.1` and `WO-363.2` sequentially on `feat/pr-363-dx-and-log-noise` (or isolated branches cherry-picked cleanly — sequential keeps single working tree simple and avoids `pa`/`.memory/` conflicts with `pio_test`).
4. Run full verification floor (`python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`) plus `pio_test(environment: "native", filter: "test_unit/test_application")`.
5. Run Step 6A Cold-Firewall Audit (`pa-auditor`) until `APPROVED`. Do **not** graduate or merge; report back to Tier 1 Chief Architect.

## 4. Outcome & Session Log

- `2026-12-20`: Claimed `PR-363` on `feat/pr-363-dx-and-log-noise` (base `main` @ `8ff36e65`). Restored auto-rewritten historical `pr-144..pr-341` files. Authored Part II decomposition (`WO-363.1`, `WO-363.2`).
