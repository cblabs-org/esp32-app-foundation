---
schema_version: 1
pr_id: PR-363
github_pr: null
audit_round: 1
head_sha: eca82b682cef87b89047d3b41be3cffe026c13c6
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-363 round=1 head_sha=eca82b682cef87b89047d3b41be3cffe026c13c6 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-363 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 0 non-blocking)



## 1. Audit Scorecard

- **PR:** `PR-363`
- **Round:** 1
- **Evaluated HEAD:** `eca82b682cef87b89047d3b41be3cffe026c13c6`
- **Base:** `main` @ `8ff36e65`
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`

| Axis | Result | Summary |
|---|---|---|
| `spec_alignment` | PASS | Full compliance with locked PR Charter (`WO-363.1`, `WO-363.2`) and all Non-Goals. |
| `invariants` | PASS | Wrap-safe `millis()` subtraction, newlib-nano safe printf, null-safe name compare, `Configuring -> Running` reset, deferred `pyserial` import. |
| `edge_cases` | PASS | Null gate names, 32-bit wrap-around, regression/clear transitions, unknown reset mode, `ImportError`/`ModuleNotFoundError`, `SerialException`, invalid UTF-8 all handled cleanly. |
| `test_quality` | PASS | 4 public-API GTest cases (`66/66` native recorded) and 18 pytest cases (`251/251` scripts suite verified). No vacuous assertions. |
| `scope_hygiene` | PASS | Strictly inside `charter.allowed_modules`; zero secrets/UB; honest `receipt_id: null` due to pre-existing untracked PA files. |



## 2. Findings

_No blocking or non-blocking findings._



## 3. Detailed Review Notes

1. **`WO-363.1` — Precondition Log Deduplication (`modules/Application/Application.{hpp,cpp}`, `test/test_unit/test_application/test_application.cpp`):**
   - `Application.hpp:604-611`: Adds `PRECONDITION_LOG_REMINDER_MS = 60000` and `_hasLoggedPrecondition`, `_lastLoggedPreconditionGate`, `_lastLoggedPreconditionCause`, `_lastLoggedPreconditionSeverity`, `_lastLoggedPreconditionRegression`, `_lastLoggedPreconditionMs`.
   - `Application.cpp:442-454`: Untouched per Charter Non-Goal.
   - `Application.cpp:459-460`: Resets `_hasLoggedPrecondition = false` and `_lastLoggedPreconditionGate = nullptr` on `Configuring -> Running` so a subsequent return to `Configuring` logs immediately even within 60 s.
   - `Application.cpp:829-859`: `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload)` remains unconditional and unchanged. Only `ESP_LOGI(TAG, "Precondition unsatisfied: ...")` is gated on `stateChanged || reminderDue`. `nameChanged` short-circuits pointer equality and null pointers before `strcmp`. `reminderDue` uses wrap-safe unsigned subtraction `static_cast<uint32_t>(nowMs - _lastLoggedPreconditionMs) >= PRECONDITION_LOG_REMINDER_MS`. Format string uses newlib-nano-safe `%s`/`%d` with null-safe `blocking->name ? blocking->name : "(null)"`.
   - `test_application.cpp:1254-1565`: `ApplicationPreconditionLogDedupTest` tests suppression with 9/9 `APP_CONFIGURING` publishes, 60 s reminder boundary (`59500`/`60000`/`+1000`), wrap-around boundary (`0xFFFFF000u` -> `0x0000D86Bu` `59499 ms` -> `0x0000DA60u` `60000 ms` -> `0x0000DE48u` `+1000 ms`), cause transition, gate name transition (`GateA` -> `GateB`), regression (`Configuring -> Running -> Configuring`), `isRegression` `true -> false`, and repeat suppression. Clean `SetUp()`/`TearDown()` state restoration.

2. **`WO-363.2` — Reset Modes & `pyserial` Hint (`scripts/read_boot_log.py`, `scripts/tests/test_read_boot_log.py`):**
   - Top-level `import serial` removed; deferred into `main()` after `parser.parse_args(argv)` so `--help` works without `pyserial`.
   - `detect_reset_mode(port)`: case-insensitive match for `"usbserial"` or `"wchusbserial"` -> `"classic"`, else `"usb-cdc"` (exact match to locked Charter; note for future cross-platform follow-up outside this PR: Linux CP210x/CH340 bridges enumerate as `/dev/ttyUSB*`).
   - `open_serial()` sets `port`, `baudrate`, `timeout=1`, `dtr=False`, `rts=False` before `ser.open()` for `"classic"`, and calls `Serial(port, baud, timeout=1)` otherwise.
   - `reset_target()` executes verified `"classic"` pulse (`dtr=False`, `rts=True`, `sleep(0.2)`, `rts=False`), preserves `"usb-cdc"` sequence verbatim, no-ops `"none"`, and raises `ValueError` for unsupported modes.
   - Catches `ImportError` (covering `ModuleNotFoundError`) with `pip install pyserial` on `stderr` (exit `1`), catches `serial.SerialException` on `open_serial()` (exit `1`), and preserves `readline()` loop with `utf-8` `errors="replace"`.
   - `scripts/tests/test_read_boot_log.py` (18 tests) follows repo Apache-2.0 header and `sys.path.insert(0, SCRIPTS)` style and verifies all paths with mocked `serial`, `time.sleep`, and `time.time`.

3. **Verification Observed on HEAD (`eca82b682cef87b89047d3b41be3cffe026c13c6`):**
   - Independently executed:
     - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
     - `python3.13 -m pytest scripts/tests/test_read_boot_log.py -v`: `18 passed in 0.01s`
     - `python3.13 -m pytest scripts/tests/ -q`: `251 passed in 2.00s`
     - `python3 scripts/doc_lint.py`: exit 0
     - `python3 scripts/check_doc_cpp_samples.py`: `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Failed blocks: 0 FAILED`
   - Recorded native test run (raw `pio` CLI not invoked by auditor): `pio_test(environment: "native", filter: "test_unit/test_application")`: `66 test cases: 66 succeeded in 00:00:05.502`.

4. **Scope Hygiene & Receipt Notes:**
   - Committed diff `main..HEAD` touches only `.agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md` plus the 5 files inside `charter.allowed_modules`.
   - Both WO completion reports honestly record `receipt_id: null` because pre-existing untracked sibling PA workspace files (`pr-362-tickable-names-and-budgets/`, `programme-esp32dev-hardening/`, `wo1-precondition-log-dedup/`, `wo2-read-boot-log-reset-modes/`) caused `pa wo verify` scope hygiene check to exit 1.
