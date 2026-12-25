---
schema_version: 1
pr_id: PR-380
github_pr: null
audit_round: 2
head_sha: 2c3364ef7d1dbb075e0c6412a04e428d00f19955
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
  line_range: L416-L450
  summary: Round 1 BLOCKING-1 and NON-BLOCKING-1 are fixed with regression tests,
    and NON-BLOCKING-2 is fixed in code; however, DisplayMessageAndReportStatusReopenBootScreenAfterClear
    calls DISPLAY_MESSAGE before reportStatus() (leaving _loading == true carried
    over), clearModal() skipping setContrast() while _screensaver.isActive() lacks
    a dedicated unit test, and a blankTimeout-only override smaller than default dimTimeout
    (150000 ms) blanks on the tick immediately after dimming (safe, no underflow).
  remediation: 'Optional follow-up: split reportStatus() into a separate test case,
    add a clearModal()-while-dimmed contrast regression test, and clamp dimTimeout
    <= blankTimeout if desired.'
- id: NON-BLOCKING-2
  axis: invariants
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L836-L1176
  summary: 'Carried over from Round 1 NON-BLOCKING-3: HTTP handlers and MCP callbacks
    read/mutate _u8g2, _carousel, and _screensaver from the HTTP/MCP task thread without
    synchronization against tick() (matches legacy U8G2Display.cpp); _frameSnapshot
    is properly mutex-protected.'
  remediation: Consider deferring mutating HTTP/MCP actions to the main-loop tick()
    queue or guarding shared state in PR-381 or a follow-up.
- id: NON-BLOCKING-3
  axis: invariants
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L550-L553
  summary: 'Carried over from Round 1 NON-BLOCKING-4: captureStoredPNG() returns false
    even though DisplayServiceHelper::capturePNGToStream() falls back to it when DeepStackExecutor
    is unavailable (matches legacy U8G2Display.hpp:543).'
  remediation: Optionally delegate captureStoredPNG(sink) to capturePNG(sink) on hardware
    builds.
- id: NON-BLOCKING-4
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  line_range: L118-L141
  summary: 'Carried over from Round 1 NON-BLOCKING-5: registerRoutes() HTTP handlers
    and registerMCPTools() callbacks are checked only for registration, not invoked
    for validation/clamping paths; readDiagnosticsInputs()/DiagnosticsScreen::configure()
    are covered in test/render/main.cpp rather than test_diagnostics.cpp.'
  remediation: Optional follow-up tests invoking MCP/HTTP handlers and unit-testing
    readDiagnosticsInputs().
- id: NON-BLOCKING-5
  axis: scope_hygiene
  file_path: modules/U8G2GLDisplay/library.json
  line_range: L25-L29
  summary: 'Carried over from Round 1 NON-BLOCKING-6: hardcodes -I../../uidesign/ssd1322-256x64/u8g2gl/generated
    (tracked in PROJECT.md PR-380->PR-381 handoff checklist). Informational: u8g2gl_generated_config.h:4
    records local CLI generator 0.47.14 while enforcing U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0,
    29, 8) and U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7); tmp/render-out/summary.json used
    U8G2GL_SOURCE_DIR override (host unit tests ran against pinned f1882b87). PROJECT.md
    Section 3 table now matches WO-380.1..8.'
  remediation: Replace hardcoded relative -I path with U8G2GLUI dependency in PR-381.
---

<!-- pa:audit pr_id=PR-380 round=2 head_sha=2c3364ef7d1dbb075e0c6412a04e428d00f19955 verdict=APPROVED blocking=0 major=0 minor=5 -->

**Audit Verdict:** APPROVED (0 blocking, 5 non-blocking)

# Cold-Firewall Audit — PR-380 (Round 2)

- **Branch:** `feat/pr-380-u8g2gl-module-and-system-ui`
- **Base Branch:** `main` (`4513fcc640f0007a7a6c27b2b50b678cf4d82af0`)
- **Audited HEAD:** `2c3364ef7d1dbb075e0c6412a04e428d00f19955`
- **Remediation Verified:** `0cd19d3ffb75bfbb8a40418376707258911c1dfa` (`WO-380.8`)
- **Verdict:** **APPROVED** (0 blocking, 5 non-blocking)


## Round 1 Remediation Verification (`0cd19d3f`)

- **`BLOCKING-1` — RESOLVED:** `BootScreenController::setStatus()` (`SystemScreens.cpp:91`) resets `_complete = false`; `BootScreenController::showMessage()` (`SystemScreens.cpp:111-117`) sets `_complete = false`, `_loading = true`, `ui_set_sys_boot_loading(true)`, `ui_set_sys_boot_status(...)`, and `ui_set_sys_boot_progress(0)`; `_drainPendingEvents()` (`U8G2GLDisplay.cpp:276`) calls `_bootScreen.showMessage(msgBuf)` before `showModal(&_bootScreen)`. Verified by `DisplayMessageAndReportStatusReopenBootScreenAfterClear` (`test_carousel_and_events.cpp:416-450`).
- **`NON-BLOCKING-1` — RESOLVED:** `applyConfig()` (`U8G2GLDisplay.cpp:702`) checks `!section["dimTimeout"].isNull() || !section["blankTimeout"].isNull()`, verified by `BlankTimeoutOnlyOverridePreserved` (`test_config.cpp:103-114`).
- **`NON-BLOCKING-2` — RESOLVED (code):** `clearModal()` (`U8G2GLDisplay.cpp:442-444`) restores `_u8g2.setContrast(_brightness)` only when `!_screensaver.isActive()`.


## Verification Summary

- `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
- `/usr/local/bin/python3 -m pytest scripts/tests/test_u8g2gl_generate.py -q`: `30 passed in 0.02s`
- `cli.js validate` / `generate --check`: `0 errors, 0 warnings`, up to date (`target 'ssd1322'`)
- `test_unit/test_u8g2glDisplay` (`latest-test.log`): `28/28 PASSED` (`3.269s`); prior full `native` run pre-WO8: `1206/1206 PASSED`
- `tmp/render-out/summary.json`: `16/16` deterministic non-blank PBM frames (`middle_dot_check: glyph_present=true, sep_lit_pixels=2, dot_added_pixels=2`)
