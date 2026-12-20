---
schema_version: 1
wo_id: WO-363.2
pr_id: PR-363
title: Add --reset modes and pyserial hint to scripts/read_boot_log.py (#366)
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- scripts/read_boot_log.py
- scripts/tests/test_read_boot_log.py
forbidden_files:
- modules/
- test/
required_skills: []
verification_command: python3.13 -m pytest scripts/tests/test_read_boot_log.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 7434d1fc546dda64c404db4fe66e627bb2567bd971f97628f48fbfb854d8fec7
completion:
  commit_sha: ed3dad7a2dbc7c03df64b3f8424d52e6ce1af48c
  receipt_id: null
  files_modified:
  - scripts/read_boot_log.py
  - scripts/tests/test_read_boot_log.py
  verification_summary: python3.13 -m pytest scripts/tests/test_read_boot_log.py passed
    (18 passed in 0.02s, exit 0); pa wo verify WO-363.2 failed scope hygiene due
    to pre-existing untracked sibling PA files.
---

# WO-363.2 — Add --reset modes and pyserial hint to scripts/read_boot_log.py (#366)

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing GitHub Issue `#366` inside `PR-363`.

`scripts/read_boot_log.py` currently executes a DTR/RTS reset sequence that puts classic ESP32 CP210x/CH340 devkits (standard two-transistor DTR→IO0, RTS→EN auto-reset circuit) into ROM download mode instead of `SPI_FAST_FLASH_BOOT`. It also imports `serial` at module import time with no friendly error when `pyserial` is missing.

Your objective is to:
1. Add `--reset {classic,usb-cdc,none}` with auto-detection (`usbserial`/`wchusbserial` → `classic`; `usbmodem` and other ports → `usb-cdc`).
2. Implement the hardware-verified `classic` reset sequence while preserving the existing `usb-cdc` sequence and supporting `none`.
3. Catch `ImportError`/`ModuleNotFoundError` for `serial` and print a clear `pip install pyserial` hint to `stderr` with exit code `1`.
4. Add unit tests in `scripts/tests/test_read_boot_log.py` mocking `serial.Serial` and `time.sleep`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit/create ONLY these):**
  - `scripts/read_boot_log.py`
  - `scripts/tests/test_read_boot_log.py`
- **Forbidden:**
  - Do NOT touch `modules/`, `test/`, or any other file in `scripts/`.
  - Do NOT run git branch/remote/PR commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`).
  - Use `python3.13 -m pytest` (Homebrew `pytest` has a stale Python 3.14 shebang).

## 3. Line-Item Instructions

1. **`scripts/read_boot_log.py`:**
   - Update module docstring usage line to include `[--reset {classic,usb-cdc,none}]` and document auto-detection briefly.
   - Remove top-level `import serial` so importing the module and running `--help` work without `pyserial` installed.
   - Add helper `detect_reset_mode(port: str) -> str`:
     - Lowercase `port`.
     - If `"usbserial"` in `port_lower` or `"wchusbserial"` in `port_lower`: return `"classic"`.
     - Otherwise (including `"usbmodem"`): return `"usb-cdc"`.
   - Add helper `open_serial(serial_mod, port: str, baud: int, reset_mode: str)` (or inline cleanly in `main()`):
     - If `reset_mode == "classic"`:
       - Create `ser = serial_mod.Serial()`
       - Set `ser.port = port`, `ser.baudrate = baud`, `ser.timeout = 1`, `ser.dtr = False`, `ser.rts = False`
       - Call `ser.open()` (ensuring DTR/RTS stay low/deasserted on open)
       - Note: keep `try/except serial_mod.SerialException` covering `open()`.
     - Else (`"usb-cdc"` or `"none"`):
       - `ser = serial_mod.Serial(port, baud, timeout=1)`
   - Add helper `reset_target(ser, reset_mode: str) -> None`:
     - `"classic"`:
       ```python
       # Classic CP210x/CH340 two-transistor auto-reset: EN low (RTS=True), IO0 high (DTR=False)
       ser.dtr = False
       ser.rts = True
       time.sleep(0.2)
       ser.rts = False  # release EN -> SPI_FAST_FLASH_BOOT
       ```
     - `"usb-cdc"`: preserve exact existing behavior:
       ```python
       ser.setDTR(False)
       ser.setRTS(True)
       time.sleep(0.1)
       ser.setDTR(True)
       ser.setRTS(False)
       time.sleep(0.1)
       ```
     - `"none"`: no-op (do not touch `dtr`/`rts` or call `setDTR`/`setRTS` or sleep).
   - In `main(argv=None) -> int`:
     - Add `parser.add_argument("--reset", choices=("classic", "usb-cdc", "none"), default=None, help=...)`.
     - Parse `argv` (`parser.parse_args(argv)`).
     - Import `serial` inside `try ... except ImportError:` (note `ModuleNotFoundError` is a subclass of `ImportError`):
       print a clear message containing `pip install pyserial` to `sys.stderr` and return `1`.
     - Resolve `reset_mode = args.reset or detect_reset_mode(args.port)`.
     - Open port (catching `serial.SerialException`, printing `f"Error: {e}"` to `sys.stderr`, returning `1`).
     - Inside `with ser:`, call `reset_target(ser, reset_mode)` and keep the existing readline loop unchanged.
2. **`scripts/tests/test_read_boot_log.py`:**
   - Follow repo header/style from `scripts/tests/test_check_newlib_printf.py` (license header, `sys.path.insert(0, SCRIPTS)`).
   - Test thoroughly with mocked `serial` module and mocked `time.sleep` (no real hardware, no real sleep, works whether or not `pyserial` is installed):
     1. `detect_reset_mode`: parametrized test covering `/dev/cu.usbserial-5AA70033491`, `/dev/cu.wchusbserial1410`, `/dev/cu.USBSERIAL-ABC` → `"classic"`; `/dev/cu.usbmodem1101`, `COM3`, `/dev/ttyACM0` → `"usb-cdc"`.
     2. `classic` mode (both via auto-detect and explicit `--reset classic`): asserts event ordering `("dtr", False)`, `("rts", False)`, `("open",)`, `("dtr", False)`, `("rts", True)`, `("sleep", 0.2)`, `("rts", False)` and confirms `dtr` is never set `True` and `setDTR`/`setRTS` are not called.
     3. `usb-cdc` mode (both via auto-detect on `usbmodem` and explicit `--reset usb-cdc`): asserts exact sequence `setDTR(False)`, `setRTS(True)`, `sleep(0.1)`, `setDTR(True)`, `setRTS(False)`, `sleep(0.1)`.
     4. `none` mode (explicit `--reset none` including overriding a `usbserial` port): asserts no `dtr`/`rts` changes, no `setDTR`/`setRTS` calls, and no reset `sleep` calls.
     5. Missing `pyserial` (`ImportError` / `ModuleNotFoundError` simulated via `monkeypatch.delitem(sys.modules, "serial", raising=False)` and monkeypatching `builtins.__import__`): asserts exit code `1` and `pip install pyserial` in `stderr`.
     6. `serial.SerialException` on open (both `classic` `open()` and `usb-cdc` constructor): asserts exit code `1` and error printed to `stderr`.
     7. Boot log output decoding: verifies bytes from `readline()` are printed to `stdout` (using `errors="replace"` for invalid UTF-8).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `verification_command`:
  `python3.13 -m pytest scripts/tests/test_read_boot_log.py`
- Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata, and `## Completion Report` with exact changed lines and verbatim pytest output). If `pa wo verify` flags untracked sibling PA files, record `receipt_id: null` honestly.
- Leave untracked sibling PA files untouched! Commit your code/test changes in `allowed_files` cleanly on `feat/pr-363-dx-and-log-noise` and report exact commit SHA from `git rev-parse HEAD`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Branch:** `feat/pr-363-dx-and-log-noise`
- **Commit SHA:** `ed3dad7a2dbc7c03df64b3f8424d52e6ce1af48c` (`fix(scripts): add --reset modes and pyserial hint to read_boot_log (WO-363.2, #366)`)
- **Receipt ID:** `null` (`pa wo verify WO-363.2` flagged pre-existing untracked sibling PA files — left untouched)

### Changes Made (`allowed_files` only)
1. `scripts/read_boot_log.py` (106 lines total; +70/-12):
   - Lines 4–10: Updated docstring usage with `[--reset {classic,usb-cdc,none}]` and documented port-name auto-detection (`usbserial`/`wchusbserial` → `classic`, all others including `usbmodem` → `usb-cdc`).
   - Removed top-level `import serial` so importing the module and running `--help` work without `pyserial`.
   - Lines 19–24: Added `detect_reset_mode(port: str) -> str` (case-insensitive check for `"usbserial"` or `"wchusbserial"` → `"classic"`, otherwise `"usb-cdc"`).
   - Lines 27–38: Added `open_serial(serial_mod, port: str, baud: int, reset_mode: str)` initializing `ser.port`, `ser.baudrate`, `ser.timeout = 1`, `ser.dtr = False`, `ser.rts = False` before `ser.open()` for `"classic"`, and `serial_mod.Serial(port, baud, timeout=1)` otherwise.
   - Lines 41–60: Added `reset_target(ser, reset_mode: str) -> None` implementing `"classic"` (`dtr=False`, `rts=True`, `sleep(0.2)`, `rts=False`), preserving `"usb-cdc"` (`setDTR(False)`, `setRTS(True)`, `sleep(0.1)`, `setDTR(True)`, `setRTS(False)`, `sleep(0.1)`), no-op `"none"`, and `ValueError` for unsupported modes.
   - Lines 63–102: Updated `main(argv=None) -> int` with `--reset {classic,usb-cdc,none}` (default `None` → auto-detect), deferred `import serial` catching `ImportError` with a `pip install pyserial` stderr hint returning `1`, `serial.SerialException` handling around `open_serial(...)`, and unchanged `readline()` / UTF-8 replace decoding loop.
2. `scripts/tests/test_read_boot_log.py` (317 lines, new file):
   - Follows `scripts/tests/test_check_newlib_printf.py` header and `sys.path.insert(0, SCRIPTS)` style.
   - 18 tests mocking `serial` module and `time.sleep`/`time.time` covering `detect_reset_mode`, `classic` sequence (auto-detect and explicit), `usb-cdc` sequence (auto-detect and explicit), `none` override on `usbserial`, unknown mode rejection, missing `pyserial` (`ImportError` and `ModuleNotFoundError`), `SerialException` on classic `open()` and `usb-cdc` constructor, invalid UTF-8 boot log decoding, and `--help` without `pyserial`.

### Verification Output (verbatim)
Command: `python3.13 -m pytest scripts/tests/test_read_boot_log.py` (exit 0)
```text
============================= test session starts ==============================
platform darwin -- Python 3.13.7, pytest-9.0.2, pluggy-1.6.0
rootdir: /Users/mcneillm/Documents/Projects/esp32-app-foundation
collecting ... collected 18 items

scripts/tests/test_read_boot_log.py ..................                   [100%]

============================== 18 passed in 0.02s ==============================
```

Command: `pa wo verify WO-363.2` (exit 1)
```text
Error: Scope hygiene check failed for WO-363.2; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-362-tickable-names-and-budgets/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo1-precondition-log-dedup/WORKORDER.md, .agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md
```
