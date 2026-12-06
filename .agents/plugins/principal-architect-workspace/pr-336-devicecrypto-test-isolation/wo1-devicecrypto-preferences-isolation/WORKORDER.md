---
schema_version: 1
wo_id: WO-336.1
pr_id: PR-336
title: Isolate NVS Preferences mock across simulated devices and verify reboot persistence
complexity: standard
status: COMPLETED
allowed_files:
- test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- test/stubs/platform/Preferences.h
- lib/DeviceCrypto/
required_skills:
- embedded-systems
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py
max_attempts: 5
max_structural_failures: 2
spec_hash: e8149840430968852af681c063e99d3cb561bd64fbf3d32dfbdf90468bfe01e4
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_94a2fb452de9
  commit_sha: 5cc792e811c85948bb8a99230a66afe4613faf62
  files_modified:
  - test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && pytest scripts/tests/
    && python3 scripts/doc_lint.py: ============================= 220 passed in 2.54s
    =============================='
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-336.1 — Isolate NVS Preferences mock across simulated devices and verify reboot persistence

## 1. Role & Objective

You are executing `WO-336.1` on branch `feat/pr-336-devicecrypto-test-isolation` for `PR-336` (`prog-ota-stabilisation`). Your objective is to fix the `RealDeviceCryptoTest.RejectsWrongKey` regression introduced when `PR-332` upgraded `test/stubs/platform/Preferences.h` from per-instance storage to a global shared NVS store (`_sharedStore()`), and add a reboot-persistence test confirming `"aes_key"` persists across `DeviceCrypto` instances when NVS is not reset.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `test/stubs/platform/Preferences.h`, `lib/DeviceCrypto/`, `README.md`, `docs/design_specification.md`, or any file outside `allowed_files`.
- **Rule R4 (No Branch/Remote/PR Git Commands):** NEVER run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh` commands.
- **MCP Tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tools (`pio_test`) rather than raw `pio` / `platformio` / `esptool` CLI commands.
- **Newlib-Nano Format Contract:** Never introduce `%zu`, `%llu`, `%ll*`, `%j*`, `%t*`, or `PRI*64` format specifiers; use `%u` + `static_cast<unsigned>(...)` if printing sizes.

## 3. Technical Specification & Checklist

In `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`:

1. **Include `<Preferences.h>`:**
   - Add `#include <Preferences.h>` near the top includes (after `#include "DeviceCrypto.hpp"`).
2. **Isolate each test fixture run in `RealDeviceCryptoTest::SetUp()`:**
   - Call `Preferences::resetMockStorage();` immediately before `crypto.begin();` in `RealDeviceCryptoTest::SetUp()` so each test starts with an empty simulated NVS partition.
3. **Simulate a distinct uninitialized second device in `RealDeviceCryptoTest.RejectsWrongKey`:**
   - Call `Preferences::resetMockStorage();` immediately before `DeviceCrypto otherCrypto; otherCrypto.begin();` so `otherCrypto` cannot load `crypto`'s persisted `"aes_key"` and instead generates a distinct random 256-bit AES key.
4. **Add `TEST_F(RealDeviceCryptoTest, PersistsKeyAcrossSimulatedReboot)`:**
   - Encrypt a non-empty plaintext payload with `crypto` (verify non-null ciphertext and non-zero `encLen`).
   - Instantiate a second `DeviceCrypto rebootedCrypto;` WITHOUT calling `Preferences::resetMockStorage()`, call `rebootedCrypto.begin()`, and verify it loads the persisted `"aes_key"` from simulated NVS and cleanly decrypts `crypto`'s ciphertext back to the exact original plaintext (matching length and bytes).

## 4. Verification & Acceptance Criteria

1. Run `pio_test(environment="native", filter="test_unit/test_deviceCrypto")` via `pio-antigravity_pio` MCP and verify all tests in `test_deviceCrypto` pass (0 failures).
2. Run a full `pio_test(environment="native")` sweep via `pio-antigravity_pio` MCP and verify **0 failures across all native unit test suites** (`test_homeassistant` skipped per `platformio.ini` if configured).
3. Run `verification_command`: `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py` — must exit 0.
4. Update Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`, clean any `.memory/` drift (`git checkout -- .memory && git clean -fd .memory`), and run `pa wo verify WO-336.1`.

---

## Completion Report


### Summary of Changes
Implemented `WO-336.1` strictly inside `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`:
1. Added `#include <Preferences.h>` immediately after `#include "DeviceCrypto.hpp"`.
2. Added `Preferences::resetMockStorage();` in `RealDeviceCryptoTest::SetUp()` immediately before `crypto.begin()` to isolate each test run's simulated NVS storage.
3. Added `Preferences::resetMockStorage();` in `RealDeviceCryptoTest.RejectsWrongKey` immediately before `DeviceCrypto otherCrypto; otherCrypto.begin();` to simulate an uninitialized second device generating a distinct 256-bit AES key.
4. Added `TEST_F(RealDeviceCryptoTest, PersistsKeyAcrossSimulatedReboot)` verifying that a second `DeviceCrypto` instance initialized without resetting `Preferences` loads the persisted `"aes_key"` and decrypts `crypto`'s ciphertext back to the exact original plaintext (length and bytes).

### Modified Files
- `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`

### Decisions Made (`decisions_made`)
- Placed `Preferences::resetMockStorage()` in `RealDeviceCryptoTest::SetUp()` immediately before `crypto.begin()` for per-test NVS isolation and in `RejectsWrongKey` immediately before `DeviceCrypto otherCrypto; otherCrypto.begin();` to simulate a distinct uninitialized device.
- Added `RealDeviceCryptoTest.PersistsKeyAcrossSimulatedReboot` omitting `resetMockStorage()` to prove `"aes_key"` persists across `DeviceCrypto` instances via the shared NVS mock.

### Dead Ends (`dead_ends`)
- None.

### Out-of-Scope Findings
- During the full `pio_test(environment="native")` sweep (`test-2026-11-29T03-07-33-658Z-7ea75102.log`), 35 of 36 suites passed (`1074 succeeded`), while 1 pre-existing unrelated suite `test_unit/test_otaUpdateManager` errored (`1 failed, 39 succeeded` in `41 test cases` + `Program received signal SIGHUP`), failing at `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp:243` (`OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse`). Root cause: host wall-clock is `Sun Nov 29 03:09:32 GMT 2026` (`tm_hour == 3`), matching `OTAUpdateManager`'s default `_checkHour = 3` (`modules/OTAUpdateManager/OTAUpdateManager.cpp:432`), so `tick(0)` skips the boot check and falls through to the daily scheduled check. Left untouched per Strict Boundary Box (`allowed_files` = `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`).

### Verification Results
- `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native", filter="test_unit/test_deviceCrypto")`:
  - `15 test cases: 15 succeeded in 00:00:02.343` (`PASSED`, 0 failures)
  - Log: `/Users/mcneillm/Documents/Projects/esp32-app-foundation/.pio-mcp-workspace/logs/test/test-2026-11-29T03-07-18-600Z-5122af32.log`
- `pio_test(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="native")` (full sweep):
  - `1076 test cases: 1 failed, 1074 succeeded in 00:01:02.845` (35/36 suites `PASSED`, including `test_unit/test_deviceCrypto` `PASSED`; 1/36 `ERRORED`: `test_unit/test_otaUpdateManager`, pre-existing wall-clock failure at `03:xx GMT`)
  - Log: `/Users/mcneillm/Documents/Projects/esp32-app-foundation/.pio-mcp-workspace/logs/test/test-2026-11-29T03-07-33-658Z-7ea75102.log`
- `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py`:
  - `check_newlib_printf: OK (0 violations)`
  - `220 passed in 2.25s`
  - `doc_lint.py`: exited 0
