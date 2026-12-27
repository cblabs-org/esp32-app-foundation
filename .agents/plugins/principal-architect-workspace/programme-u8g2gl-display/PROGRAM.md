---
schema_version: 1
programme_id: prog-u8g2gl-display
title: U8G2GL Dot-Matrix Display Integration
base_branch: main
status: DRAFT
prs:
- id: PR-380
  slug: pr-380-u8g2gl-module-and-system-ui
  title: 'feat(display): add standalone U8G2GLDisplayModule, ssd1322 system UI, and
    host tests'
  branch: feat/pr-380-u8g2gl-module-and-system-ui
  base_branch: main
  depends_on: []
  allowed_modules:
  - modules/U8G2GLDisplay/
  - uidesign/ssd1322-256x64/u8g2gl/
  - scripts/u8g2gl_generate.py
  - scripts/tests/test_u8g2gl_generate.py
  - THIRD-PARTY-NOTICES.md
  - test/test_unit/test_u8g2glDisplay/
  - test/render/
  - test/stubs/
  - platformio.ini
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-381
  slug: pr-381-u8g2gl-cutover-and-retire-legacy
  title: 'feat(display): replace WITH_DISPLAY_U8G2 with WITH_DISPLAY_U8G2GL and retire
    legacy U8G2Display'
  branch: feat/pr-381-u8g2gl-cutover-and-retire-legacy
  base_branch: feat/pr-380-u8g2gl-module-and-system-ui
  depends_on:
  - PR-380
  allowed_modules:
  - platformio.ini
  - hardware/
  - src/main.cpp
  - modules/U8G2GLDisplay/
  - modules/U8G2Display/
  - sample-app/
  - template-app/
  - web/display/display.js
  - web/portal/index.html
  - test/test_unit/test_u8g2Display/
  - test/test_unit/test_u8g2glDisplay/
  - test/test_unit/test_mcpServer/
  - test/stubs/
  - scripts/check_doc_cpp_samples.py
  - .github/workflows/ci.yml
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-382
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
  status: PLANNED
  github_pr: null
- id: PR-383
  slug: pr-383-u8g2gl-flash-quick-wins
  title: 'perf(display): reclaim ~4 KB flash in U8G2GLDisplay (dots mode, helvR08_tr,
    fixed snapshot/control arrays)'
  branch: feat/pr-383-u8g2gl-flash-quick-wins
  base_branch: feat/pr-382-u8g2gl-input-docs-and-cleanup
  depends_on:
  - PR-382
  allowed_modules:
  - uidesign/ssd1322-256x64/u8g2gl/
  - sample-app/uidesign/ssd1322-256x64/u8g2gl/
  - modules/U8G2GLDisplay/
  - test/test_unit/test_u8g2glDisplay/
  - test/test_unit/test_mcpServer/
  - test/render/
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-384
  slug: pr-384-u8g2gl-exemplar-fixes
  title: 'fix(display,sample-app): fix hardware timing/SPI/unicode bugs and elevate
    U8G2GLDisplay to exemplar quality'
  branch: feat/pr-384-u8g2gl-exemplar-fixes
  base_branch: feat/pr-383-u8g2gl-flash-quick-wins
  depends_on:
  - PR-383
  allowed_modules:
  - modules/U8G2GLDisplay/
  - lib/DisplayServiceHelper/
  - uidesign/ssd1322-256x64/u8g2gl/
  - sample-app/
  - web/display/display.js
  - include/interfaces/IBootReporter.hpp
  - include/types/BootBranding.h
  - include/utils/BufferStream.h
  - test/test_unit/test_u8g2glDisplay/
  - test/test_unit/test_mcpServer/
  - test/test_unit/test_displayServiceHelper/
  - test/test_helpers/
  - test/render/
  - scripts/check_doc_cpp_samples.py
  - .github/workflows/ci.yml
  - docs/developer/sample-app-walkthrough.md
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
- id: PR-386
  slug: pr-386-u8g2gl-stored-png-esp32dev
  title: 'fix(U8G2GLDisplay): implement zero-heap captureStoredPNG() for zero-PSRAM
    esp32dev screenshots'
  branch: feat/pr-386-u8g2gl-stored-png-esp32dev
  base_branch: feat/pr-384-u8g2gl-exemplar-fixes
  depends_on:
  - PR-384
  allowed_modules:
  - modules/U8G2GLDisplay/
  - test/test_unit/test_u8g2glDisplay/
  - docs/developer/adr/
  - .agents/skills/framework-expert/systems/display/
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  status: PLANNED
  github_pr: null
---

# U8G2GL Dot-Matrix Display Integration

## 1. Architectural Vision & System Invariants

Replace the legacy C++ board-class `U8G2Display` module with a standalone, declarative XML-driven **`U8G2GLDisplayModule`** mirroring `modules/LVGLDisplay/`, powered by upstream `cblabs-org/u8g2gl` (`#f1882b87`).

> **PR ID Mapping:** `pa_programme_charter` enforces `PR-<NN>` identifiers and `PR-01..PR-03` already exist in the workspace archive. Logical programme slots map as:
> - `PR-380` (`PR-U8G2GL-01`): Standalone `U8G2GLDisplayModule`, `ssd1322` system UI, thin generator script, and host tests (additive)
> - `PR-381` (`PR-U8G2GL-02`): Atomic in-place `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL` cut-over and retirement of legacy `U8G2Display`
> - `PR-382` (`PR-U8G2GL-03`): Opt-in `WITH_U8G2GL_INPUT`, `U8G2GLDisplay` docs/ADR, skill sync, and release/migration notes

### Programme Invariants
1. **Upstream U8G2GL Pin & Compatibility:** Pin `https://github.com/cblabs-org/u8g2gl.git#f1882b87` (public GitHub repo; runtime `0.29.8`, CLI `0.47.12`, schema `0.7`, `olikraus/U8g2 ^2.36.18`). Local CLI at `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js` (`fb3945e8`, CLI `0.47.14`) has zero `runtime/` diff from `f1882b87`, and generated output MUST satisfy `U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)` and `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)`.
2. **In-Place Flag Rename (No Duplicate Targets):** Rename `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL` across existing PlatformIO environments (`esp32dev`, `esp32dev_ha`, `esp32dev_ota`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `native`, `native_ha`, `sample-app`, `template-app`, and `crowpanel-128-rotary` `build_unflags`/`lib_ignore`). Do **NOT** create parallel `*_u8g2gl` `[env:*]` targets. Add a fail-loud `#error` guard for removed `WITH_DISPLAY_U8G2` and mutual exclusion between `WITH_DISPLAY_U8G2GL` and `WITH_DISPLAY_LVGL` in `hardware/_common/board_contract.h`.
3. **`portalBuilder.py` Basename Collision Rule:** `scripts/portalBuilder.py` scans `modules/*/web/*` and exits with status `1` on duplicate basenames (`sys.exit(1)`). `modules/U8G2GLDisplay/web/carousel.js` MUST **NOT** be created in `PR-380` while `modules/U8G2Display/web/carousel.js` still exists; it is added/moved only in `PR-381` alongside the deletion of `modules/U8G2Display/`.
4. **Single `ui_` Namespace & Clean Ownership:** Generated `ui.cpp` owns `ui_binding_pool` via `u8g2gl_set_binding_pool()`. Use a thin `scripts/u8g2gl_generate.py` wrapper — **NO** SCons `AddBuildMiddleware` hack.
5. **Standalone Module Mirroring `LVGLDisplay`:** `U8G2GLDisplayModule` implements all 6 framework interfaces (`ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`), owns SPI + `U8G2_DISPLAY_TYPE _u8g2` from `hardware/*/board.h` pins (`[D-22]`), and carries **zero** dependency on `U8G2Display`.
6. **Config Schema v3 Parity:** Preserve `IConfigurable` namespace `"display"` schema v3 (`brightness`, `flip`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `targetFps`, `clockFontSize`, plus legacy `sleepTimeout` migration fallback) so existing `/mod/display.json` files upgrade seamlessly.
7. **Breaking SemVer Impact:** Deleting `modules/U8G2Display/` and removing `WITH_DISPLAY_U8G2` (with fail-loud `#error`) is a **breaking API/build-flag change** for downstream consumers; document migration steps and note the breaking change in `CHANGELOG.md` (`PR-382`) and release tagging (`03-versioning.md`).
8. **Zero Flash Regression & Optional Input Overhead:** Target zero flash regression vs legacy `U8G2Display` across built firmware targets (`scripts/check_firmware_size.py` in `PR-381`). In `PR-382`, `WITH_U8G2GL_INPUT` MUST compile out with zero flash penalty when disabled.
9. **Verification & Tooling Discipline:** Comply with Newlib-nano `printf` safety (`scripts/check_newlib_printf.py`), MCP-first PlatformIO tooling (`pio-antigravity`, `.agents/rules/04-mcp-tooling.md`), and Tag → Build → Flash hardware gating (`.agents/rules/03-versioning.md`) on `esp32s3nano` + `esp32dev` SSD1322 prior to final human merge.
10. **Superseded Prior Spike / Draft PR:** Salvage only vetted reference pieces from `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/` (`formatDiagnostics()`/`readDiagnosticsInputs()`, `test/render/`, simplified `scripts/u8g2gl_generate.py`, `THIRD-PARTY-NOTICES.md` row). Superseded draft PR `#292` should be closed manually by the human maintainer (VCS mode is `local_git`; do not run `gh pr close` autonomously).

## 2. Cross-PR Contracts & Interfaces

```text
main (4513fcc6)
 └── feat/pr-380-u8g2gl-module-and-system-ui      [PR-380 / PR-U8G2GL-01]
      └── feat/pr-381-u8g2gl-cutover-and-retire-legacy  [PR-381 / PR-U8G2GL-02]
           └── feat/pr-382-u8g2gl-input-docs-and-cleanup [PR-382 / PR-U8G2GL-03]
```

- **`PR-380` → `PR-381` Contract:**
  - `PR-380` delivers a self-contained, additive `modules/U8G2GLDisplay/` (NO `web/carousel.js` yet!), `uidesign/ssd1322-256x64/u8g2gl/` (`library.json` name `U8G2GLUI`, `schema="0.7"`, target `ssd1322`, all 8 contracted screens + committed deterministic `generated/`), `scripts/u8g2gl_generate.py` + pytest suite, `THIRD-PARTY-NOTICES.md`, `test/render/` CMake host render harness, and `test/test_unit/test_u8g2glDisplay/` running against real `cblabs-org/u8g2gl#f1882b87`.
  - No existing `[env:*]` target switches off `WITH_DISPLAY_U8G2` in `PR-380`. Optional shared `[u8g2gl]` pin section in `platformio.ini` is allowed ONLY if needed to supply the `#f1882b87` dependency cleanly (zero duplicate `[env:*]` targets).
  - `PR-381` atomically flips all targets from `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, enforces fail-loud `#error` + LVGL mutual exclusion in `hardware/_common/board_contract.h`, adds `modules/U8G2GLDisplay/web/carousel.js`, deletes `modules/U8G2Display/` and `test/test_unit/test_u8g2Display/`, migrates `sample-app/` (`WeatherBoard` → `screen_weather.xml`) and `template-app/` (preserving CI Path B standalone submodule smoke build compatibility), updates `test/test_unit/test_mcpServer/`, `scripts/check_doc_cpp_samples.py`, and `.github/workflows/ci.yml`.
- **`PR-381` → `PR-382` Contract:**
  - `PR-382` builds on the retired-legacy state to add opt-in `WITH_U8G2GL_INPUT` (`ButtonModule`/`EncoderModule` → `ui_dispatch()`), `modules/U8G2GLDisplay/README.md` mirroring `modules/LVGLDisplay/README.md`, ADR `docs/developer/adr/adr-u8g2gl-display-integration.md`, updated developer docs, synced `.agents/skills/framework-expert/`, `README.md`, and `CHANGELOG.md` (documenting breaking removal of `U8G2Display` and manual close reminder for draft PR `#292`).
- **System UI Contract (`sys_*` + `screen_diagnostics`):**
  - 8 contracted screens: `screen_sys_boot`, `screen_sys_configuring`, `screen_sys_wifi_wizard`, `screen_sys_ota`, `screen_sys_error`, `screen_sys_gate_helper`, `screen_sys_screensaver`, `screen_diagnostics`.
  - Fallback: minimal direct-U8G2 `U8G2GLFaultScreen` shown **only** when `!ui_display_matches(_u8g2)`.
  - Tear-free screenshot capture: 2 KB 1bpp tile snapshot copy under mutex/tick before `PngWriter::writeGrayscale1bppFromTiles()` on `png_worker`.

## 3. Programme Session Log

- `2026-12-25`: Programme `prog-u8g2gl-display` initialized on `main` @ `4513fcc6` (clean tree, `Mode: autonomous | VCS: local_git | Memory: builtin`) implementing user-approved decisions from conversation `ce58056c-5368-40b3-b19e-77d93a8d9102`. Three stacked PR Charters locked (`PR-380`, `PR-381`, `PR-382`, mapping logical `PR-U8G2GL-01..03`). Ready to start Tier 2 PA for `PR-380`.
- `2026-12-25`: `PR-380` (`PR-U8G2GL-01`) reached `AUDIT_APPROVED` on `feat/pr-380-u8g2gl-module-and-system-ui` @ `7bfff27d` (`AUDIT-round-2.md`: 0 blocking, 5 non-blocking; 28/28 `test_u8g2glDisplay`, 1206/1206 full native pre-WO8, 16/16 PBM render frames, 30/30 pytest, 0 printf violations). Full 40-char upstream pin SHA: `f1882b87f2130c83ea78afe9b7428ec49813d73a`. Starting `PR-381` (`PR-U8G2GL-02`).
- `2026-12-25`: `PR-381` (`PR-U8G2GL-02`) reached `AUDIT_APPROVED` (Round 1) on `feat/pr-381-u8g2gl-cutover-and-retire-legacy` @ `bbf08076` (code HEAD `6d1a2830`; 0 blocking, 6 non-blocking; `991/991` `native`, `1015/1015` `native_ha`, `377` pytest, `111` web, `50/40/0` doc C++ samples, `0` printf, 16/16 firmware + `tmp/pathb-smoke` GREEN). Flash delta vs legacy Dec 20–23 baseline: `+19.9–21.8 KiB` binary / `+20.3–22.3 KB` decimal (`root esp32dev_ota`: `1,485,979 B` / `94.5%`, `86,885 B` = `84.8 KiB` / `86.9 KB` decimal free; `sample-app esp32dev_all_on` `98.6%` via `WARN` ceiling; `crowpanel-128-rotary` `+32 B`). Mandatory hardware bench verification (`esp32s3nano` + `esp32dev` SSD1322, `.agents/rules/03-versioning.md`) remains required prior to final human merge. Starting `PR-382` (`PR-U8G2GL-03`).
- `2026-12-25`: `PR-382` (`PR-U8G2GL-03`) reached `AUDIT_APPROVED` (Round 1: 0 blocking, 4 minor non-blocking) on `feat/pr-382-u8g2gl-input-docs-and-cleanup` @ `d52a7ee2` (audited code HEAD `e9d66fc8`, stacked on `PR-381` @ `bbf08076`; `WO-382.1..4`). `WITH_U8G2GL_INPUT`-off `esp32dev` parity: Flash/IRAM/`.bss`/image `+0 B` (`1,390,355 B` / `1,390,612 B`; `Flash Data -16 B` / `.data +16 B`). Checks: `992/992` `native` (`33/33` `test_u8g2glDisplay`), `5/5` host `-DWITH_U8G2GL_INPUT`, `377` pytest, `47/40/0` doc C++ samples, `doc_lint` OK, `0` printf violations, `364/364` links OK.
- `2026-12-25`: **Programme Implementation Complete — Pending Human Actions:** (1) Hardware bench verification on `esp32s3nano` + `esp32dev` SSD1322 per `.agents/rules/03-versioning.md` (Tag → Build → Flash; confirm `firmware_version`, boot splash, system screens, PNG capture, `/mod/display.json` schema v3 migration); (2) manually close superseded draft PR `#292`; (3) push, open, review, and merge stacked PRs `PR-380` → `PR-381` → `PR-382` (note breaking SemVer impact of removing `U8G2Display` / `WITH_DISPLAY_U8G2`); (4) review/triage minor non-blocking audit follow-ups (5 from `PR-380`, 6 from `PR-381`, 4 from `PR-382`) and note pre-existing `pa-daemon` `PR-341` attention items.
- `2026-12-25`: User approved follow-on flash quick-wins PR **`PR-383`** (`feat/pr-383-u8g2gl-flash-quick-wins`, stacked on `PR-382` @ `d52a7ee2`) targeting `~3.8–4.5 KB` reclamation (`long_mode="dots"`, `u8g2_font_helvR08_tr` + ASCII `" | "`, fixed zero-heap snapshot/control arrays). `PR-380..PR-382` remain untouched at `AUDIT_APPROVED`.
- `2026-12-25`: `PR-383` (`PR-U8G2GL-04`) reached `AUDIT_APPROVED` (Round 1: 0 blocking, 4 minor non-blocking) on `feat/pr-383-u8g2gl-flash-quick-wins` @ `b43a8130` (audited code HEAD `3418b65b`, stacked on `PR-382` @ `d52a7ee2`; `WO-383.1..4`). Flash reclaimed: `-3,080` to `-3,272 B` across targets (`root esp32dev_ota`: `1,482,899 B` / `94.3%`; `sample-app esp32dev_all_on`: `1,547,535 B` / `98.4%`; `u8g2gl_scroll_label.cpp.o` `0 B`, `u8g2_font_helvR08_tf` `0 B`, `std::vector<BoardSnapshot>`/`PendingControlCommand` `0` symbols). Checks: `994/994` `native`, `1018/1018` `native_ha`, `16/16` PBM frames, `111/111` web, `377` pytest, `47/40/0` doc C++ samples. All 4 stacked PRs (`PR-380` → `PR-381` → `PR-382` → `PR-383`) are `AUDIT_APPROVED` and ready for human bench verification (`esp32s3nano` + `esp32dev` SSD1322 per `.agents/rules/03-versioning.md`), manual close of draft PR `#292`, push/open/merge, and minor non-blocking follow-up triage (5/6/4/4 across `PR-380..383`).
- `2026-12-27`: Live `esp32s3nano` (`v1.0.2-dev.4`) bench testing + adversarial Principal-Engineer review (`cbac3e14-e669-4786-b165-5cb08f0a9f03`) surfaced P0/P1 timing, SPI-thread-safety, Unicode `°C`, precondition-thrash, XML glyph-box, and refactoring issues. User approved follow-on **`PR-384`** (`feat/pr-384-u8g2gl-exemplar-fixes`, stacked on `PR-383` @ `b43a8130`). `PR-380..PR-383` remain untouched at `AUDIT_APPROVED`; `v1.0.2-dev.5` bench re-verification follows `PR-384` `AUDIT_APPROVED`.
- `2026-12-27`: `PR-384` (`PR-U8G2GL-05`) reached **`AUDIT_APPROVED`** (Round 1: 0 blocking, 4 minor non-blocking) on `feat/pr-384-u8g2gl-exemplar-fixes` @ `aefb6b38de5c4127f874c6bb5d8c70c43b13b441` (audited code `HEAD`: `f86a985eeccef9efdaf757ce9d7e08f416260fb3`, stacked on `PR-383` @ `b43a8130`). This closeout commit updates only `PROGRAM.md`.

### Final Stacked PR Summary (`prog-u8g2gl-display`, restacked onto `main` @ `0e3923ea`)

| Logical / PA ID | Branch | Base | Status | Restacked SHA *(Pre-Restack `AUDIT_APPROVED`)* |
|---|---|---|---|---|
| `PR-U8G2GL-01` / `PR-380` | `feat/pr-380-u8g2gl-module-and-system-ui` | `main` (`0e3923ea`) | `AUDIT_APPROVED` (Round 2: 0/5) | `f722bf4f42998331c5ac3bd544cbfd4c62878e6f` *(`7bfff27d`)* |
| `PR-U8G2GL-02` / `PR-381` | `feat/pr-381-u8g2gl-cutover-and-retire-legacy` | `feat/pr-380-...` | `AUDIT_APPROVED` (Round 1: 0/6) | `2f082fdc20139bbdfee40780f596cbae4d8dc488` *(`bbf08076`)* |
| `PR-U8G2GL-03` / `PR-382` | `feat/pr-382-u8g2gl-input-docs-and-cleanup` | `feat/pr-381-...` | `AUDIT_APPROVED` (Round 1: 0/4) | `365ac043b69d1eed1a38a7e67099892148ccdaa7` *(`d52a7ee2`)* |
| `PR-U8G2GL-04` / `PR-383` | `feat/pr-383-u8g2gl-flash-quick-wins` | `feat/pr-382-...` | `AUDIT_APPROVED` (Round 1: 0/4) | `ef8e30d34bc7fd1e640b90309389ba7b82c9eaa7` *(`b43a8130`)* |
| `PR-U8G2GL-05` / `PR-384` | `feat/pr-384-u8g2gl-exemplar-fixes` | `feat/pr-383-...` | `AUDIT_APPROVED` (Round 1: 0/4) | `4670db91297a61a90c08f05ccf0758608cb43dc3` *(audit `458a187c`, pre-restack `aefb6b38`)* |
| `PR-U8G2GL-06` / `PR-386` | `feat/pr-386-u8g2gl-stored-png-esp32dev` | `feat/pr-384-...` | `AUDIT_APPROVED` (Round 1: 0/3) | `1a0ad02f67df467d958d96a024101ed097732b77` *(code `63df34b6`; `PROGRAM.md` tip follows)* |

- `2026-12-27`: **Restacked onto `main` @ `0e3923eae049544406bee5195e9b10657e7e1587`** (PR `#381`, `DataManager` WiFi/lwIP readiness gate resolving `#380`). `git rebase --onto main 4513fcc640f0007a7a6c27b2b50b678cf4d82af0 --update-refs --autostash` rebased 78/78 commits cleanly with zero conflicts and zero file overlap with PR `#381`.
- `2026-12-27`: `PR-386` (`PR-U8G2GL-06`, `feat/pr-386-u8g2gl-stored-png-esp32dev`) reached **`AUDIT_APPROVED`** (Round 1: 0 blocking, 3 non-blocking) at `1a0ad02f67df467d958d96a024101ed097732b77` (audited code `63df34b64b03f06d6d5fc9606d0ff94736fe10a2`, stacked on `PR-384` @ `4670db91`). Zero-heap `captureStoredPNG(Print&)` verified via `xtensa-esp32-elf-objdump`: **`96 B` combined stack frame** (`32 B` `captureStoredPNG` + `64 B` `writeGrayscale1bppFromTiles`). Matrix: `native` PASS, `native_ha` PASS, `doc_lint` PASS, `check_newlib_printf` PASS, `check_doc_cpp_samples` `47/40/0` failed, root `esp32dev` `1,391,792 B` (`88.5%`), `sample-app esp32dev` `1,484,208 B` (`94.4%`), `nm` 0-symbol checks PASS. This commit updates only `PROGRAM.md`.

### `PR-384` Final Firmware Size & Verification Matrix

| Target | Flash Used / Slot | % Used | Free | RAM Used |
|---|---|---|---|---|
| root `esp32dev` | `1,391,120 / 1,572,864 B` | `88.4%` | `177.5 KiB` | `61,488 B` |
| root `esp32dev_ota` | `1,487,328 / 1,572,864 B` | `94.6%` | `83.5 KiB` | `68,408 B` |
| root `esp32s3nano` | `1,420,976 / 4,194,304 B` | `33.9%` | `2,708.3 KiB` | `63,756 B` |
| root `crowpanel-128-rotary` | `1,948,208 / 4,194,304 B` | `46.4%` | `2,193.5 KiB` | `66,068 B` |
| `sample-app esp32dev` | `1,483,488 / 1,572,864 B` | `94.3%` | `87.3 KiB` | `61,860 B` |
| `sample-app esp32dev_all_on` | `1,551,984 / 1,572,864 B` | `98.7%` | `20.4 KiB` *(Unicode enabled)* | `69,788 B` |
| `sample-app esp32s3nano` | `1,499,264 / 4,194,304 B` | `35.7%` | `2,631.9 KiB` | `64,244 B` |
| `template-app esp32dev` | `1,350,848 / 1,572,864 B` | `85.9%` | `216.8 KiB` | `59,964 B` |

- **Tests & Gates:** `native` (`test_displayServiceHelper` `5/5`, `test_u8g2glDisplay` `46/46`, `test_mcpServer` incl. `36/36` `test_displayMcpTools`, `test_weather`), `native_ha`, host `g++ -DWITH_U8G2GL_INPUT` `7/7`, render harness `16/16`, `check_newlib_printf` OK, `doc_lint` OK, `check_doc_cpp_samples` `47/40/0` failed, pytest `377/377`, web `111/111`, and `nm` 0-symbol verification passed for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch`.
- **Next Actions:** Tag `v1.0.2-dev.5`, rebuild, and execute live `esp32s3nano` + `esp32dev` SSD1322 bench verification per `.agents/rules/03-versioning.md`; manually close superseded draft PR `#292`; push, open, review, and merge `PR-380` → `PR-384` (breaking SemVer change removing `U8G2Display` / `WITH_DISPLAY_U8G2`).
