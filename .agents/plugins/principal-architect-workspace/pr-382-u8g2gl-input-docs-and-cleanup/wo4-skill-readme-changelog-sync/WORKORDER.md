---
schema_version: 1
wo_id: WO-382.4
pr_id: PR-382
title: Sync framework-expert skill, root README.md, and CHANGELOG.md (breaking SemVer
  + migration)
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- .agents/skills/framework-expert/SKILL.md
- .agents/skills/framework-expert/skill_manifest.json
- .agents/skills/framework-expert/coding-patterns/hierarchical-object-model.md
- .agents/skills/framework-expert/coding-patterns/overview.md
- .agents/skills/framework-expert/coding-patterns/style-guide.md
- .agents/skills/framework-expert/embedded-safety/rejected-approaches.md
- .agents/skills/framework-expert/guides/app-developer-quickstart.md
- .agents/skills/framework-expert/guides/bootstrap.md
- .agents/skills/framework-expert/guides/design-spec.md
- .agents/skills/framework-expert/guides/module-developer-guide.md
- .agents/skills/framework-expert/interfaces/data-source.md
- .agents/skills/framework-expert/interfaces/display-board.md
- .agents/skills/framework-expert/interfaces/display-module.md
- .agents/skills/framework-expert/references/build-system.md
- .agents/skills/framework-expert/references/coding-discipline.md
- .agents/skills/framework-expert/references/contribution-protocol.md
- .agents/skills/framework-expert/references/issue-management.md
- .agents/skills/framework-expert/systems/display/carousel.md
- .agents/skills/framework-expert/systems/display/custom-boards.md
- .agents/skills/framework-expert/systems/display/lvgl-display.md
- .agents/skills/framework-expert/systems/display/overview.md
- .agents/skills/framework-expert/systems/display/replacing-the-display.md
- .agents/skills/framework-expert/systems/display/screensaver.md
- .agents/skills/framework-expert/systems/display/u8g2gl-display.md
- .agents/skills/framework-expert/systems/event-bus/framework-topics.md
- .agents/skills/framework-expert/systems/mcp-server/overview.md
- README.md
- CHANGELOG.md
forbidden_files:
- docs/developer/**
- modules/**
- platformio.ini
- scripts/**
- .github/**
- hardware/**
- sample-app/**
- template-app/**
required_skills:
- framework-expert
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  README.md CHANGELOG.md .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  && python3 -m json.tool .agents/skills/framework-expert/skill_manifest.json > /dev/null
max_attempts: 5
max_structural_failures: 2
spec_hash: 53a2f06c591dac0d6a37bc4075390e1f0a66ea649959189880fbde670500bd5b
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - .agents/skills/framework-expert/SKILL.md
  - .agents/skills/framework-expert/skill_manifest.json
  - .agents/skills/framework-expert/coding-patterns/hierarchical-object-model.md
  - .agents/skills/framework-expert/coding-patterns/overview.md
  - .agents/skills/framework-expert/coding-patterns/style-guide.md
  - .agents/skills/framework-expert/embedded-safety/rejected-approaches.md
  - .agents/skills/framework-expert/guides/app-developer-quickstart.md
  - .agents/skills/framework-expert/guides/bootstrap.md
  - .agents/skills/framework-expert/guides/design-spec.md
  - .agents/skills/framework-expert/guides/module-developer-guide.md
  - .agents/skills/framework-expert/interfaces/data-source.md
  - .agents/skills/framework-expert/interfaces/display-board.md
  - .agents/skills/framework-expert/interfaces/display-module.md
  - .agents/skills/framework-expert/references/build-system.md
  - .agents/skills/framework-expert/references/coding-discipline.md
  - .agents/skills/framework-expert/references/contribution-protocol.md
  - .agents/skills/framework-expert/references/issue-management.md
  - .agents/skills/framework-expert/systems/display/carousel.md
  - .agents/skills/framework-expert/systems/display/custom-boards.md
  - .agents/skills/framework-expert/systems/display/lvgl-display.md
  - .agents/skills/framework-expert/systems/display/overview.md
  - .agents/skills/framework-expert/systems/display/replacing-the-display.md
  - .agents/skills/framework-expert/systems/display/screensaver.md
  - .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  - .agents/skills/framework-expert/systems/event-bus/framework-topics.md
  - .agents/skills/framework-expert/systems/mcp-server/overview.md
  - README.md
  - CHANGELOG.md
  verification_summary: "doc_lint.py passed; check_doc_cpp_samples.py passed (3 files, 1 skipped, 0 failed); skill_manifest.json valid JSON; pa wo verify blocked by pre-existing dirty .agents/plugins/principal-architect-workspace/ files in branched worktree (untouched)"
---

# WO-382.4 — Sync framework-expert skill, root README.md, and CHANGELOG.md (breaking SemVer + migration)

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) syncing:
1. `.agents/skills/framework-expert/` (updating all stale `U8G2Display`/`IDisplayBoard`/`IU8G2SystemScreens`/`WITH_DISPLAY_U8G2` references to `U8G2GLDisplay`/`IU8G2GLScreen`/`WITH_DISPLAY_U8G2GL`/`WITH_U8G2GL_INPUT`/`uidesign/`, adding `systems/display/u8g2gl-display.md`, registering it in `skill_manifest.json`, and turning `interfaces/display-board.md` into a clear retirement/migration notice so no existing link breaks).
2. Root `README.md` (lines 79, 87, and any other stale display flag/interface references).
3. `CHANGELOG.md` (`[Unreleased]` section prominently documenting the **breaking SemVer change**, consumer migration checklist, exact measured `+20.3–22.3 KiB` flash deltas, `sample-app esp32dev_all_on` WARN log ceiling, `PR-381` hardware bench verification gate reminder, follow-up notes, and manual closure reminder for superseded draft PR `#292`).

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** Only the 28 files listed in `allowed_files` above.
- **Do NOT** edit `docs/developer/`, `modules/`, `platformio.ini`, `scripts/`, `.github/`, `hardware/`, `sample-app/`, or `template-app/`.
- **Leave historical changelog entries intact:** In `CHANGELOG.md`, do NOT rewrite `[1.0.0-beta.1]` history (lines 48–125); add the new U8G2GL entries strictly under `## [Unreleased]`!
- **Exact factual accuracy in `CHANGELOG.md` & skill docs:**
  - Upstream pin: `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` (runtime `0.29.8`, CLI `0.47.12`, schema `0.7`, `olikraus/U8g2 ^2.36.18`, MIT).
  - Build flag rename: `WITH_DISPLAY_U8G2` -> `WITH_DISPLAY_U8G2GL` (fail-loud `#error` in `hardware/_common/board_contract.h`, mutually exclusive with `WITH_DISPLAY_LVGL`).
  - Opt-in input flag: `WITH_U8G2GL_INPUT` (guards deferred EventBus -> `u8g2gl_dispatch()` with zero flash/RAM penalty when undefined; note generated `ui_dispatch()` wraps `u8g2gl_dispatch()`).
  - Flash deltas vs legacy `U8G2Display` (Dec 20–23 baselines, `PR-381`): **`+19.9–21.8 KiB`** (`+20.3–22.3 KB` decimal) across built U8G2GL targets (`root esp32dev`: `1,390,355 B` / `88.4%`, `+21,080 B`; `root esp32dev_ota`: `1,485,979 B` / `94.5%`, `+22,008 B`, `86,885 B` = `84.8 KiB` free; `root esp32s3nano`: `1,420,279 B` / `33.9%`, `+20,348 B`; `root esp32s3nano_ble_ota`: `1,839,451 B` / `43.9%`, `+21,484 B`; `sample-app esp32dev`: `1,482,803 B` / `94.3%`, `+20,340 B`; `sample-app esp32dev_all_on`: `1,550,711 B` / `98.6%` via `WARN` log ceiling in `sample-app/sdkconfig.defaults.esp32dev_all_on`, overflowed at `100.8%` under `INFO`; `sample-app esp32s3nano_ble`: `1,826,127 B` / `43.5%`, `+22,280 B`; `template-app esp32dev`: `1,350,107 B` / `85.8%`, `+21,068 B`; `crowpanel-128-rotary`: `+32 B` at `1,947,775 B` / `46.4%`).
  - Consumer migration checklist:
    1. Replace `-D WITH_DISPLAY_U8G2` with `-D WITH_DISPLAY_U8G2GL` in `platformio.ini` (and add `lib_deps = https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` + `lib_extra_dirs` pointing at your `uidesign/<target>/` folder exporting `library.json` name `U8G2GLUI`).
    2. Replace `U8G2DisplayModule` includes/types with `U8G2GLDisplayModule` (`U8G2GLDisplay.hpp`).
    3. Convert custom `IDisplayBoard` classes and `IU8G2SystemScreens` overrides into declarative U8G2GL XML screens (`schema="0.7"`) preserving the 8 contracted system/diagnostics screens and `sys_*` / `diag_*` subjects, backed by thin `IU8G2GLScreen` controllers (see `sample-app/src/WeatherScreenController.{hpp,cpp}` and `sample-app/uidesign/ssd1322-256x64/u8g2gl/`).
    4. Regenerate deterministically via `python3 scripts/u8g2gl_generate.py` (no SCons `AddBuildMiddleware`).
    5. Ensure unique basenames across all `modules/*/web/*` (`portalBuilder.py` exits on duplicate basenames).
    6. Opt in to `-D WITH_U8G2GL_INPUT` only if your UI defines focus rings / `<event_cb>` handlers driven by `ButtonModule` / `EncoderModule`.
    7. Note `/mod/display.json` schema v3 migrates legacy `sleepTimeout` automatically (`dimTimeout = sleepTimeout / 2`, `blankTimeout = sleepTimeout`).
  - Reminders & Follow-ups in `CHANGELOG.md` `[Unreleased]`:
    - Mandatory hardware bench verification gate (`esp32s3nano` + `esp32dev` SSD1322, Tag -> Build -> Flash per `.agents/rules/03-versioning.md`) before final human merge.
    - Manual closure reminder: close superseded draft PR `#292` on GitHub.
    - Follow-up: delete 2 obsolete exemptions in `scripts/check_doc_cpp_samples.py` (`custom-branding.md:178`, `sample-app-walkthrough.md:602`), refresh stale comment at `.github/workflows/ci.yml:200-201`, update stale `U8G2DisplayModule` comment at `include/interfaces/IBootReporter.hpp:17`, and thread-safe queue `DisplayServiceHelper::registerBrightnessRoute()`.
- Manually verify relative links inside `.agents/skills/framework-expert/` (`scripts/doc_lint.py` does not validate markdown relative links). Link to `modules/U8G2GLDisplay/U8G2GLDisplay.hpp` and `systems/display/u8g2gl-display.md` (which exist in this WO or on base branch); avoid linking to files created concurrently in `WO-382.2`.
- Do NOT touch `scripts/check_doc_cpp_samples.py` or `.github/workflows/ci.yml`.
- For historical precedents inside skill docs (`references/issue-management.md:78` and `references/contribution-protocol.md:94`), keep the historical lesson/example accurate and add a brief parenthetical `(legacy U8G2Display, retired in PR-381 in favor of U8G2GLDisplay/IU8G2GLScreen)`.

## 3. Line-Item Instructions

1. Inspect `rg -n "U8G2Display|IDisplayBoard|IU8G2SystemScreens|WITH_DISPLAY_U8G2\b|CarouselEngine|WeatherBoard" .agents/skills/framework-expert/ README.md`.
2. Create `.agents/skills/framework-expert/systems/display/u8g2gl-display.md` (concise agent-ready reference covering `U8G2GLDisplayModule`, 6 interfaces, `U8G2GLUI` workflow, `scripts/u8g2gl_generate.py`, 8 contracted screens, `U8G2GLFaultScreen`, schema v3, `WITH_U8G2GL_INPUT`, tear-free 2 KB snapshot, `localtime_r()`, pin `#f1882b87f2130c83ea78afe9b7428ec49813d73a`, `+19.9–21.8 KiB` / `+20.3–22.3 KB` flash footprint), and register `"systems/display/u8g2gl-display.md"` in `skill_manifest.json` (bumping `lastUpdated` if appropriate, preserving valid JSON).
3. Update `interfaces/display-board.md` into a concise deprecation/retirement notice pointing to `IU8G2GLScreen` (`modules/U8G2GLDisplay/IU8G2GLScreen.hpp`) so any stale pointer resolves accurately without misleading agents into implementing deleted `IDisplayBoard`.
4. Update the remaining 22 files in `.agents/skills/framework-expert/` (`SKILL.md`, `coding-patterns/*`, `embedded-safety/rejected-approaches.md`, `guides/*`, `interfaces/{data-source,display-module}.md`, `references/*`, `systems/display/{carousel,custom-boards,lvgl-display,overview,replacing-the-display,screensaver}.md`, `systems/event-bus/framework-topics.md`, `systems/mcp-server/overview.md`).
   - In `systems/display/screensaver.md`, replace outdated `IScreensaverAware` / `CarouselEngine` guidance with `U8G2GLScreensaverController` (3-state Active -> Dimmed -> Blanked, bouncing clock with `localtime_r()`, `DISPLAY_SLEEP`/`DISPLAY_WAKE` EventBus topics).
   - In `systems/display/overview.md`, highlight `U8G2GLDisplayModule` + `LVGLDisplayModule`, `WITH_DISPLAY_U8G2GL` + `WITH_U8G2GL_INPUT`, `uidesign/`, and link `u8g2gl-display.md`.
5. Update root `README.md` (`IDisplayBoard` -> `IU8G2GLScreen` / declarative U8G2GL XML UIs, `WITH_DISPLAY_U8G2` -> `WITH_DISPLAY_U8G2GL` + opt-in `WITH_U8G2GL_INPUT`).
6. Update `CHANGELOG.md` under `## [Unreleased]`: add clear `### Removed (BREAKING)` / `### Added` / `### Changed` / `### Migration Guide` subsections covering every exact fact listed in §2 (breaking SemVer change, pin, `+19.9–21.8 KiB` / `+20.3–22.3 KB` delta table/summary, `sample-app esp32dev_all_on` WARN ceiling, `WITH_U8G2GL_INPUT` zero-overhead opt-in, migration checklist, bench hardware gate, follow-ups, draft PR `#292` closure reminder).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py README.md CHANGELOG.md` AND validate `skill_manifest.json` via `python3 -m json.tool .agents/skills/framework-expert/skill_manifest.json > /dev/null`.
- Call `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-382.4"`), commit your allowed files, and write `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (all 28 `allowed_files` updated/created; verification command passed; `pa wo verify` receipt pending integration due to pre-existing dirty `.agents/plugins/principal-architect-workspace/` files from base worktree snapshot).
- **Files modified/created (28):**
  - Created `.agents/skills/framework-expert/systems/display/u8g2gl-display.md` and registered it in `.agents/skills/framework-expert/skill_manifest.json` (`lastUpdated: "2026-12-25"`).
  - Converted `.agents/skills/framework-expert/interfaces/display-board.md` into a retirement/migration notice pointing to `IU8G2GLScreen`.
  - Updated 23 remaining `.agents/skills/framework-expert/` docs (`SKILL.md`, `coding-patterns/*`, `embedded-safety/rejected-approaches.md`, `guides/*`, `interfaces/{data-source,display-module}.md`, `references/*`, `systems/display/{carousel,custom-boards,lvgl-display,overview,replacing-the-display,screensaver}.md`, `systems/event-bus/framework-topics.md`, `systems/mcp-server/overview.md`), preserving historical precedents in `references/issue-management.md:78` and `references/contribution-protocol.md:94` with the retirement parenthetical.
  - Updated `README.md` (display feature row and `WITH_DISPLAY_U8G2GL` + opt-in `WITH_U8G2GL_INPUT` flags).
  - Updated `CHANGELOG.md` strictly under `## [Unreleased]` (`### Removed (BREAKING)`, `### Added`, `### Changed`, `### Performance`, `### Migration Guide`, `### Release Gates & Follow-Ups`); historical `[1.0.0-beta.1]` section untouched.
- **Verification:**
  - `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py README.md CHANGELOG.md .agents/skills/framework-expert/systems/display/u8g2gl-display.md && python3 -m json.tool .agents/skills/framework-expert/skill_manifest.json > /dev/null` → exited `0` (`3 scanned, 1 C++ block skipped, 0 FAILED`).
  - Relative markdown link scan across `.agents/skills/framework-expert/` (skipping fenced code blocks) → all real markdown links valid (only match was inline C++ lambda syntax `[](void* ctx, ...)` in `interfaces/mcp-contributor.md:63`, untouched).
  - Stale-reference grep audit → only intentional retirement/migration notices, historical precedents with required parenthetical, and `U8G2GL*` replacement names remain.
  - `pa wo verify WO-382.4 --path "$(pwd)"` → exited `1`: scope hygiene flagged pre-existing modified/untracked files under `.agents/plugins/principal-architect-workspace/` (`pr-144..pr-380` and `programme-u8g2gl-display/PROGRAM.md`). None of those files were modified, reverted, or staged; no receipt trailer was emitted.
