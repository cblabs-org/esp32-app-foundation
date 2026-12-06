---
schema_version: 1
pr_id: PR-336
github_pr: null
audit_round: 1
head_sha: 1b5610bc8583492175f4e41235c8a53a211ca4a1
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-336 round=1 head_sha=1b5610bc8583492175f4e41235c8a53a211ca4a1 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-336 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 0 non-blocking)



## 1. Audit Scorecard

| Axis | Result | Summary |
| --- | --- | --- |
| `spec_alignment` | PASS | `WO-336.1` (`d60e3ccf`) satisfies all 4 Part I Charter goals in `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp`: `#include <Preferences.h>`, `Preferences::resetMockStorage()` in `RealDeviceCryptoTest::SetUp()`, `Preferences::resetMockStorage()` before `otherCrypto.begin()` in `RejectsWrongKey`, and `PersistsKeyAcrossSimulatedReboot`. Non-goals preserved (`test/stubs/platform/Preferences.h` and `lib/DeviceCrypto/` untouched). |
| `invariants` | PASS | `CONFIG_NEWLIB_NANO_FORMAT=y` safe (`0` violations), shared `_sharedStore()` NVS persistence invariant preserved for production/reboot simulation while per-test/per-device boundaries explicitly reset, zero edits to PR `#292` exclusion zone or protected files. |
| `edge_cases` | PASS | `RealDeviceCryptoTest::SetUp()` clears stale NVS state from any prior test; `RejectsWrongKey` resets NVS before `otherCrypto.begin()` so `DeviceCrypto::begin()` derives a distinct 256-bit key via `esp_random()` salt and tests both `enc` and `encFlipMsb` (guarantees PKCS#7 mismatch on at least one); `PersistsKeyAcrossSimulatedReboot` omits `resetMockStorage()` and verifies a fresh `DeviceCrypto` instance decrypts a non-block-aligned payload (`24` bytes) to exact length and bytes. |
| `test_quality` | PASS | Non-vacuous assertions (`ASSERT_NE`, `ASSERT_GT`, `EXPECT_EQ` on length and `std::memcmp`, `EXPECT_TRUE` + plaintext inequality check on wrong key). `test_unit/test_deviceCrypto` improved from `1 failed, 13 succeeded` (`test-2026-11-29T03-03-05-658Z-fd76023f.log`) to `15/15 PASSED` (`test-2026-11-29T03-07-18-600Z-5122af32.log`). Full verification floor green. |
| `scope_hygiene` | PASS | Cumulative diff (`feat/pr-335-ota-release-tooling..HEAD`) modifies only `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp` (`+22` lines, matching `charter.allowed_modules`) plus PA workspace governance files (`PROGRAM.md`, `PROJECT.md`, `WORKORDER.md`). Clean working tree (`git status --porcelain` empty). |



## 2. Findings

None (0 blocking, 0 non-blocking).



## 3. Verification Floor & Native Test Evidence

### Independent Auditor Checks (`HEAD`: `1b5610bc8583492175f4e41235c8a53a211ca4a1`)
- `python3 scripts/check_newlib_printf.py`: exit `0` — `check_newlib_printf: OK (0 violations)`
- `pytest scripts/tests/`: exit `0` — `220 passed in 2.08s`
- `python3 scripts/doc_lint.py`: exit `0`
- `python3 scripts/check_doc_cpp_samples.py`: exit `0` — `Scanned files: 36`, `Total C++ blocks: 224`, `Contracts verified: 51 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 131 SKIPPED`, `Failed blocks: 0 FAILED`
- `python3 scripts/run_web_tests.py`: exit `0` — `[web-tests] All web tests passed (103 passed)`
- `git status --porcelain`: exit `0` — empty (clean working tree)

### PlatformIO Native Test Logs (`.pio-mcp-workspace/logs/test/`)
- Targeted `test_unit/test_deviceCrypto` (`test-2026-11-29T03-07-18-600Z-5122af32.log`): `15 test cases: 15 succeeded in 00:00:02.343` (`PASSED`)
- Full `native` sweep (`test-2026-11-29T03-07-33-658Z-7ea75102.log`): `1076 test cases: 1 failed, 1074 succeeded in 00:01:02.845` — `35/36` unit suites `PASSED` (including `test_unit/test_deviceCrypto` `15/15`), `test_native/test_homeassistant` & `test_unit/test_homeassistant` `SKIPPED`.
  - Pre-existing out-of-scope note: `test_unit/test_otaUpdateManager` `ERRORED` (`1 failed, 39 succeeded` in `41 test cases` + `SIGHUP`) at `test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp:243` (`OtaUpdateManagerTest.Tick_SkipsBootCheck_WhenCheckOnBootFalse`) — also seen in `test-2026-11-29T03-08-54-130Z-c95f3b69.log`. Verified in `modules/OTAUpdateManager/OTAUpdateManager.cpp:424-442` that `tick()` triggers a daily check when host `localtime_r` `tm_hour == _checkHour` (default `3`, matching `03:xx GMT` run time). Unrelated to PR-336 and outside `charter.allowed_modules`.
