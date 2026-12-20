---
schema_version: 1
pr_id: PR-368
github_pr: null
audit_round: 1
head_sha: 11fc6b4904d3077abbf0e451cb2295874433657e
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: modules/OTAUpdateManager/OTAUpdateManager.cpp
  line_range: L3440-L3446
  summary: In TLS mode (PsychicHttpsServer / httpd_ssl), calling raw shutdown(fd,
    SHUT_WR) after response->send(409, ...) and before returning ESP_FAIL bypasses
    mbedtls_ssl_close_notify() prior to httpd_sess_delete() invoking close_fn.
  remediation: Observe HTTPS normal-boot POST /api/ota/upload 409 rejections during
    dual-hardware verification; if peer unexpected_eof or close_notify warning logs
    are noisy, guard shutdown(fd, SHUT_WR) to plain HTTP or document the expected
    TLS EOF behavior.
- id: NON-BLOCKING-2
  axis: invariants
  file_path: test/test_hardware/test_wifi/test_main.cpp
  line_range: L120-L128
  summary: WifiManager::resetConfig() (modules/WifiManager/WifiManager.cpp:252-253,
    outside PR-368 allowed_modules) calls esp_wifi_restore() after WiFi.disconnect(true,
    true), which may deinit WiFi on STA-only teardown and still log ESP_ERR_WIFI_NOT_INIT
    on hardware.
  remediation: Track a small follow-up touching modules/WifiManager/WifiManager.cpp
    to call esp_wifi_restore() before WiFi.disconnect(true, true) (or pass wifioff=false
    first) if hardware logs still show ESP_ERR_WIFI_NOT_INIT.
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_unit/test_application/test_application.cpp
  line_range: L699-L717
  summary: ApModeDoesNotRepublishConfiguringEvery500ms warms up at t=2600 before subscribing
    and asserting configuringEventCount == 0 over t=3100..7100. It reliably catches
    the bug (9 spurious events without the fix), though it does not explicitly assert
    the warmup baseline event fired.
  remediation: Optional future test polish — subscribe earlier or check payload state
    so the baseline AP-mode "192.168.4.1" publish is asserted alongside the 0 republishes.
---

<!-- pa:audit pr_id=PR-368 round=1 head_sha=11fc6b4904d3077abbf0e451cb2295874433657e verdict=APPROVED blocking=0 major=3 minor=0 -->

**Audit Verdict:** APPROVED (0 blocking, 3 non-blocking)

# Cold-Firewall Audit — PR-368 (Round 1)

- **Branch:** `feat/pr-368-zero-debt-polish`
- **Base Branch:** `test/esp32dev-verify-all` (`758f73fe`)
- **Audited HEAD:** `11fc6b4904d3077abbf0e451cb2295874433657e`
- **Work Orders:**
  - `WO-368.1` (`be13c76fdb17e38023bd6aebca18c9fe28bcc55a`)
  - `WO-368.2` (`3835d544ad1cab7ecb908a2f4435dc58eff9a3fb`)
  - `WO-368.3` (`2909f751340681cd1e05d9d15e3ee935ef219299`)
  - `WO-368.4` (`645e019cfb9b912fe2df47e652464b03d9ce8a6a`)
- **Verdict:** **APPROVED** (0 blocking, 3 non-blocking)


## 5-Axis Evaluation

| Axis | Score | Notes |
| --- | --- | --- |
| `spec_alignment` | 5/5 | All 4 Charter goals fulfilled; all Non-Goals respected (`hardware/esp32dev/partitions.csv`, external releases repo, and default `"stable"` channel untouched). |
| `invariants` | 5/5 | Pull-OTA `abortAndScrubInactiveSlot()` matches `OTAUpdateManager::abortAndScrubInactiveSlot_()` on all 7 `Update.abort()` call sites; `NormalBootUploadRejectHandler` preserves `return ESP_FAIL;` and lwIP `tcp_shutdown(pcb, 0, 1)` analysis verified against ESP-IDF `tcp.c:348-373, 521-557`; AP-mode IP check matches `_publishConfiguringEvent()`; `check_firmware_size.py` uses per-branch `frozenset` cycle tracking and depth cap 16. See `NON-BLOCKING-1` and `NON-BLOCKING-2`. |
| `edge_cases` | 5/5 | Covers `next == nullptr`, `next->size < 4096u`, `0x10K`/`0X2m` rejection, UTF-8 BOM, dotted option keys via `partition(".")`, unresolved/cyclic interpolation, `elapsedMs == 2 * budgetMs`, `budgetMs > UINT32_MAX / 2u` wrap arithmetic, AP/STA mode transitions, and case-insensitive `ttyusb`. |
| `test_quality` | 5/5 | Independent host floor checks green; MCP logs verified (`480/480` native GoogleTest, both firmware builds green, `test_wifi` compile check green); `RepeatedIdenticalCallsSuppressLogWhileEventStillPublishes` keeps both assertions intact with `app.disableWifi()`; `display.spec.ts` waits for hydrated `'200'`. See `NON-BLOCKING-3`. |
| `scope_hygiene` | 5/5 | All 21 files in `758f73fe..11fc6b49` strictly within `charter.allowed_modules` (plus `pr-368-zero-debt-polish/` charter/WO files); zero `.memory/`, `PROGRAM.md`, `pr-362`, or `pr-363-*` edits in PR commits; zero stray artifacts. |


## Verification Evidence

- **Host verification floor (re-run during audit):**
  - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
  - `python3.13 -m pytest scripts/tests/`: `307 passed in 2.55s`
  - `python3 scripts/doc_lint.py`: exit `0`
  - `python3 scripts/check_doc_cpp_samples.py`: `50 contracts PASSED, 42 samples PASSED, 132 SKIPPED, 0 FAILED`
  - `deploy_release.validate_board_ids(['esp32dev_ota'], dry_run=False)`: `OK`
- **MCP logs inspected:**
  - `test-2026-12-20T11-15-51-887Z-d0fc86c1.log` (`native:test_unit/test_application`): `76/76` passed
  - `test-2026-12-20T11-12-43-475Z-cf449ab0.log` (`native:test_unit/test_ota_download_engine`): `20/20` passed (no `-Wnon-c-typedef-for-linkage`)
  - `test-2026-12-20T11-12-49-578Z-64c737e5.log` (`native:test_unit/test_otaUpdateManager`): `68/68` passed
  - `test-2026-12-20T11-12-58-039Z-682c005a.log` (`native:test_unit/test_u8g2Display`): `222/222` passed
  - `test-2026-12-20T11-13-05-664Z-6d6b463c.log` (`native:test_unit/test_webServer`): `37/37` passed
  - `test-2026-12-20T11-13-12-047Z-c55d7892.log` (`native:test_unit/test_wifiManager`): `57/57` passed
  - `build-2026-12-20T11-10-29-578Z-b96168a5.log` (`esp32dev_ota`): `SUCCESS`, RAM `66280 B (20.2%)`, Flash `1463971 B (93.1%)`, web tests `111 passed`
  - `build-2026-12-20T11-13-17-675Z-84d03edf.log` (`esp32s3nano_ble_ota`): `SUCCESS`, RAM `72100 B (22.0%)`, Flash `1817903 B (43.3%)`, web tests `111 passed`
  - `test-2026-12-20T11-15-59-150Z-995d97e1.log` (`esp32dev:test_hardware/test_wifi`): compiled cleanly (`997751 bytes`, `compileOnly: true`)
