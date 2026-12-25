---
schema_version: 1
wo_id: WO-382.2
pr_id: PR-382
title: Author modules/U8G2GLDisplay/README.md, ADR, and docs/developer/README.md index
  update
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/README.md
- docs/developer/adr/adr-u8g2gl-display-integration.md
- docs/developer/README.md
forbidden_files:
- platformio.ini
- hardware/**
- sample-app/**
- template-app/**
- uidesign/**
- scripts/**
- .github/**
- README.md
- CHANGELOG.md
required_skills:
- framework-expert
- embedded-systems
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  modules/U8G2GLDisplay/README.md docs/developer/adr/adr-u8g2gl-display-integration.md
  docs/developer/README.md
max_attempts: 5
max_structural_failures: 2
spec_hash: cb75a4b42a9977ba41bf2edcd9c3f11e3aa51ec85f178e914d07047d23bba6c3
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - modules/U8G2GLDisplay/README.md
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - docs/developer/README.md
  verification_summary: Passed python3 scripts/doc_lint.py (exit 0), python3 scripts/check_doc_cpp_samples.py on all 3 owned files (3 files, 1 C++ block, 1 SKIPPED, 0 FAILED), relative markdown link audit (54/54 OK), and git diff --check (exit 0). pa wo verify CLI blocked by pre-existing dirty/untracked files under .agents/plugins/principal-architect-workspace/ inherited in the worktree snapshot (none in WO-382.2 allowed_files or other repo paths).
---

# WO-382.2 — Author modules/U8G2GLDisplay/README.md, ADR, and docs/developer/README.md index update

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) authoring:
1. `modules/U8G2GLDisplay/README.md` mirroring the structure and quality of `modules/LVGLDisplay/README.md`.
2. `docs/developer/adr/adr-u8g2gl-display-integration.md` capturing all key architectural decisions, exact measured flash/RAM deltas, breaking SemVer impact, rejected alternatives, and carry-over follow-up notes.
3. Updating `docs/developer/README.md` index to link the new ADR and `U8G2GLDisplay`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):**
  - `modules/U8G2GLDisplay/README.md`
  - `docs/developer/adr/adr-u8g2gl-display-integration.md`
  - `docs/developer/README.md`
- **Do NOT** edit any other doc file, `README.md`, `CHANGELOG.md`, `scripts/`, `.github/`, or source code.
- **Exact factual accuracy** — cite ONLY verified facts from the repo and below:
  - Upstream pin (40-char SHA, GitHub shallow fetch rejects short SHAs): `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a` (runtime `0.29.8`, CLI `0.47.12` / local `0.47.14` with zero `runtime/` diff, schema `0.7`, `olikraus/U8g2 ^2.36.18`, MIT license).
  - Exact 6 implemented interfaces of `U8G2GLDisplayModule` (verify against `modules/U8G2GLDisplay/U8G2GLDisplay.hpp` line 101!): `ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`. (Note: `IDisplayModule` inherits `IBootReporter` / `IStatusReporter`.)
  - Exact 8 contracted XML screens in `uidesign/ssd1322-256x64/u8g2gl/` (check `ui.hpp`!): `screen_sys_boot` (`ui_screen_sys_boot`), `screen_sys_configuring` (`ui_screen_sys_configuring`), `screen_sys_wifi_wizard` (`ui_screen_sys_wifi_wizard`), `screen_sys_ota` (`ui_screen_sys_ota`), `screen_sys_error` (`ui_screen_sys_error`), `screen_sys_gate_helper` (`ui_screen_sys_gate_helper`), `screen_sys_screensaver` (`ui_screen_sys_screensaver`), `screen_diagnostics` (`ui_screen_diagnostics`), plus all `sys_*` and `diag_*` subjects from `uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp` (verify exact names and types!).
  - Config namespace `"display"`, schema v3 (`brightness`, `flip`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `targetFps`, `clockFontSize`, plus legacy `sleepTimeout` migration fallback where `dimTimeout = sleepTimeout / 2` and `blankTimeout = sleepTimeout`).
  - `WITH_U8G2GL_INPUT` opt-in flag: guards `ButtonModule` (`"button.click"`, `"button.long_press"`) and `EncoderModule` (`"encoder.rotate"`) EventBus subscriptions deferred via bounded mutex-protected FIFO queue (`MAX_PENDING_INPUT_EVENTS = 16`, `MAX_ENCODER_STEPS_PER_EVENT = 16`) to `tick()`, calling `u8g2gl_dispatch()` (which generated `ui_dispatch()` wraps verbatim; calling `u8g2gl_dispatch()` works for both focus-less framework UIs and focus-enabled consumer UIs). Swallows the waking input event when `_screensaver.isActive()`. Zero flash/RAM overhead when undefined.
  - `U8G2GLFaultScreen`: sole direct-U8G2 code-drawn fallback, activated strictly when `!ui_display_matches(_u8g2)`.
  - Tear-free 2 KB 1bpp tile snapshot capture (`_frameSnapshot` under `_frameSnapshotMutex`, copied before `PngWriter::writeGrayscale1bppFromTiles()` on `png_worker`; `captureStoredPNG()` intentionally unsupported due to 8 KiB httpd stack OOM risk).
  - `localtime_r()` conversion in `U8G2GLScreensaverController::computeLocalDaySeconds()` because `u8g2gl_clock` computes `epoch_seconds_ % 86400` without TZ/DST conversion.
  - Single `ui_` namespace via `U8G2GLUI` library dependency (`modules/U8G2GLDisplay/library.json` + consumer `lib_extra_dirs`), zero SCons `AddBuildMiddleware` (thin `scripts/u8g2gl_generate.py`), `scripts/portalBuilder.py` basename uniqueness rule (reason `modules/U8G2GLDisplay/web/carousel.js` moved atomically with `modules/U8G2Display/` deletion in `PR-381`).
  - Measured `PR-381` flash deltas vs legacy `U8G2Display` Dec 20–23 baselines:
    - root `esp32dev`: `1,369,275 B` (`87.1%`, RAM `59,424 B`) -> `1,390,355 B` (`88.4%`, RAM `59,576 B`), **`+21,080 B`**
    - root `esp32dev_ha`: `1,442,631 B` (`91.7%`, RAM `59,952 B`)
    - root `esp32dev_ota`: `1,463,971 B` (`93.1%`, RAM `66,280 B`) -> `1,485,979 B` (`94.5%`, RAM `66,512 B`), **`+22,008 B`** (`+21.5 KiB` / `+22.0 KB`; `86,885 B` = **`84.8 KiB` free**, `86.9 KB` decimal)
    - root `esp32s3nano`: `1,399,931 B` (`33.4%`, RAM `61,676 B`) -> `1,420,279 B` (`33.9%`, RAM `61,844 B`), **`+20,348 B`**
    - root `esp32s3nano_ble_ota`: `1,817,967 B` (`43.3%`, RAM `72,100 B`) -> `1,839,451 B` (`43.9%`, RAM `72,324 B`), **`+21,484 B`**
    - root `crowpanel-128-rotary` (LVGL): `1,947,743 B` (`46.4%`, RAM `66,068 B`) -> `1,947,775 B` (`46.4%`, RAM `66,068 B`), **`+32 B`**
    - `sample-app esp32dev`: `1,462,463 B` (`93.0%`, RAM `59,668 B`) -> `1,482,803 B` (`94.3%`, RAM `59,948 B`), **`+20,340 B`**
    - `sample-app esp32dev_all_on`: baseline `1,553,719 B` (`98.8%` INFO, RAM `65,020 B`); overflowed at `1,585,155 B` (`100.8%`) under INFO logs; fits at `1,550,711 B` (`98.6%`, RAM `67,876 B`) via `WARN` log ceiling in `sample-app/sdkconfig.defaults.esp32dev_all_on`
    - `sample-app esp32s3nano_ble`: `1,803,847 B` (`43.0%`, RAM `65,676 B`) -> `1,826,127 B` (`43.5%`, RAM `65,988 B`), **`+22,280 B`**
    - `template-app esp32dev`: `1,329,039 B` (`84.5%`, RAM `57,908 B`) -> `1,350,107 B` (`85.8%`, RAM `58,052 B`), **`+21,068 B`**
    - `tmp/pathb-smoke esp32dev`: `1,350,107 B` (`85.8%`, RAM `58,052 B`, matches `template-app`)
  - Delta range summary (use exact binary `KiB` with optional decimal `KB` in parens — never mix `20.3–22.3` with `KiB`!): `+20,340 B` (`sample-app esp32dev`) to `+22,280 B` (`sample-app esp32s3nano_ble`) = **`+19.9–21.8 KiB`** (`+20.3–22.3 KB` decimal).
  - Note on `WITH_U8G2GL_INPUT` CI coverage: default `[env:native]` leaves `WITH_U8G2GL_INPUT` undefined, so the `#ifdef WITH_U8G2GL_INPUT` branch is verified via host `g++` test compilation/execution (and documented as an opt-in consumer flag).
  - Follow-ups noted explicitly in ADR:
    - `lib/DisplayServiceHelper/DisplayServiceHelper.cpp` `registerBrightnessRoute()` calls `setBrightness()` directly on HTTP task thread without main-loop queueing (`PR-381` Audit R1 `NON-BLOCKING-2`).
    - Delete the 2 now-obsolete legacy exemptions in `scripts/check_doc_cpp_samples.py:42-44` (`custom-branding.md:178`, `sample-app-walkthrough.md:602`) after `PR-382` migrates those docs.
    - Refresh stale comment at `.github/workflows/ci.yml:200-201` (`"98.9%, 16.2 KB free"` -> `98.6%` WARN ceiling).
    - Update stale comment in `include/interfaces/IBootReporter.hpp:17` (still mentions `U8G2DisplayModule`, out of `PR-382` scope).
    - Optional: `U8G2GLDisplay.cpp` `_syncStatusSnapshot()` `entry.isActive` check vs `!_screensaver.isActive()`, `IWeatherDataProvider` buffer-filling overloads, shared native U8g2 test stubs (`test_mcpServer` duplication), HTTP route handler unit tests.
    - Pre-merge human gate: physical hardware bench verification on `esp32s3nano` + `esp32dev` SSD1322 (Tag -> Build -> Flash per `.agents/rules/03-versioning.md`).
    - Manual closure reminder: close superseded draft PR `#292` on GitHub.
- Any C++ code blocks in docs MUST pass `python3 scripts/check_doc_cpp_samples.py` (mark illustrative/incomplete snippets appropriately if needed, or ensure real headers compile cleanly!).
- Manually verify all relative markdown links point to real files (`scripts/doc_lint.py` does not validate markdown relative links). Avoid linking to `systems/display/u8g2gl-display.md` since it is created concurrently in `WO-382.4` — link to `modules/U8G2GLDisplay/README.md` or `systems/display/overview.md` instead.

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/README.md`:**
   - Read `modules/LVGLDisplay/README.md`, `modules/U8G2GLDisplay/U8G2GLDisplay.hpp`, `modules/U8G2GLDisplay/library.json`, and `uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp` first.
   - Mirror `LVGLDisplay/README.md` sections cleanly: Overview, Key Features, Hardware & Flash Footprint, Implemented Framework Interfaces (all 6), Configuration Schema (v3 + `sleepTimeout` migration), Boot & System Screens Architecture (8 screens, `U8G2GLFaultScreen`, `localtime_r()` TZ fix), Framework Subject Contract (`sys_*` + `diag_*` exact names/types from `ui.hpp`), Consumer `U8G2GLUI` Workflow (`lib_extra_dirs`, `scripts/u8g2gl_generate.py`, single `ui_` namespace), Opt-In Input Dispatch (`WITH_U8G2GL_INPUT`, button/encoder mapping, wake-and-swallow, zero overhead when off, `u8g2gl_dispatch()` note), Tear-Free Screenshot Capture (2 KB tile snapshot, `captureStoredPNG()` rationale), Web Portal & MCP Tools (`/api/display/*`, `/carousel.js`, `display_status`, `display_control`, `capture_display`), Application Wiring Example (verified against `src/main.cpp`!), and Reference Links.
2. **`docs/developer/adr/adr-u8g2gl-display-integration.md`:**
   - Match style of `docs/developer/adr/adr-ota-maintenance-boot.md` (`Status`, `Context`, `Decision`, `Alternatives Considered`, `Consequences`, `Measured Footprint`, `Follow-Ups & Gates`).
   - Cover every decision: full 40-char pin `#f1882b87f2130c83ea78afe9b7428ec49813d73a`, in-place `WITH_DISPLAY_U8G2` -> `WITH_DISPLAY_U8G2GL` rename with fail-loud `#error` + LVGL mutual exclusion, `portalBuilder.py` basename uniqueness rule, zero SCons `AddBuildMiddleware` (thin `scripts/u8g2gl_generate.py`), standalone 6-interface `U8G2GLDisplayModule` + `U8G2GLUI` single `ui_` namespace, `U8G2GLFaultScreen` gated strictly on `!ui_display_matches(_u8g2)`, schema v3 + `sleepTimeout` fallback, `localtime_r()` screensaver clock fix, tear-free 2 KB snapshot capture, opt-in `WITH_U8G2GL_INPUT` (`u8g2gl_dispatch()`), breaking SemVer impact + consumer migration summary, `sample-app esp32dev_all_on` WARN ceiling, rejected alternatives (Pathway A guest-host/hybrid `U8G2Display` wrapper, parallel `*_u8g2gl` PlatformIO envs, SCons `AddBuildMiddleware`, dynamic runtime screen allocation), exact measured `PR-381` flash/RAM table, and follow-ups/gates (bench verification, `DisplayServiceHelper`, `check_doc_cpp_samples.py`, `ci.yml:197`, draft PR `#292`).
3. **`docs/developer/README.md`:**
   - Read `docs/developer/README.md` first and update item `8. [Using Optional Modules]` (line 20) / Quick Reference / ADRs list concisely to reference `U8G2GLDisplay` and link `adr/adr-u8g2gl-display-integration.md` (plus `../../modules/U8G2GLDisplay/README.md`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py modules/U8G2GLDisplay/README.md docs/developer/adr/adr-u8g2gl-display-integration.md docs/developer/README.md`.
- Note: if `doc_lint.py` flags anything outside your allowed files (e.g. from un-migrated files owned by `WO-382.3`/`WO-382.4`), report those exact lines cleanly and ensure zero errors in your 3 owned files!
- Call `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-382.2"`), commit your 3 allowed files, and write `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (verification checks passed; `pa wo verify` receipt blocked by pre-existing unrelated dirty/untracked files under `.agents/plugins/principal-architect-workspace/` inherited in the worktree).
- **Workspace:** `/Users/mcneillm/.gemini/antigravity/worktrees/c85711fe-c044-48f7-96e0-937d8b6837c7/subagent-WO-382-2-README-and-ADR-Engineer-pa-engineer-dc13de12`
- **Files Modified (strictly within `allowed_files`):**
  - `modules/U8G2GLDisplay/README.md` (created) — Mirrors `modules/LVGLDisplay/README.md` structure: overview, key features, hardware & measured `PR-381` flash/RAM deltas (`+19.9–21.8 KiB` / `+20.3–22.3 KB` decimal; `esp32dev_ota` `84.8 KiB` free), exact 6 interfaces (`ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`), schema v3 + `sleepTimeout` fallback, 8 contracted XML screens + `U8G2GLFaultScreen` + `localtime_r()` fix, exact 31 subjects (27 `sys_*` + 4 `diag_*`) verified against `ui.hpp` and `globals.xml`, `U8G2GLUI` consumer workflow + `scripts/u8g2gl_generate.py` + `portalBuilder.py` basename rule, opt-in `WITH_U8G2GL_INPUT` (`u8g2gl_dispatch()`, wake-and-swallow, zero overhead when off, CI caveat), tear-free 2 KB snapshot capture + `captureStoredPNG()` rationale, web portal tabs/REST routes/EventBus topics/MCP tools, `src/main.cpp`-matched wiring example (`cpp no-compile` since `Application` is gated on `#ifdef ESP_PLATFORM` under `-DUNIT_TEST`), and verified reference links.
  - `docs/developer/adr/adr-u8g2gl-display-integration.md` (created) — Follows `adr-ota-maintenance-boot.md` format covering upstream 40-char SHA `#f1882b87f2130c83ea78afe9b7428ec49813d73a`, in-place `WITH_DISPLAY_U8G2GL` rename and `hardware/_common/board_contract.h:48-53` `#error` guards, 6-interface module + `U8G2GLUI` single `ui_` namespace, zero SCons `AddBuildMiddleware` + `portalBuilder.py` basename uniqueness rule, `U8G2GLFaultScreen`, schema v3, `localtime_r()`, tear-free 2 KB capture, opt-in `WITH_U8G2GL_INPUT`, breaking SemVer + migration checklist, `sample-app esp32dev_all_on` `WARN` ceiling, 4 rejected alternatives, full 11-entry `PR-381` measured footprint table, and all follow-ups/gates (bench verification, manual closure of draft PR `#292`, `DisplayServiceHelper`, `check_doc_cpp_samples.py:42-44`, `.github/workflows/ci.yml:200-201`, `include/interfaces/IBootReporter.hpp:17`, and optional polish items).
  - `docs/developer/README.md` (updated) — Updated item `8. [Using Optional Modules]` to reference `U8G2GLDisplay` and link `../../modules/U8G2GLDisplay/README.md`; added `## Architecture Decision Records (ADRs)` indexing `adr-u8g2gl-display-integration.md` alongside existing ADRs.
- **Verification Results:**
  - `python3 scripts/doc_lint.py` → exit `0` (0 errors across scanned repo docs).
  - `python3 scripts/check_doc_cpp_samples.py modules/U8G2GLDisplay/README.md docs/developer/adr/adr-u8g2gl-display-integration.md docs/developer/README.md` → exit `0` (`Scanned files: 3`, `Total C++ blocks: 1`, `Skipped blocks: 1 SKIPPED`, `Failed blocks: 0 FAILED`, `0.30s`).
  - Relative markdown link check across all 3 owned files → exit `0` (`54/54 OK`, 0 broken; no links to concurrent `WO-382.4` file `systems/display/u8g2gl-display.md`).
  - `git diff --check` → exit `0`.
  - `pa wo verify --path "$(pwd)" WO-382.2` → exit `1` (`Scope hygiene check failed for WO-382.2` exclusively due to pre-existing dirty/untracked files under `.agents/plugins/principal-architect-workspace/` inherited in the worktree snapshot; no `receipt_id` emitted).
- **Verified Factual Discrepancy Notes (for PA visibility):**
  - Stale CI comment is at `.github/workflows/ci.yml:200-201` (not `:197`), cited accurately in the ADR.
  - `scripts/u8g2gl_generate.py` exists as a manual/optional thin SCons wrapper but is not currently wired into root/sample `extra_scripts`; documented accurately without overclaiming.
