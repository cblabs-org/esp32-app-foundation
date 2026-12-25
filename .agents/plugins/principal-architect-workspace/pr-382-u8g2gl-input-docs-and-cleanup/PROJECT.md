---
schema_version: 1
charter:
  pr_id: PR-382
  programme_id: prog-u8g2gl-display
  slug: pr-382-u8g2gl-input-docs-and-cleanup
  title: 'feat(display,docs): wire opt-in WITH_U8G2GL_INPUT, add U8G2GLDisplay docs/ADR,
    and sync skill'
  branch: feat/pr-382-u8g2gl-input-docs-and-cleanup
  base_branch: feat/pr-381-u8g2gl-cutover-and-retire-legacy
  depends_on:
  - PR-381
  allowed_modules:
  - modules/U8G2GLDisplay/
  - test/test_unit/test_u8g2glDisplay/
  - docs/developer/
  - .agents/skills/framework-expert/
  - README.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3
    scripts/check_newlib_printf.py && pytest scripts/tests/
  charter_locked: true
  charter_hash: dffde9e68eb3f98a92f8822ed7be30408d2e200130f66efc77e1cd49530f6ee8
status: STAGED_FOR_AUDIT
approved_at: '2026-12-25T17:09:11.235181Z'
github_pr: null
work_orders:
- id: WO-382.1
  slug: wo1-u8g2gl-input-wiring
  title: Wire opt-in WITH_U8G2GL_INPUT deferred EventBus input dispatch and host unit
    tests
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 77ae01851c37c49a35f5de17eaf80adb6e7f3ccb
- id: WO-382.2
  slug: wo2-module-readme-and-adr
  title: Author modules/U8G2GLDisplay/README.md, ADR, and docs/developer/README.md
    index update
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 8f558d64c53e0f01b138b48a8d7657496ff8f9f9
- id: WO-382.3
  slug: wo3-developer-docs-migration
  title: Migrate docs/developer/ guides from retired U8G2Display to U8G2GLDisplay
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 07584d86647f114eae44247e93d8f325e7b1c8b8
- id: WO-382.4
  slug: wo4-skill-readme-changelog-sync
  title: Sync framework-expert skill, root README.md, and CHANGELOG.md (breaking SemVer
    + migration)
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: d0d2331f2569cba31f98d9786067d3ca76fbc5eb
---

# PR-382 — feat(display,docs): wire opt-in WITH_U8G2GL_INPUT, add U8G2GLDisplay docs/ADR, and sync skill

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-03`** (mapped to `PR-382` to satisfy `pa_programme_charter`'s `PR-<NN>` format and avoid colliding with legacy `PR-03`).
> Stack position: Stacked on `PR-381` (`feat/pr-381-u8g2gl-cutover-and-retire-legacy`).

### Scope & Goals
1. **Opt-In `WITH_U8G2GL_INPUT` Integration:**
   - Wire `ButtonModule` / `EncoderModule` events into `ui_dispatch()` guarded strictly behind `#ifdef WITH_U8G2GL_INPUT`.
   - Guarantee **zero flash/RAM penalty** when `WITH_U8G2GL_INPUT` is not defined (verify ELF size parity via `pio_size_report`).
   - Add host unit test coverage in `test/test_unit/test_u8g2glDisplay/` for both enabled and disabled paths.
2. **Module Documentation & Architecture Decision Record:**
   - Author `modules/U8G2GLDisplay/README.md` mirroring `modules/LVGLDisplay/README.md`.
   - Author ADR `docs/developer/adr/adr-u8g2gl-display-integration.md` capturing key decisions (upstream `#f1882b87` pin, in-place `WITH_DISPLAY_U8G2GL` rename, `portalBuilder.py` rule, no `AddBuildMiddleware`, `U8G2GLFaultScreen`, schema v3 parity, breaking SemVer impact, and rejected alternatives).
   - Update affected developer guides under `docs/developer/`.
3. **Skill Sync & Release Notes:**
   - Sync `.agents/skills/framework-expert/` references to replace retired `U8G2Display`/`IDisplayBoard`/`IU8G2SystemScreens`/`WITH_DISPLAY_U8G2` guidance with `U8G2GLDisplay`/`WITH_DISPLAY_U8G2GL`/`WITH_U8G2GL_INPUT` and the `uidesign/` workflow.
   - Update root `README.md` and `CHANGELOG.md` (explicitly calling out the **breaking SemVer change** removing `modules/U8G2Display/` and renaming `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, with consumer migration checklist).
   - Record a human-action reminder to close superseded draft PR **`#292`** (do **NOT** run `gh pr close` autonomously in `local_git` mode).

### Explicit Non-Goals
- **DO NOT** alter `WITH_DISPLAY_U8G2GL` default flags or add duplicate PlatformIO environments.
- **DO NOT** modify `hardware/`, `sample-app/`, `template-app/`, or `uidesign/` outside `PR-382` `allowed_modules` (escalate if an unintended consumer doc/sample gap appears).
- **DO NOT** run `gh pr close 292`, `git tag`, or `deploy_release.py` autonomously.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Contracts (from `PR-381`)
- Assumes legacy `modules/U8G2Display/` is already deleted, `WITH_DISPLAY_U8G2GL` is live on all dot-matrix targets, `modules/U8G2GLDisplay/web/carousel.js` is in place, and size/hardware verification evidence from `PR-381` is available to cite in the ADR and `CHANGELOG.md`.

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_test`, `pio_build`, `pio_size_report`) for verifying zero flash penalty when `WITH_U8G2GL_INPUT` is off and compiling with `WITH_U8G2GL_INPUT` on.
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && python3 scripts/check_newlib_printf.py && pytest scripts/tests/`
- **Closure Reminder:** Note in Part III Outcome / final human handoff to close superseded draft PR `#292` on GitHub.

## 3. Implementation Plan & Work Order Breakdown

All four Work Orders have strictly disjoint `allowed_files` inside `charter.allowed_modules` (`modules/U8G2GLDisplay/`, `test/test_unit/test_u8g2glDisplay/`, `docs/developer/`, `.agents/skills/framework-expert/`, `README.md`, `CHANGELOG.md`). `WO-382.1` runs on the main workspace branch (where `.pio/libdeps/native/` is populated for `g++ -fsyntax-only` dual-flag checks and immediate Tier 2 PA `pio_test` / `pio_build` / `pio_size_report` verification), and `WO-382.2..WO-382.4` execute concurrently as a disjoint docs wave via `run_workflow` (`workspace="branch"`), followed by cherry-pick integration, full Tier 2 PA verification (using `/usr/local/bin/python3 -m pytest scripts/tests/` for Python 3.13 instead of bare `pytest` from the locked charter floor), and Step 6A Cold-Firewall Audit (`pa-auditor`).

### Work Order Table

| WO ID | Slug | Complexity | Depends On | Owned Modules / Files | Deliverable |
|---|---|---|---|---|---|
| `WO-382.1` | `wo1-u8g2gl-input-wiring` | `standard` | — | `modules/U8G2GLDisplay/U8G2GLDisplay.{hpp,cpp}`, `test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp` | Opt-in `#ifdef WITH_U8G2GL_INPUT` wiring of `ButtonModule`/`EncoderModule` EventBus events through fixed-capacity zero-heap deferred queue into `u8g2gl_dispatch()` on `tick()` (always resets screensaver inactivity timer; swallows waking event; discards in `_faultMode`; zero overhead when undefined) + disabled/enabled GoogleTest coverage. |
| `WO-382.2` | `wo2-module-readme-and-adr` | `standard` | — | `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `docs/developer/README.md` | Module README mirroring `modules/LVGLDisplay/README.md` (6 interfaces, schema v3, 8 screens, subjects, `U8G2GLUI`, `WITH_U8G2GL_INPUT`, snapshot capture, wiring example), ADR covering pin `#f1882b87f2130c83ea78afe9b7428ec49813d73a`, exact measured `PR-381` flash deltas (`+19.9–21.8 KiB` / `+20.3–22.3 KB`, `esp32dev_ota` `84.8 KiB` free), `WARN` ceiling, breaking SemVer impact, rejected alternatives, and follow-ups; `docs/developer/README.md` index update. |
| `WO-382.3` | `wo3-developer-docs-migration` | `standard` | — | 15 existing files in `docs/developer/` (incl. `custom-branding.md`, `sample-app-walkthrough.md`, `adr-interface-placement.md`, `adr-ota-maintenance-boot.md`) | Migrate all retired `U8G2Display`/`IDisplayBoard`/`IU8G2SystemScreens`/`WITH_DISPLAY_U8G2` references and snippets to `U8G2GLDisplay`/`IU8G2GLScreen`/`WITH_DISPLAY_U8G2GL`/`WITH_U8G2GL_INPUT`/`WeatherScreenController`, with `0 FAILED` in `check_doc_cpp_samples.py`. |
| `WO-382.4` | `wo4-skill-readme-changelog-sync` | `standard` | — | 26 files in `.agents/skills/framework-expert/`, `README.md`, `CHANGELOG.md` | Add `systems/display/u8g2gl-display.md` (+ register in `skill_manifest.json`), retire `interfaces/display-board.md`, sync remaining skill docs, root `README.md`, and `CHANGELOG.md` (`[Unreleased]` breaking SemVer notice, migration checklist, exact `+19.9–21.8 KiB` / `+20.3–22.3 KB` deltas, bench gate reminder, follow-ups, draft PR `#292` closure reminder). |

### Key Technical Decisions Locked in Plan
- **`u8g2gl_dispatch()` vs generated `ui_dispatch()`:** Verified in `.pio/libdeps/esp32dev/u8g2gl/` that `ui_dispatch()` is emitted only when a UI project defines a focus ring or `<event_cb>`, and wraps `return u8g2gl_dispatch(event);`. Calling `u8g2gl_dispatch()` directly inside `#ifdef WITH_U8G2GL_INPUT` works identically for both focus-less framework UIs and focus-enabled consumer UIs.
- **Zero-Overhead Guarantee:** Baseline `esp32dev` build verified at `1,390,355 B` flash / `59,576 B` RAM (`PR-381` parity). When `WITH_U8G2GL_INPUT` is undefined, zero fields, includes, subscriptions, or `u8g2gl_dispatch()` references are compiled.
- **Scope Exclusions Preserved:** `platformio.ini`, `hardware/`, `sample-app/`, `template-app/`, `uidesign/`, `scripts/check_doc_cpp_samples.py`, `.github/workflows/ci.yml`, `lib/DisplayServiceHelper/`, and unrelated legacy PA workspace files are untouched.

## 4. Outcome & Session Log

- `2026-12-25`: `pa-critic` reviewed the decomposition (`REVISE`, 3 blocking, 4 minor): fixed active-state `resetActivity()` + `_faultMode` drain placement + `std::array` queue + `g++ -fsyntax-only` dual-flag `verification_command` in `WO-382.1`, standardized exact binary `KiB` / decimal `KB` (`+19.9–21.8 KiB` / `+20.3–22.3 KB`, `esp32dev_ota` `84.8 KiB` free), corrected `ci.yml:200-201` and `docs/developer/README.md:20` refs, moved `json.tool` into `WO-382.4` `verification_command`, and noted `doc_lint.py` link behavior and `IBootReporter.hpp:17` follow-up. Locked `spec_hash` via `pa_pr_approve_plan`.
- `2026-12-25`: Integrated `WO-382.1` (`77ae0185`), `WO-382.2` (`8f558d64`), `WO-382.3` (`07584d86`), and `WO-382.4` (`d0d2331f`) cleanly onto `feat/pr-382-u8g2gl-input-docs-and-cleanup`. Verified full floor: `doc_lint.py` exit 0; `check_doc_cpp_samples.py` `39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED`; `check_newlib_printf.py` `0 violations`; `/usr/local/bin/python3 -m pytest scripts/tests/` `377 passed`; `skill_manifest.json` valid JSON; `pio_test(native)` **`992/992` passed**; host `g++ -DWITH_U8G2GL_INPUT` GTest binary **`5/5` passed**; `pio_build(esp32dev)` `Flash: 1,390,355 B` (`Flash Code: 1,003,876 B`, `IRAM: 91,979 B`, `.bss: 41,768 B`, `Total image: 1,390,612 B` — all `+0 B`; 16 B `.rodata`↔`.data` boundary shift summing identically to `294,757 B`). Staging for Step 6A Cold-Firewall Audit (`pa-auditor`).
  - **Pre-merge human gate:** Physical hardware bench verification on `esp32s3nano` + `esp32dev` SSD1322 (Tag → Build → Flash per `.agents/rules/03-versioning.md`).
  - **Manual GitHub closure reminder:** Close superseded draft PR `#292`.
  - **Follow-ups:** Delete 2 now-obsolete legacy exemptions in `scripts/check_doc_cpp_samples.py:42-44` (`custom-branding.md:178`, `sample-app-walkthrough.md:602`), refresh stale comment at `.github/workflows/ci.yml:200-201`, update stale `U8G2DisplayModule` comment at `include/interfaces/IBootReporter.hpp:17`, and queue `DisplayServiceHelper::registerBrightnessRoute()` thread-safely.
