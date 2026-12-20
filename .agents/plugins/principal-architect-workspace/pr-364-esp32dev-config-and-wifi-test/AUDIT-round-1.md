---
schema_version: 1
pr_id: PR-364
github_pr: null
audit_round: 1
head_sha: 3e300338f6580549de3378c784914e5b126ea408
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: scope_hygiene
  file_path: .agents/plugins/principal-architect-workspace/pr-364-esp32dev-config-and-wifi-test/PROJECT.md
  line_range: L102-L102
  summary: Recorded firmware.bin size (1368480 B) for beb296f5 cannot be re-verified
    on disk because the subsequent test_hardware/test_wifi compile overwrote .pio/build/esp32dev/firmware.bin
    (997840 B padded / 997691 B image). Build log build-2026-12-20T00-11-35-522Z-36413909.log
    confirms RAM 59392 B, Flash 1368075 B, Total image size 1368332 B, IRAM 91979/131072
    B, DRAM 59392/180736 B; baseline log build-2026-12-20T00-01-16-629Z-32f1e522.log
    confirms RAM 59260 B, Flash 1368111 B (delta +132 B RAM / -36 B Flash).
  remediation: No code action required; keep build-log references alongside firmware.bin
    sizes when subsequent test builds overwrite build outputs.
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: test/test_hardware/test_wifi/test_main.cpp
  line_range: L112-L120
  summary: test_wifi_manager_reset_config() calls wifiMgr->resetConfig(), which invokes
    WiFi.disconnect(true, true) and esp_wifi_restore() without wifiMgr->begin() having
    initialized the WiFi stack. Return values are ignored so it matches pre-existing
    test structure and the locked WO, but physical execution may log ESP_ERR_WIFI_NOT_INIT.
  remediation: When running test_hardware/test_wifi on physical esp32dev hardware,
    confirm resetConfig() completes without error or assert/guard WiFi initialization
    if desired in a follow-up.
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_hardware/test_wifi/test_main.cpp
  line_range: L91-L110
  summary: test_wifi_manager_save_and_load_config() verifies freshMgr->hasPassword()
    is true rather than verifying decrypted password equality directly (consistent
    with WifiManager not exposing a plaintext getter), and physical esp32dev flash
    execution has not been performed yet.
  remediation: Run test_hardware/test_wifi on a physical esp32dev when ready to exercise
    NVS/LittleFS/KeyManager end-to-end on target hardware.
- id: NON-BLOCKING-4
  axis: edge_cases
  file_path: test/test_hardware/test_wifi/test_main.cpp
  line_range: L49-L55
  summary: Application.cpp mounts the "config" partition at /config on esp32dev when
    present, whereas test_main.cpp mounts "storage" at /littlefs and calls ConfigRoot::setMountBase("/littlefs").
    This is internally consistent for ConfigManager, KeyManager, and ConfigManifest
    and matches WO-364.2 verbatim, but exercises the single-partition layout rather
    than the dual-partition layout.
  remediation: Consider noting or testing the "config" partition layout in a future
    hardware test expansion if dual-partition coverage is desired.
---

<!-- pa:audit pr_id=PR-364 round=1 head_sha=3e300338f6580549de3378c784914e5b126ea408 verdict=APPROVED blocking=0 major=4 minor=0 -->

**Audit Verdict:** APPROVED (0 blocking, 4 non-blocking)

# Cold-Firewall Audit Report — PR-364 (Round 1)

- **Audited Branch:** `feat/pr-364-esp32dev-config-and-wifi-test`
- **Base Commit:** `main` @ `8ff36e657530f417efe9e25c5f70b54fdd6fd697`
- **Audited HEAD:** `3e300338f6580549de3378c784914e5b126ea408`
- **Verdict:** **APPROVED** (0 blocking, 4 non-blocking)


## 5-Axis Scorecard

| Axis | Status | Summary |
|---|---|---|
| 1. Charter Compliance & Boundary Containment (`scope_hygiene`) | **PASS** | Only `hardware/esp32dev/sdkconfig.defaults`, `platformio.ini` (line 64), `test/test_hardware/test_wifi/test_main.cpp`, and PR-364 workspace docs committed. Non-Goals untouched; pre-existing `.memory/` and `programme-esp32dev-hardening/` left unstaged/uncommitted. |
| 2. Code Correctness & API Alignment (`spec_alignment`) | **PASS** | `#367` Boya Kconfig fragment matches `esp32s3nano` style, chains in `[env:esp32dev]` (inherited by `[env:esp32dev_ha]`), triggers `sync_sdkconfig.py`, and produces `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` in `sdkconfig.esp32dev:3367`. `#364` rewrite matches `ConfigManager`/`ConfigRoot`/`KeyManager`/`DeviceCrypto`/`ConfigManifest` (`/config_manifest.json`), `storage` partition mount, `UNIT_TEST` ABI guard, `nullptr`+`fsMounted` `tearDown()` safety, and `std::unique_ptr` heap allocation. |
| 3. Test Coverage & Verification Integrity (`test_quality`, `edge_cases`) | **PASS** | Pre-change `loadConfig` compile error verified in `test-2026-12-20T00-07-31-273Z-47d27e9d.log`. Post-change `test_main.cpp.o` (250,184 B) and image (997,691 B) verified in `c2505b64` log. Native `test_unit/test_wifiManager` 57/57 PASSED in `latest-test.log`. Verification floor independently re-run: `check_newlib_printf.py` OK, `pytest -p no:cacheprovider scripts/tests/` 233 passed, `doc_lint.py` exit 0, `check_doc_cpp_samples.py` 50/50 contracts & 42/42 samples passed. Honest disclosure verified for unrun physical `esp32dev` flash execution and `receipt_id: null`. |
| 4. Security & Safety Invariants (`invariants`) | **PASS** | Zero secrets or real credentials (synthetic `TestSSID`/`TestPass123` only). No weakening of crypto, redaction, flash, TWDT, or test ABI guards. Password remains encrypted in `KeyManager` and excluded from `/mod/wifi.json`. |
| 5. Code Hygiene & Minimalism (`scope_hygiene`) | **PASS** | Minimal, clean diff with proper SPDX headers, concise comments, zero dead code or unrelated churn. |


## Verification Evidence Checked Directly

- `sdkconfig.esp32dev:3367`: `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` (gitignored per `.gitignore:16`).
- Baseline log `.pio-mcp-workspace/logs/build/build-2026-12-20T00-01-16-629Z-32f1e522.log`: `RAM: 59260 B | Flash: 1368111 B`.
- Post-WO-364.1 log `.pio-mcp-workspace/logs/build/build-2026-12-20T00-11-35-522Z-36413909.log`: `RAM: 59392 B (+132 B) | Flash: 1368075 B (-36 B) | IRAM: 91979/131072 B (70.17%) | DRAM: 59392/180736 B (32.86%) | Total image size: 1368332 B`.
- Test object & link log: `.pio/build/esp32dev/test/test_hardware/test_wifi/test_main.cpp.o` (250,184 B) and `.pio-mcp-workspace/logs/test/test-2026-12-20T00-15-35-924Z-c2505b64.log` (`Total image size: 997691 bytes`).
- Native unit test log `.pio-mcp-workspace/logs/test/latest-test.log`: `57 test cases: 57 succeeded in 00:00:03.419`.
- Host checks re-run by auditor: `check_newlib_printf.py` OK (0 violations), `pytest -p no:cacheprovider scripts/tests/` 233 passed (2.02s), `doc_lint.py` exit 0, `check_doc_cpp_samples.py` 50/50 contracts & 42/42 samples passed (0 failed).
