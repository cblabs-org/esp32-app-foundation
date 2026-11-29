---
schema_version: 1
wo_id: WO-336.1
pr_id: PR-336
title: Isolate NVS Preferences mock across simulated devices and verify reboot persistence
complexity: standard
status: PENDING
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
completion: null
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
