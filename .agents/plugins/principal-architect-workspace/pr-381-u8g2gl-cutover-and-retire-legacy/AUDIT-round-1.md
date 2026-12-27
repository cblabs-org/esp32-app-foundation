---
schema_version: 1
pr_id: PR-381
github_pr: null
audit_round: 1
head_sha: 6d1a2830046e92ef76648a73ecc3ed61fc99e27e
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: sample-app/sdkconfig.defaults.esp32dev_all_on
  line_range: L1-L7
  summary: Measured firmware flash increases ~20.3-22.3 KiB (+1.2-1.6%) across all
    built U8G2GL targets vs legacy Dec 20-23 baselines (root esp32dev 87.1%->88.4%
    +21080 B, root esp32dev_ota 93.1%->94.5% +22008 B, root esp32s3nano 33.4%->33.9%
    +20348 B, root esp32s3nano_ble_ota 43.3%->43.9% +21484 B, sample-app esp32dev
    93.0%->94.3% +20340 B, sample-app esp32s3nano_ble 43.0%->43.5% +22280 B, template-app
    esp32dev 84.5%->85.8% +21068 B; LVGL crowpanel-128-rotary +32 B). Sample-app esp32dev_all_on
    overflowed at 100.8% (1585155 B) under INFO logs (baseline 98.8% / 1553719 B)
    and fits at 98.6% (1550711 B) only via WARN ceiling in sdkconfig.defaults.esp32dev_all_on.
    PROGRAM.md Invariant 8 specifies "Target zero flash regression" (aspirational
    target, not a hard MUST); all CI size gates pass, and .github/workflows/ci.yml:197
    retains a slightly stale comment ("98.9%, 16.2 KB free").
  remediation: Document the +21 KiB U8G2GL flash/headroom delta (and sample-app esp32dev_all_on
    WARN ceiling) in PR-382 ADR/CHANGELOG, and update the stale comment at .github/workflows/ci.yml:197.
- id: NON-BLOCKING-2
  axis: invariants
  file_path: lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  line_range: L32-L56
  summary: 'Residual from PR-380 Audit R2 NON-BLOCKING-2 (outside PR-381 charter):
    POST /api/display/brightness calls _display->setBrightness() directly on the HTTP
    task thread (L51), which invokes _u8g2.setContrast() and _syncStatusSnapshot()
    (reading _carousel, _screensaver, and visibleScreen()) without synchronization
    against tick(). All U8G2GLDisplayModule-owned REST/MCP routes are properly queued/snapshotted
    with zero nested mutexes.'
  remediation: Queue setBrightness() through a thread-safe deferred path or helper
    hook in a follow-up outside PR-381.
- id: NON-BLOCKING-3
  axis: invariants
  file_path: sample-app/src/WeatherScreenController.cpp
  line_range: L64-L98
  summary: WeatherScreenController uses fixed stack buffers (tempBuf[25], condBuf[33])
    and change-deduplicated ui_set_* calls, includes "ui.hpp" first, handles nullptr/no-data
    safely, and uses a captureless static EventBus callback. However, it calls _dataProvider->getUnits()
    and _dataProvider->getCondition() returning std::string by value (sample-app/src/WeatherModule.hpp:246-270),
    so condition strings exceeding libstdc++ SSO (~15 bytes) allocate on the heap
    every 1 s refresh in tick().
  remediation: 'Optional follow-up: add buffer-filling const getter overloads to IWeatherDataProvider
    if strict zero-heap tick() is required for long condition strings.'
- id: NON-BLOCKING-4
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L406-L462
  summary: In _syncStatusSnapshot(), board entry.isActive checks (i == activeIdx &&
    _modal == nullptr && _baseScreen == nullptr) without checking !_screensaver.isActive(),
    so /api/display/boards reports a carousel screen isActive=true while dimmed/blanked
    even though activeBoard reports the screensaver screen. Also POST /api/display/show
    validates idx against _statusSnapshot.boards.size() (safe because _drainPendingEvents()
    re-checks _carousel.screenCount() before calling _carousel.show()).
  remediation: 'Optional follow-up: include !_screensaver.isActive() in entry.isActive
    for exact parity with visibleScreen().'
- id: NON-BLOCKING-5
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  line_range: L129-L255
  summary: 'MCP tools (display_status, display_control) and readDiagnosticsInputs(nullptr)
    are now directly tested against the real U8G2GLDisplayModule, and PR-380 Audit
    R2 NON-BLOCKING-1 is fully resolved. Residual coverage notes: registerRoutes()
    HTTP handler lambdas are not invoked in host tests; sample-app env:native runs
    0 tests (test_weather ignored, pre-existing); template-app env:native build fails
    pre-existing on NativeU8G2DisplayType.h -> U8g2lib.h and PreconditionEngine.hpp
    (not in CI); root esp32s3nano_ble has no fresh local log (its superset esp32s3nano_ble_ota
    passed at 43.9%).'
  remediation: 'Optional follow-up: add HTTP route handler unit tests and enable native
    host test stubs for consumer apps.'
- id: NON-BLOCKING-6
  axis: scope_hygiene
  file_path: test/test_unit/test_mcpServer/u8g2_native_stubs.c
  line_range: L1-L15
  summary: 'test/test_unit/test_mcpServer/{test_native_u8g2_hooks.h,u8g2_native_stubs.c}
    are byte-for-byte duplicates of test/test_unit/test_u8g2glDisplay/ and retain
    "Module: test/test_unit/test_u8g2glDisplay/..." in their header comments. Informational:
    sample-app/uidesign/ssd1322-256x64/u8g2gl/generated/u8g2gl_generated_config.h:4
    records local CLI generator 0.47.14 while enforcing runtime >= 0.29.8 and schema
    0.7 (matching PR-380).'
  remediation: 'Optional cleanup: update file header comments or share native U8g2
    test stubs via test/stubs/.'
---

<!-- pa:audit pr_id=PR-381 round=1 head_sha=6d1a2830046e92ef76648a73ecc3ed61fc99e27e verdict=APPROVED blocking=0 major=0 minor=6 -->

**Audit Verdict:** APPROVED (0 blocking, 6 non-blocking)

# Cold-Firewall Audit — PR-381 (Round 1)

- **Branch:** `feat/pr-381-u8g2gl-cutover-and-retire-legacy`
- **Base Branch:** `feat/pr-380-u8g2gl-module-and-system-ui` (`7bfff27db9c9e965e5f805eac8908c42634b88a7`)
- **Audited HEAD:** `6d1a2830046e92ef76648a73ecc3ed61fc99e27e`
- **Verdict:** **APPROVED** (0 blocking, 6 non-blocking)


## 1. Five-Axis Audit Summary

1. **Charter Scope & Hygiene — PASS (1 minor note)**
   - Every committed path in `7bfff27d..6d1a2830` is within `charter.allowed_modules` or `.agents/plugins/principal-architect-workspace/pr-381-u8g2gl-cutover-and-retire-legacy/`.
   - Zero `*_u8g2gl` duplicate `[env:*]` targets, zero `WITH_U8G2GL_INPUT` occurrences outside `.agents/`, zero `docs/developer/` edits, zero stray committed artifacts.
   - Minor duplication in `test/test_unit/test_mcpServer/{test_native_u8g2_hooks.h,u8g2_native_stubs.c}` (`NON-BLOCKING-6`).

2. **Invariants & Cut-Over Completeness — PASS (4 non-blocking notes)**
   - `WITH_DISPLAY_U8G2([^G]|G[^L]|$)` outside `.agents/`, `docs/`, `.memory/`, and `CHANGELOG.md` matches **only** the fail-loud `#error` guard in `hardware/_common/board_contract.h:48-49` and `README.md:87` (`README.md` and `docs/` belong to `PR-382`). Mutual exclusion `#if defined(WITH_DISPLAY_U8G2GL) && defined(WITH_DISPLAY_LVGL)` `#error` is enforced at `hardware/_common/board_contract.h:52-54`.
   - `modules/U8G2Display/` and `test/test_unit/test_u8g2Display/` are fully deleted. `modules/U8G2GLDisplay/web/carousel.js` moved atomically (`R098`), wired in `registerTabs()` (`order=30`, `/carousel.js`) and `registerRoutes()` (`/carousel.js`), with unique basenames across all `modules/*/web/`.
   - `modules/U8G2GLDisplay/library.json` declares `{ "name": "U8G2GLUI" }` with zero hardcoded relative `-I../../uidesign/...` path; `u8g2gl_ui_sources.cpp` deleted.
   - Single `ui_` namespace constraint honored: root and `template-app` resolve `uidesign/ssd1322-256x64`; `sample-app` owns `sample-app/uidesign/ssd1322-256x64` (no `../uidesign`), containing the 8 contracted screens + `screen_weather.xml`.
   - Full 40-char upstream pin `f1882b87f2130c83ea78afe9b7428ec49813d73a` used across all 7 dependency/config sites.
   - Thread safety (`U8G2GLDisplay.{hpp,cpp}`): FIFO `_pendingControlQueue`, owned-`std::string` `_statusSnapshot`, cached atomics for `getBrightness()`/`isDimmed()`/`isSleeping()`, zero nested mutexes. `captureStoredPNG()` documents its 8 KiB httpd stack OOM rationale.
   - `WeatherScreenController`: `#include "ui.hpp"` first, null/no-data safe, stack buffers, change-deduplicated `ui_set_*`, captureless static EventBus callback (`NON-BLOCKING-3` notes `std::string` return-by-value on `IWeatherDataProvider`).

3. **Test Quality & Anti-Reward-Hacking — PASS (1 non-blocking note)**
   - `test_displayMcpTools.cpp` tests the real `U8G2GLDisplayModule`; `u8g2_module_mcp_stubs.cpp` deleted.
   - `test_lifecycle.cpp` checks `Carousel` tab metadata and invokes `display_control`/`display_status` end-to-end (deferral, clamping, sleep/wake).
   - `test_carousel_and_events.cpp` splits boot reopen tests and adds `ClearModalWhileDimmedPreservesDimContrast`.
   - `test_diagnostics.cpp` adds `ReadDiagnosticsInputsNullWifiManagerReturnsSafeDefaults`.
   - `scripts/check_doc_cpp_samples.py` adds only 2 minimal legacy exemptions (`docs/developer/custom-branding.md:178`, `docs/developer/sample-app-walkthrough.md:602`) deferred to `PR-382`.

4. **CI & Tooling Correctness — PASS**
   - `.github/workflows/ci.yml` passes `ruby -ryaml`, bumps `pio-*-v3` -> `pio-*-v4`, adds `esp32s3nano_ble_ota`, preserves `pathb_smoke: true` and `check_firmware_size.py` gates.

5. **Security / Safety / Residuals — PASS**
   - Zero leaked secrets, zero unsafe `strcpy`/`strcat`/`sprintf`/`vsprintf`/`gets` calls in modified/added C/C++ files.


## 2. PR-380 Audit R2 Carry-Over Disposition

| PR-380 R2 ID | Status in PR-381 | Evidence |
|---|---|---|
| `NON-BLOCKING-1` | **RESOLVED** | Split tests + `ClearModalWhileDimmedPreservesDimContrast` in `test_carousel_and_events.cpp`. |
| `NON-BLOCKING-2` | **RESOLVED (module) / RESIDUAL (helper)** | `_pendingControlQueue` + `_statusSnapshot` + cached atomics; `DisplayServiceHelper::registerBrightnessRoute()` remains (`NON-BLOCKING-2`). |
| `NON-BLOCKING-3` | **DOCUMENTED** | `captureStoredPNG()` documents 8 KiB httpd stack OOM rationale (`U8G2GLDisplay.cpp:674-680`). |
| `NON-BLOCKING-4` | **MOSTLY RESOLVED** | `display_control`/`display_status` and `readDiagnosticsInputs(nullptr)` tested; HTTP route lambdas optional (`NON-BLOCKING-5`). |
| `NON-BLOCKING-5` | **RESOLVED** | `modules/U8G2GLDisplay/library.json` uses `{ "name": "U8G2GLUI" }`. |


## 3. Independent Verification & Recorded Build/Test Evidence

- `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
- `/usr/local/bin/python3 -m pytest scripts/tests/ -q`: `377 passed in 4.09s`
- `python3 scripts/check_doc_cpp_samples.py`: `38 files, 224 blocks, 50 contracts PASSED, 40 samples PASSED, 134 SKIPPED, 0 FAILED`
- `python3 scripts/run_web_tests.py`: `All web tests passed (111 passed)`
- `cli.js validate` / `generate --check` on `sample-app/uidesign/ssd1322-256x64/u8g2gl`: `0 errors, 0 warnings`, up to date
- `ruby -ryaml`: `ci.yml YAML OK`
- `native` (`test-2026-12-25T15-34-26-720Z-2eb9bcc0.log`): `991/991 test cases succeeded`
- `native_ha` (`test-2026-12-25T15-36-04-227Z-1d2fcbe2.log`): `1015/1015 test cases succeeded`

| Project / Env | Baseline Flash (RAM) | PR-381 Flash (RAM) | Flash Delta | Status |
|---|---:|---:|---:|---|
| root `esp32dev` | 1369275 B / 87.1% (59424 B) | 1390355 B / 88.4% (59576 B) | +21080 B | SUCCESS |
| root `esp32dev_ha` | — | 1442631 B / 91.7% (59952 B) | — | SUCCESS |
| root `esp32dev_ota` | 1463971 B / 93.1% (66280 B) | 1485979 B / 94.5% (66512 B) | +22008 B | SUCCESS |
| root `esp32s3nano` | 1399931 B / 33.4% (61676 B) | 1420279 B / 33.9% (61844 B) | +20348 B | SUCCESS |
| root `esp32s3nano_ble_ota` | 1817967 B / 43.3% (72100 B) | 1839451 B / 43.9% (72324 B) | +21484 B | SUCCESS |
| root `crowpanel-128-rotary` | 1947743 B / 46.4% (66068 B) | 1947775 B / 46.4% (66068 B) | +32 B | SUCCESS |
| `sample-app` `esp32dev` | 1462463 B / 93.0% (59668 B) | 1482803 B / 94.3% (59948 B) | +20340 B | SUCCESS |
| `sample-app` `esp32dev_all_on` | 1553719 B / 98.8% INFO (65020 B) | 1550711 B / 98.6% WARN (67876 B) | 100.8% INFO -> WARN | SUCCESS |
| `sample-app` `esp32dev_all_off` | — | 1482847 B / 94.3% (59948 B) | — | SUCCESS |
| `sample-app` `esp32s3nano` | — | 1498735 B / 35.7% (62332 B) | — | SUCCESS |
| `sample-app` `esp32s3nano_ble` | 1803847 B / 43.0% (65676 B) | 1826127 B / 43.5% (65988 B) | +22280 B | SUCCESS |
| `template-app` `esp32dev` | 1329039 B / 84.5% (57908 B) | 1350107 B / 85.8% (58052 B) | +21068 B | SUCCESS |
| `template-app` `esp32dev_all_on` | — | 1505963 B / 95.7% (66100 B) | — | SUCCESS |
| `template-app` `esp32dev_all_off` | — | 1350107 B / 85.8% (58052 B) | — | SUCCESS |
| `template-app` `esp32s3nano` | — | 1365767 B / 32.6% (60268 B) | — | SUCCESS |
| `tmp/pathb-smoke` `esp32dev` | — | 1350107 B / 85.8% (58052 B) | matches `template-app` | SUCCESS |

**Reminder (Pre-Merge Gate):** Physical hardware bench verification on `esp32s3nano` + `esp32dev` SSD1322 (Tag -> Build -> Flash per `.agents/rules/03-versioning.md`) remains mandatory before final human merge.
