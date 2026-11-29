---
schema_version: 1
charter:
  pr_id: PR-336
  programme_id: prog-ota-stabilisation
  slug: pr-336-devicecrypto-test-isolation
  title: 'test(deviceCrypto): isolate NVS Preferences mock across simulated devices'
  branch: feat/pr-336-devicecrypto-test-isolation
  base_branch: feat/pr-335-ota-release-tooling
  depends_on:
  - PR-335
  allowed_modules:
  - test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp
  required_skills:
  - embedded-systems
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: 64460b26e94b4ffc51b400edbecc015109ebe1ff239c6633406e2b0c02d7c40f
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
---

# PR-336 — test(deviceCrypto): isolate NVS Preferences mock across simulated devices

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Fix the `RealDeviceCryptoTest.RejectsWrongKey` regression introduced when `PR-332` upgraded `test/stubs/platform/Preferences.h` from per-instance storage to a global shared NVS store (`_sharedStore()`):
1. Include `<Preferences.h>` in `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`.
2. Call `Preferences::resetMockStorage();` in `RealDeviceCryptoTest::SetUp()` immediately before `crypto.begin()` to ensure test-to-test NVS isolation.
3. Call `Preferences::resetMockStorage();` in `RealDeviceCryptoTest.RejectsWrongKey` immediately before `DeviceCrypto otherCrypto; otherCrypto.begin();` to simulate a second distinct device with uninitialized NVS (generating a distinct random 256-bit AES key).
4. Add `TEST_F(RealDeviceCryptoTest, PersistsKeyAcrossSimulatedReboot)` confirming that creating a second `DeviceCrypto` instance WITHOUT resetting `Preferences` loads the persisted `"aes_key"` and decrypts `crypto`'s ciphertext cleanly.

### Non-Goals
- Do NOT modify `test/stubs/platform/Preferences.h` or `lib/DeviceCrypto/` (production NVS persistence across `Preferences` instances is the real hardware behavior validated by `PR-332`).
- Do NOT rewrite or force-rebase `PR-332`..`PR-335`.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build & Test Tooling:** Verify `pio_test(environment="native", filter="test_unit/test_deviceCrypto")` passes AND run a full `pio_test(environment="native")` sweep confirming all native unit suites pass with zero regressions (`test_homeassistant` skipped per `platformio.ini` if configured).
- **Verification Floor:** Run `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`.

## 3. Implementation Plan & Work Order Breakdown

## 4. Outcome & Session Log
