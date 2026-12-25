---
schema_version: 1
wo_id: WO-382.3
pr_id: PR-382
title: Migrate docs/developer/ guides from retired U8G2Display to U8G2GLDisplay
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- docs/developer/custom-branding.md
- docs/developer/sample-app-walkthrough.md
- docs/developer/architecture-overview.md
- docs/developer/hardware-setup.md
- docs/developer/custom-boards.md
- docs/developer/using-optional-modules.md
- docs/developer/testing.md
- docs/developer/mcp-server.md
- docs/developer/event-bus.md
- docs/developer/coding-patterns.md
- docs/developer/embedded-safety.md
- docs/developer/creating-a-module.md
- docs/developer/fetch-context-contract.md
- docs/developer/adr/adr-interface-placement.md
- docs/developer/adr/adr-ota-maintenance-boot.md
forbidden_files:
- docs/developer/README.md
- docs/developer/adr/adr-u8g2gl-display-integration.md
- modules/**
- scripts/**
- .github/**
- README.md
- CHANGELOG.md
- .agents/skills/**
required_skills:
- framework-expert
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  docs/developer/custom-branding.md docs/developer/sample-app-walkthrough.md docs/developer/architecture-overview.md
  docs/developer/hardware-setup.md docs/developer/custom-boards.md docs/developer/using-optional-modules.md
  docs/developer/testing.md docs/developer/mcp-server.md docs/developer/event-bus.md
  docs/developer/coding-patterns.md docs/developer/embedded-safety.md docs/developer/creating-a-module.md
  docs/developer/fetch-context-contract.md docs/developer/adr/adr-interface-placement.md
  docs/developer/adr/adr-ota-maintenance-boot.md
max_attempts: 5
max_structural_failures: 2
spec_hash: 224ca004ad872ce6cbf49f32b15caa38c70407471423ceea1d9608749e9b3ae8
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - docs/developer/custom-branding.md
  - docs/developer/sample-app-walkthrough.md
  - docs/developer/architecture-overview.md
  - docs/developer/hardware-setup.md
  - docs/developer/custom-boards.md
  - docs/developer/using-optional-modules.md
  - docs/developer/testing.md
  - docs/developer/mcp-server.md
  - docs/developer/event-bus.md
  - docs/developer/coding-patterns.md
  - docs/developer/embedded-safety.md
  - docs/developer/creating-a-module.md
  - docs/developer/fetch-context-contract.md
  - docs/developer/adr/adr-interface-placement.md
  - docs/developer/adr/adr-ota-maintenance-boot.md
  verification_summary: 'doc_lint.py: 117 files scanned, exit 0. check_doc_cpp_samples.py
    with read-only -I paths to main workspace .pio/libdeps/native/: passed=38 skipped=68
    failed=0 (exit 0). Direct clang++ -std=c++17 -fsyntax-only check of edited C++
    snippets: SNIPPETS_OK. Bare check_doc_cpp_samples.py inside this worktree fails
    only on missing .pio/libdeps/native/ (ArduinoJson.h not found, 7 blocks). pa wo
    verify rejected scope hygiene due to pre-existing dirty files under .agents/plugins/principal-architect-workspace/pr-144..pr-380/
    and untracked programme-u8g2gl-display/PROGRAM.md inherited from parent worktree;
    no .state/ directory exists in this worktree. Receipt to be stamped by Tier 2
    PA after cherry-pick.'
  out_of_scope_findings:
  - 'scripts/check_doc_cpp_samples.py lines 44-45 retain the 2 legacy KNOWN_SPEC_EXEMPTIONS
    for (docs/developer/custom-branding.md, 178) and (docs/developer/sample-app-walkthrough.md,
    602); untouched per forbidden_files (scripts/**).'
  - 'Isolated worktree lacks .pio/libdeps/native/ and .agents/plugins/principal-architect-workspace/.state/
    and carries pre-existing dirty files in pr-144..pr-380/ and programme-u8g2gl-display/PROGRAM.md
    (untouched).'
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-382.3 — Migrate docs/developer/ guides from retired U8G2Display to U8G2GLDisplay

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) updating all 15 affected existing developer guides and ADRs under `docs/developer/` to replace retired `U8G2Display`, `IDisplayBoard`, `IU8G2SystemScreens`, `WITH_DISPLAY_U8G2`, `CarouselEngine` (legacy), `WeatherClockBoard`, and `modules/U8G2Display/` links with the live `U8G2GLDisplayModule`, `IU8G2GLScreen`, `U8G2GLCarouselEngine`, `U8G2GLScreensaverController`, `U8G2GLFaultScreen`, `U8G2GLUI`, `WITH_DISPLAY_U8G2GL`, `WITH_U8G2GL_INPUT`, and `WeatherScreenController` architecture.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict — exactly these 15 files):**
  - `docs/developer/custom-branding.md`
  - `docs/developer/sample-app-walkthrough.md`
  - `docs/developer/architecture-overview.md`
  - `docs/developer/hardware-setup.md`
  - `docs/developer/custom-boards.md`
  - `docs/developer/using-optional-modules.md`
  - `docs/developer/testing.md`
  - `docs/developer/mcp-server.md`
  - `docs/developer/event-bus.md`
  - `docs/developer/coding-patterns.md`
  - `docs/developer/embedded-safety.md`
  - `docs/developer/creating-a-module.md`
  - `docs/developer/fetch-context-contract.md`
  - `docs/developer/adr/adr-interface-placement.md`
  - `docs/developer/adr/adr-ota-maintenance-boot.md`
- **Do NOT touch** `docs/developer/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `modules/`, `scripts/`, `.github/`, `README.md`, `CHANGELOG.md`, or `.agents/skills/`.
- **Historical ADR honesty:** In `adr-interface-placement.md`, keep the historical `IDisplayBoard` decision intact and annotate it as retired in `PR-381`, superseded by `IU8G2GLScreen` in `modules/U8G2GLDisplay/` (still a module-local extension point). In `adr-ota-maintenance-boot.md`, update the module table row to `LVGLDisplayModule` / `U8G2GLDisplayModule` (noting `U8G2DisplayModule` was renamed/replaced in `PR-381`).
- **Doc C++ sample checker compliance:** Every C++ code block in `custom-branding.md` and `sample-app-walkthrough.md` (and all 15 files) MUST pass `python3 scripts/check_doc_cpp_samples.py` with `0 FAILED` (check real headers: `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `modules/U8G2GLDisplay/IU8G2GLScreen.hpp`, `sample-app/src/WeatherScreenController.hpp` before writing snippets!).
- **Do NOT** edit `scripts/check_doc_cpp_samples.py` (out of `PR-382` scope — removing the 2 legacy exemptions is logged as a follow-up in `WO-382.2`/`WO-382.4`).

## 3. Line-Item Instructions

1. First run `rg -n "U8G2Display|IDisplayBoard|IU8G2SystemScreens|WITH_DISPLAY_U8G2\b|U8G2BootLogo|WeatherClockBoard|WeatherBoard|CarouselEngine" docs/developer/` (excluding `README.md` and `adr-u8g2gl-display-integration.md`) to locate every single stale reference.
2. Read the real `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `modules/U8G2GLDisplay/IU8G2GLScreen.hpp`, and `sample-app/src/WeatherScreenController.{hpp,cpp}` so every signature, constructor argument, include path, and method name is 100% accurate.
3. Update `docs/developer/custom-branding.md`:
   - Constructor signature: `U8G2GLDisplayModule(const BootBranding* branding = nullptr, const U8G2GLBootLogo* bootLogo = nullptr, u8g2gl_tick_cb_t tickCb = nullptr);`
   - `U8G2GLBootLogo` defined inline in `modules/U8G2GLDisplay/U8G2GLDisplay.hpp` (note: boot splash uses the `ui_image_cblabs_logo` XBM resource compiled via U8G2GL UI XML, while `U8G2GLBootLogo` remains an optional metadata/override descriptor).
   - Replace the retired `IU8G2SystemScreens` section with declarative U8G2GL XML system screen customization (`uidesign/ssd1322-256x64/u8g2gl/`, 8 contracted screens, `sys_*` subjects, `U8G2GLUI` via `lib_extra_dirs`, `scripts/u8g2gl_generate.py`, `U8G2GLFaultScreen` fallback solely on `!ui_display_matches(_u8g2)`).
   - Update checklist item 3 accordingly.
4. Update `docs/developer/sample-app-walkthrough.md`:
   - Replace `WeatherClockBoard` / `IDisplayBoard` with `WeatherScreenController` (`IU8G2GLScreen`) driving declarative `ui_screen_weather` from `sample-app/uidesign/ssd1322-256x64/u8g2gl/screen_weather.xml` via `IWeatherDataProvider` and `EventBus` (`weather.updated`), registered via `displayModule.getCarousel().add(&weatherScreen)` (check exact `sample-app/src/main.cpp` lines first!).
   - Verify the legacy audit note at line ~799 doesn't prescribe retired APIs (mark as historical or update cleanly).
5. Update the remaining 13 files (`architecture-overview.md`, `hardware-setup.md`, `custom-boards.md`, `using-optional-modules.md`, `testing.md`, `mcp-server.md`, `event-bus.md`, `coding-patterns.md`, `embedded-safety.md`, `creating-a-module.md`, `fetch-context-contract.md`, `adr-interface-placement.md`, `adr-ota-maintenance-boot.md`):
   - Replace `U8G2DisplayModule` -> `U8G2GLDisplayModule`, `modules/U8G2Display/U8G2Display.hpp` -> `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `IDisplayBoard` -> `IU8G2GLScreen` (`modules/U8G2GLDisplay/IU8G2GLScreen.hpp`), `CarouselEngine` -> `U8G2GLCarouselEngine`, `U8G2DisplayEvents` -> `U8G2GLDisplayEvents`, `WITH_DISPLAY_U8G2` -> `WITH_DISPLAY_U8G2GL` (mentioning opt-in `WITH_U8G2GL_INPUT` where relevant, e.g., `using-optional-modules.md`, `testing.md`, `custom-boards.md`, `hardware-setup.md`).
   - Fix any broken relative links (`../../modules/U8G2Display/...` -> `../../modules/U8G2GLDisplay/...`).
   - Double-check `using-optional-modules.md` lines 96–260 and 516: update method names to match real `IU8G2GLScreen` (`screen()`, `isExpired()`, `canAdvance()`, `getScreenName()`, `onActivate()`, `onDeactivate()`, `tick(uint32_t)`) and `U8G2GLCarouselEngine` (`add()`, `remove()`, `show()`, etc. — NOT `addBoard()`/`removeBoard()`!).
   - Mention the `#error` guard in `hardware/_common/board_contract.h` if `WITH_DISPLAY_U8G2` is still defined, and mutual exclusion with `WITH_DISPLAY_LVGL`.
6. Finish with `rg -n "U8G2Display|IDisplayBoard|IU8G2SystemScreens|WITH_DISPLAY_U8G2\b|U8G2BootLogo|WeatherClockBoard" <your 15 files>` to confirm only intentional historical notes remain (e.g. migration note about the `#error` guard and historical ADR rows).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py <all 15 files>`.
- Verify `0 FAILED` on all 15 files. (If `doc_lint.py` reports links outside your 15 files, note them accurately.)
- Call `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-382.3"`), commit your 15 files, and complete `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** Completed (15 `allowed_files` migrated; pending Tier 2 PA cherry-pick + receipt stamp in main workspace where `.pio/libdeps/native/` and `.state/` reside).
- **Files modified (exact 15 `allowed_files`):**
  - `docs/developer/custom-branding.md`
  - `docs/developer/sample-app-walkthrough.md`
  - `docs/developer/architecture-overview.md`
  - `docs/developer/hardware-setup.md`
  - `docs/developer/custom-boards.md`
  - `docs/developer/using-optional-modules.md`
  - `docs/developer/testing.md`
  - `docs/developer/mcp-server.md`
  - `docs/developer/event-bus.md`
  - `docs/developer/coding-patterns.md`
  - `docs/developer/embedded-safety.md`
  - `docs/developer/creating-a-module.md`
  - `docs/developer/fetch-context-contract.md`
  - `docs/developer/adr/adr-interface-placement.md`
  - `docs/developer/adr/adr-ota-maintenance-boot.md`
- **Verification:**
  - `python3 scripts/doc_lint.py --verbose`: exit 0 (`Scanned 117 files in 0.163 seconds.`).
  - `check_doc_cpp_samples.py` logic against all 15 files with read-only `-I` paths pointing to `/Users/mcneillm/Documents/Projects/esp32-app-foundation/.pio/libdeps/native/{ArduinoJson/src,U8g2/src,U8g2/src/clib,u8g2gl/src}`: `passed=38 skipped=68 failed=0` (exit 0).
  - Direct `clang++ -std=c++17 -fsyntax-only` check of edited `U8G2GLDisplayModule`, `IU8G2GLScreen` (`SampleWeatherScreen`), and `U8G2GLCarouselEngine` snippets: `SNIPPETS_OK` (exit 0).
  - Residual `rg` scan confirmed only live identifiers (`U8G2GLCarouselEngine`, `U8G2GLDisplayEvents::DISPLAY_BOARD_CHANGED`, `DisplayBoardChangedPayload`) and intentional historical / `#error` migration notes remain across all 15 files.
  - Bare `python3 scripts/check_doc_cpp_samples.py <15 files>` inside this worktree failed with `7 FAILED` solely due to missing `.pio/libdeps/native/` (`fatal error: 'ArduinoJson.h' file not found`).
  - `pa wo verify WO-382.3 --path "$(pwd)"` failed scope hygiene solely due to pre-existing dirty files under `.agents/plugins/principal-architect-workspace/pr-144..pr-380/` and untracked `programme-u8g2gl-display/PROGRAM.md` inherited from the parent worktree snapshot (and `.state/` is absent in this worktree). No receipt ID was fabricated.
- **Out-of-scope follow-ups:**
  - Remove the 2 retired `KNOWN_SPEC_EXEMPTIONS` entries in `scripts/check_doc_cpp_samples.py` (lines 44–45) in a follow-up PR (`scripts/**` is forbidden in `WO-382.3`).
  - Re-run `python3 scripts/check_doc_cpp_samples.py <15 files>` and `pa wo verify WO-382.3` on the main workspace branch after cherry-pick integration.
