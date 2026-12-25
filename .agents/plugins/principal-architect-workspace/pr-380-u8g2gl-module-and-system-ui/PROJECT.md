---
schema_version: 1
charter:
  pr_id: PR-380
  programme_id: prog-u8g2gl-display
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
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/test_u8g2gl_generate.py
    && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate
    uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    generate --check uidesign/ssd1322-256x64/u8g2gl
  charter_locked: true
  charter_hash: 2c2407530f47eb12a2b3108bf17be9a82a3fdb5c6d1caaa5a6729deb45651330
status: APPROVED
approved_at: '2026-12-25T12:53:15.946911Z'
github_pr: null
work_orders:
- id: WO-380.1
  slug: wo1-generator-notices-pin
  title: Add simplified u8g2gl_generate.py, pytest suite, THIRD-PARTY-NOTICES row,
    and [u8g2gl] pin
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-380.2
  slug: wo2-ssd1322-system-ui
  title: Create uidesign/ssd1322-256x64/u8g2gl with all 8 contracted screens, samples,
    logo XBM, and committed generated/
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-380.3
  slug: wo3-u8g2gl-display-module
  title: Implement standalone modules/U8G2GLDisplay/ with full LVGLDisplay/U8G2Display
    interface parity
  complexity: architect
  status: PENDING
  attempts: 0
  commit_sha: null
- id: WO-380.4
  slug: wo4-host-tests-and-render-harness
  title: Add test/render/ CMake host render harness and test/test_unit/test_u8g2glDisplay/
    against real u8g2gl#f1882b87
  complexity: architect
  status: PENDING
  attempts: 0
  commit_sha: null
---

# PR-380 — feat(display): add standalone U8G2GLDisplayModule, ssd1322 system UI, and host tests

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-01`** (mapped to `PR-380` to satisfy `pa_programme_charter`'s `PR-<NN>` format and avoid colliding with legacy `PR-01`).
> Stack position: Root PR on `main` (`4513fcc6`), strictly additive.

### Scope & Goals
1. **Standalone `modules/U8G2GLDisplay/`** mirroring `modules/LVGLDisplay/` (zero dependency on `U8G2Display`):
   - Implements all 6 framework interfaces: `ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`.
   - Owns SPI + `U8G2_DISPLAY_TYPE _u8g2` initialized from `hardware/*/board.h` pins (`[D-22]`).
   - Native dirty-gated `ui_handler(_u8g2)` rendering (rate-capped by `targetFps` when animating, skipped when clean).
   - Tear-free 2 KB 1bpp tile snapshot PNG capture (mutex/tick-snapshot copy before `PngWriter::writeGrayscale1bppFromTiles()` on `png_worker`).
   - Minimal direct-U8G2 `U8G2GLFaultScreen` fallback shown **ONLY** if `!ui_display_matches(_u8g2)`.
   - `IConfigurable` namespace `"display"` schema v3 parity (`brightness`, `flip`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `targetFps`, `clockFontSize`, plus legacy `sleepTimeout` migration fallback) for seamless upgrade from `/mod/display.json`.
   - Salvage `formatDiagnostics()` / `readDiagnosticsInputs()` cleanly from `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/` where appropriate.
2. **Reference UI Project (`uidesign/ssd1322-256x64/u8g2gl/`):**
   - `library.json` name `U8G2GLUI`, `schema="0.7"`, target `ssd1322`.
   - All 8 contracted screens (`screen_sys_boot`, `screen_sys_configuring`, `screen_sys_wifi_wizard`, `screen_sys_ota`, `screen_sys_error`, `screen_sys_gate_helper`, `screen_sys_screensaver`, `screen_diagnostics`), `samples/`, `assets/cblabs_logo.xbm`, and committed deterministic `generated/`.
3. **Thin Generator Script & Attribution:**
   - Simplified `scripts/u8g2gl_generate.py` (NO SCons `AddBuildMiddleware` hack — generated `ui.cpp` owns `ui_binding_pool` via `u8g2gl_set_binding_pool()`) + unit tests `scripts/tests/test_u8g2gl_generate.py`.
   - Add `cblabs-org/u8g2gl` (`MIT`, `#f1882b87`) row to `THIRD-PARTY-NOTICES.md`.
4. **Host Unit Tests & CMake Render Harness:**
   - `test/render/` CMake host render harness (salvaged/adapted from prior spike) verifying all 8 screens render cleanly.
   - `test/test_unit/test_u8g2glDisplay/` running against real `https://github.com/cblabs-org/u8g2gl.git#f1882b87` (with minimal `test/stubs/` additions if needed).

### Explicit Non-Goals & Hard Prohibitions
- **DO NOT** create `modules/U8G2GLDisplay/web/carousel.js` in `PR-380` — `scripts/portalBuilder.py` enforces global basename uniqueness across `modules/*/web/*` (`sys.exit(1)` on clash) while `modules/U8G2Display/web/carousel.js` still exists. Defer to `PR-381`.
- **DO NOT** rename `WITH_DISPLAY_U8G2` or switch any existing build target (`esp32dev*`, `esp32s3nano*`, `native*`, `sample-app`, `template-app`, `crowpanel-128-rotary`) in `PR-380`.
- **DO NOT** add duplicate `[env:*]` targets (e.g. `*_u8g2gl`) to `platformio.ini`. Only a shared non-env pin section (e.g. `[u8g2gl]`) is permitted if needed to pin `https://github.com/cblabs-org/u8g2gl.git#f1882b87` cleanly alongside `modules/U8G2GLDisplay/library.json`.
- **DO NOT** modify `modules/U8G2Display/`, `hardware/`, `src/main.cpp`, `sample-app/`, `template-app/`, or docs (`PR-381` / `PR-382`).
- **DO NOT** implement `WITH_U8G2GL_INPUT` (`PR-382`).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Pin & Compatibility
- Pin: `https://github.com/cblabs-org/u8g2gl.git#f1882b87` (public repo; runtime `0.29.8`, CLI `0.47.12`, schema `0.7`, `olikraus/U8g2 ^2.36.18`).
- Local CLI: `/Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js` (at `fb3945e8` / CLI `0.47.14`; zero `runtime/` diff vs `f1882b87`). Generated code MUST pass `validate` and `generate --check` AND remain compatible with pinned runtime `0.29.8` (`U8G2GL_REQUIRE_RUNTIME_AT_LEAST(0, 29, 8)`, `U8G2GL_REQUIRE_SCHEMA_VERSION(0, 7)`).

### System UI Contract (`sys_*` + `screen_diagnostics`)
| Screen ID | Purpose |
|---|---|
| `screen_sys_boot` | Boot branding (`cblabs_logo.xbm`), status message, progress |
| `screen_sys_configuring` | AP/configuring state instructions and status |
| `screen_sys_wifi_wizard` | Wi-Fi provisioning/wizard prompt |
| `screen_sys_ota` | OTA maintenance/download progress and status |
| `screen_sys_error` | Fatal/non-fatal error title, message, and code |
| `screen_sys_gate_helper` | Precondition/gate unsatisfied guidance |
| `screen_sys_screensaver` | Dim/blank clock & burn-in mitigation (`clockFontSize`) |
| `screen_diagnostics` | Runtime diagnostics (heap, RSSI, uptime, IP, etc.) |

### Prior Spike Salvage Reference
- `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/` is read-only reference for salvageable assets only: `formatDiagnostics()`/`readDiagnosticsInputs()`, `test/render/`, simplified `scripts/u8g2gl_generate.py`, and `THIRD-PARTY-NOTICES.md` row. Do NOT copy the SCons `AddBuildMiddleware` hack or duplicate `U8G2Display` patterns.

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_test`, `pio_build`) — never raw `pio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py && pytest scripts/tests/test_u8g2gl_generate.py && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check uidesign/ssd1322-256x64/u8g2gl`
  - Plus CMake host render harness (`test/render/`) verifying all 8 screens and `pio_test` for `test_u8g2glDisplay` against real `u8g2gl#f1882b87`.
- **Downstream Handoff (`PR-381`):** `PR-381` expects `modules/U8G2GLDisplay/` (complete except `web/carousel.js`), `uidesign/ssd1322-256x64/u8g2gl/` with committed `generated/`, and passing host unit/render tests.

## 3. Implementation Plan & Work Order Breakdown

### Execution Topology & Disjoint Waves

| Wave | Work Order | Slug | Complexity | Depends On | Allowed Paths |
|---|---|---|---|---|---|
| 1 | `WO-380.1` | `wo1-generator-notices-pin` | `standard` | — | `scripts/u8g2gl_generate.py`, `scripts/tests/test_u8g2gl_generate.py`, `THIRD-PARTY-NOTICES.md`, `platformio.ini` (`[u8g2gl]` pin only) |
| 1 | `WO-380.2` | `wo2-ssd1322-system-ui` | `standard` | — | `uidesign/ssd1322-256x64/u8g2gl/` |
| 2 | `WO-380.3` | `wo3-u8g2gl-display-module` | `architect` | `WO-380.1`, `WO-380.2` | `modules/U8G2GLDisplay/` (NO `web/` dir in `PR-380`) |
| 3 | `WO-380.4` | `wo4-host-tests-and-render-harness` | `architect` | `WO-380.3` | `test/test_unit/test_u8g2glDisplay/`, `test/render/`, `test/stubs/` (minimal additive only) |

> Execution note: Although `WO-380.1` and `WO-380.2` have strictly disjoint `allowed_files`, Work Orders are executed sequentially on stacked WO branches (`pr-380-u8g2gl-module-and-system-ui/wo1-...` → `wo2-...` → `wo3-...` → `wo4-...`) so the untracked sibling PA workspace directories (`pr-381-*`, `pr-382-*`) are never split across parallel worktrees.

### Key Architectural Decisions for `PR-380`
1. **Zero `AddBuildMiddleware` Hack:** Upstream `cblabs-org/u8g2gl#f1882b87` (`0.29.8`, `"frameworks": "*"`, `"platforms": "*"`) owns `ui_binding_pool` inside generated `ui.cpp` via `u8g2gl_set_binding_pool()`. `scripts/u8g2gl_generate.py` is reduced to CLI resolution, invocation, and `env_uses_ui()`.
2. **Zero `modules/U8G2Display/` Dependency:** `modules/U8G2GLDisplay/` owns its own `IU8G2GLScreen.hpp`, `U8G2GLCarouselEngine`, and `U8G2GLScreensaverController` (renamed to avoid symbol collisions during the `PR-380` coexistence window prior to `PR-381` retiring `U8G2Display`).
3. **No `web/carousel.js` in `PR-380`:** `modules/U8G2GLDisplay/web/` is forbidden in `PR-380` to prevent `scripts/portalBuilder.py` basename collision with `modules/U8G2Display/web/carousel.js`. `registerTabs()` registers `Display`, `Settings`, and `Screenshot` only; `Carousel` tab and `carousel.js` route move in `PR-381`.
4. **Tear-Free 2 KB 1bpp Tile Snapshot Capture:** `U8G2GLDisplayModule` maintains a `_frameSnapshot` byte buffer (`tileWidth * tileHeight * 8`, 2048 bytes on 256×64 SSD1322) updated after rendering under `_frameSnapshotMutex` (microsecond `memcpy`, skipped when unchanged via `memcmp`). `capturePNG()` copies `_frameSnapshot` under lock into a local buffer and encodes via `PngWriter::writeGrayscale1bppFromTiles()` with no lock held, preventing tearing from `png_worker` without polling loops.
5. **Single Code-Drawn Fallback (`U8G2GLFaultScreen`):** Shown strictly when `!ui_display_matches(_u8g2)`. All 8 contracted screens (`sys_boot`, `sys_configuring`, `sys_wifi_wizard`, `sys_ota`, `sys_error`, `sys_gate_helper`, `sys_screensaver`, `diagnostics`) live in `uidesign/ssd1322-256x64/u8g2gl/` XML and committed `generated/`.
6. **Current `WifiManager` API:** `readDiagnosticsInputs()` uses `copyHostname()` / `copySSID()` (thread-safe APIs on `main`), not the stale `getHostname()` / `getSSID()` calls from the superseded spike. `formatDiagnostics()` emits UTF-8 middle dot `\xC2\xB7` rendered by `u8g2_font_helvR08_tf`.
7. **Real-Runtime Native Testing:** `test/test_unit/test_u8g2glDisplay/` compiles against the real pinned `cblabs-org/u8g2gl#f1882b87` and real generated `U8G2GLUI` sources (via a thin `u8g2gl_ui_sources.cpp` unity wrapper so `[env:native]` stays untouched), using real `u8x8_display_info_t` geometry + tile buffer + `sendBuffer()` counters in its native stub. `test/render/` compiles against real `U8g2 2.36.18` (supporting both `csrc/`+`cppsrc/` and Arduino `src/clib/` layouts without `.git/`) and real `u8g2gl` (`file(GLOB_RECURSE ...)` excluding `/src/editor/`).

### `PR-380` → `PR-381` Handoff Checklist
- Replace `-I../../uidesign/ssd1322-256x64/u8g2gl/generated` in `modules/U8G2GLDisplay/library.json` with a `"U8G2GLUI"` dependency once `uidesign/ssd1322-256x64` is added to `lib_extra_dirs` (so downstream `sample-app`/`template-app` can supply their own `U8G2GLUI` project).
- Wire `pre:scripts/u8g2gl_generate.py` into `extra_scripts` and inherit `${u8g2gl.lib_deps}` in target envs.
- Add `U8G2GLDisplay` to `crowpanel-128-rotary`'s `lib_ignore` (keep `LVGLDisplay` ignored on SSD1322 envs).
- Move `modules/U8G2Display/web/carousel.js` → `modules/U8G2GLDisplay/web/carousel.js`, wire `/carousel.js` route and `"Carousel"` sub-tab pill, and delete `modules/U8G2Display/`.
- Update `test_u8g2glDisplay` when `WITH_DISPLAY_U8G2GL` replaces `WITH_DISPLAY_U8G2`.

## 4. Outcome & Session Log
