---
schema_version: 1
pr_id: PR-380
github_pr: null
audit_round: 1
head_sha: 95ba27fe9dbdbbef7c06c4b437ed3082f976ded1
auditor_harness: antigravity
verdict: CHANGES_REQUESTED
findings:
- id: BLOCKING-1
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/screens/SystemScreens.cpp
  line_range: L90-L108
  summary: BootScreenController::setStatus() never resets _complete = false (and only
    sets _loading = true when _activated && elapsed >= _splashDurationMs). Because
    BootScreenController::isExpired() returns _complete and clearStatus() calls _bootScreen.setComplete(),
    every post-boot DISPLAY_MESSAGE or reportStatus() call pushes _bootScreen as _modal
    in _drainPendingEvents() and is immediately cleared on the exact same tick() before
    any frame renders. If display.message arrives before activate() or within _splashDurationMs,
    boot_status also stays hidden behind the logo.
  remediation: Reset _complete = false inside BootScreenController::setStatus() (or
    via a dedicated showMessage()/reopen helper), set _loading = true and call ui_set_sys_boot_loading(true)
    when showing a runtime DISPLAY_MESSAGE, and add a regression test in test_carousel_and_events.cpp
    that calls clearStatus() before publishing DISPLAY_MESSAGE and asserts _bootScreen
    remains visible after tick() with sys_boot_loading == true and sys_boot_status
    set.
- id: NON-BLOCKING-1
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L700-L711
  summary: applyConfig() guards the new-style timeout branch with !section["dimTimeout"].isNull(),
    so a JSON config specifying only blankTimeout falls into the default else branch
    and overwrites blankTimeout with 300000UL (matches legacy U8G2Display.cpp:554).
  remediation: Check !section["dimTimeout"].isNull() || !section["blankTimeout"].isNull()
    so blankTimeout-only overrides are preserved.
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L438-L444
  summary: clearModal() unconditionally calls _u8g2.setContrast(_brightness) even
    when _screensaver.isDimmed() or _screensaver.isBlanked() is true.
  remediation: Only restore _u8g2.setContrast(_brightness) when !_screensaver.isActive().
- id: NON-BLOCKING-3
  axis: invariants
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L834-L1174
  summary: HTTP handlers and MCP callbacks read/mutate _u8g2, _carousel, and _screensaver
    from the HTTP/MCP task thread without synchronization against tick() (matches
    legacy U8G2Display.cpp); _frameSnapshot is properly mutex-protected.
  remediation: Consider deferring mutating HTTP/MCP actions to the main-loop tick()
    queue or guarding shared state in PR-381 or a follow-up.
- id: NON-BLOCKING-4
  axis: invariants
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
  line_range: L548-L551
  summary: captureStoredPNG() returns false even though DisplayServiceHelper::capturePNGToStream()
    falls back to it when DeepStackExecutor is unavailable (matches legacy U8G2Display.hpp:543).
  remediation: Optionally delegate captureStoredPNG(sink) to capturePNG(sink) on hardware
    builds.
- id: NON-BLOCKING-5
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  line_range: L118-L141
  summary: registerRoutes() HTTP handlers and registerMCPTools() callbacks are checked
    only for registration, not invoked for validation/clamping paths; readDiagnosticsInputs()/DiagnosticsScreen::configure()
    are covered in test/render/main.cpp rather than test_diagnostics.cpp.
  remediation: Optional follow-up tests invoking MCP/HTTP handlers and unit-testing
    readDiagnosticsInputs().
- id: NON-BLOCKING-6
  axis: scope_hygiene
  file_path: modules/U8G2GLDisplay/library.json
  line_range: L25-L29
  summary: 'Hardcodes -I../../uidesign/ssd1322-256x64/u8g2gl/generated (tracked in
    PROJECT.md PR-380->PR-381 handoff checklist). Also informational: u8g2gl_generated_config.h:4
    records local CLI generator 0.47.14 while enforcing U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0,
    29, 8); PROJECT.md Section 3 table lists original WO-380.1..4 while frontmatter/Section
    4 record WO-380.5..7; _onAppConfiguring copies raw const char* pointers backed
    by Application member buffers.'
  remediation: Replace hardcoded relative -I path with U8G2GLUI dependency in PR-381.
---

<!-- pa:audit pr_id=PR-380 round=1 head_sha=95ba27fe9dbdbbef7c06c4b437ed3082f976ded1 verdict=CHANGES_REQUESTED blocking=1 major=0 minor=6 -->

**Audit Verdict:** CHANGES_REQUESTED (1 blocking, 6 non-blocking)

# Cold-Firewall Audit — PR-380 (Round 1)

- **Branch:** `feat/pr-380-u8g2gl-module-and-system-ui`
- **Base Branch:** `main` (`4513fcc640f0007a7a6c27b2b50b678cf4d82af0`)
- **Audited HEAD:** `95ba27fe9dbdbbef7c06c4b437ed3082f976ded1`
- **Verdict:** **CHANGES_REQUESTED** (1 blocking, 6 non-blocking)

See YAML frontmatter findings above for exact file paths, line ranges, and remediation requirements.
