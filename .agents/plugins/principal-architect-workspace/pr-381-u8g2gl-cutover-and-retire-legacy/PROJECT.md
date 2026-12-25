---
schema_version: 1
charter:
  pr_id: PR-381
  programme_id: prog-u8g2gl-display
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
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/check_doc_cpp_samples.py
    && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: 3a52c93cebe1a964f1dfbd8d53cef8e1e2d3779f720416d37f09ce9ad24ae770
status: AUDIT_APPROVED
approved_at: '2026-12-25T15:08:17.734649Z'
github_pr: null
work_orders:
- id: WO-381.1
  slug: wo1-u8g2gl-module-and-portal-cutover
  title: Cut over U8G2GLDisplay portal carousel.js, library.json U8G2GLUI dep, Audit
    R2 fixes, and delete legacy U8G2Display
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 2b43fcf0d81cd154d5127c747cb35eeefc979ec8
- id: WO-381.2
  slug: wo2-board-contract-and-root-cutover
  title: Flip WITH_DISPLAY_U8G2 -> WITH_DISPLAY_U8G2GL in board_contract, hardware/,
    platformio.ini, src/main.cpp, and test/stubs/
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 68d989a22b0f7db34d427dedceca7eac581906e9
- id: WO-381.3
  slug: wo3-unit-tests-and-legacy-test-removal
  title: Delete legacy test_u8g2Display, migrate test_mcpServer display tests to real
    U8G2GLDisplayModule, and update test_u8g2glDisplay
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: bd49a47cbd0fe6b9d4c455e9fbe420b630714d28
- id: WO-381.4
  slug: wo4-consumer-apps-migration
  title: Migrate sample-app (declarative screen_weather.xml + WeatherScreenController)
    and template-app (Path B safe) to WITH_DISPLAY_U8G2GL
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: 31341ffc49a45cd46b64b0fcbf6d2cf9c0c08541
- id: WO-381.5
  slug: wo5-ci-and-doc-sample-checker
  title: Update scripts/check_doc_cpp_samples.py and .github/workflows/ci.yml for
    WITH_DISPLAY_U8G2GL cut-over
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 5991f16aa6d58d12ed37c6d8ce82b95d5f303783
---

# PR-381 — feat(display): replace WITH_DISPLAY_U8G2 with WITH_DISPLAY_U8G2GL and retire legacy U8G2Display

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-02`** (mapped to `PR-381` to satisfy `pa_programme_charter`'s `PR-<NN>` format and avoid colliding with legacy `PR-02`).
> Stack position: Stacked on `PR-380` (`feat/pr-380-u8g2gl-module-and-system-ui`).

### Scope & Goals
1. **Atomic In-Place Flag Rename (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`):**
   - Replace `WITH_DISPLAY_U8G2` across all existing PlatformIO environments (`esp32dev`, `esp32dev_ha`, `esp32dev_ota`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `native`, `native_ha`, `sample-app`, `template-app`, and `crowpanel-128-rotary` `build_unflags`/`lib_ignore`).
   - Add fail-loud `#error` guard for removed `WITH_DISPLAY_U8G2` and mutual exclusion check between `WITH_DISPLAY_U8G2GL` and `WITH_DISPLAY_LVGL` in `hardware/_common/board_contract.h`.
   - Zero duplicate `*_u8g2gl` `[env:*]` targets.
2. **Retire Legacy `U8G2Display` & Complete Portal Asset Move:**
   - Delete `modules/U8G2Display/` and `test/test_unit/test_u8g2Display/`.
   - Move/recreate `carousel.js` into `modules/U8G2GLDisplay/web/carousel.js` atomically in the same PR (eliminating `scripts/portalBuilder.py` basename collision).
   - Update `web/display/display.js`, `web/portal/index.html`, and `src/main.cpp` for `U8G2GLDisplayModule` wiring and updated comments/routes.
3. **Migrate Apps, Tests, Checks, & CI:**
   - Migrate `sample-app/` (`WeatherBoard` → declarative `screen_weather.xml` using `u8g2gl` generated UI) and `template-app/` (preserving CI Path B standalone submodule smoke build compatibility).
   - Update `test/test_unit/test_mcpServer/`, `test/test_unit/test_u8g2glDisplay/`, and `test/stubs/` for cut-over parity.
   - Update `scripts/check_doc_cpp_samples.py` and `.github/workflows/ci.yml` (including `U8G2GL` codegen/check if needed and ensuring zero flash regression gate via `scripts/check_firmware_size.py`).

### Explicit Non-Goals
- **DO NOT** keep parallel `WITH_DISPLAY_U8G2` or `*_u8g2gl` build targets.
- **DO NOT** add `WITH_U8G2GL_INPUT` wiring (`PR-382`).
- **DO NOT** write developer guides/ADR/skill updates beyond minimal `scripts/check_doc_cpp_samples.py` fixes required for CI green (`PR-382`).
- **DO NOT** flash hardware without following `.agents/rules/03-versioning.md` (`Tag → Build → Flash`).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Contracts (from `PR-380`)
- Consumes `modules/U8G2GLDisplay/`, `uidesign/ssd1322-256x64/u8g2gl/` (`generated/`), `scripts/u8g2gl_generate.py`, and `cblabs-org/u8g2gl#f1882b87` pin.
- Preserves `IConfigurable` namespace `"display"` schema v3 parity (`brightness`, `flip`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `targetFps`, `clockFontSize`) for seamless upgrade from `/mod/display.json`.

### Build, Test, & Size-Gate Matrix (Required before Step 6A Audit)
- **Host tests (`pio_test`):** `native`, `native_ha`.
- **Firmware builds (`pio_build` + `scripts/check_firmware_size.py`):** `esp32dev`, `esp32dev_ha`, `esp32dev_ota`, `esp32s3nano`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary`, `sample-app`, `template-app` (confirming zero flash regression vs legacy baseline and CI Path B standalone submodule smoke build compatibility).
- **Hardware Bench Verification Gate (Mandatory before Final Merge):** Physical verification on **`esp32s3nano` + `esp32dev` SSD1322** following `.agents/rules/03-versioning.md` (Tag → Build → Flash; confirm `firmware_version`, boot splash, all system screens, screenshot PNG capture, and `/mod/display.json` schema v3 migration).

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_build`, `pio_test`, `pio_size_report`) — never raw `pio`/`esptool` CLI.
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py`
  - Confirm `grep -rn "WITH_DISPLAY_U8G2[^GL]"` yields only the fail-loud `#error` guard in `hardware/_common/board_contract.h` and intentional historical comments if any.
- **Downstream Handoff (`PR-382`):** Leaves zero legacy `U8G2Display` code, working `carousel.js` in `modules/U8G2GLDisplay/web/`, and verified size/test metrics for documentation and ADR.

## 3. Implementation Plan & Work Order Breakdown

Execution is strictly sequential across 5 bounded single-writer Work Orders so that every commit preserves `portalBuilder.py` basename-collision safety, clean `U8G2GLUI` single-namespace ownership, and green builds/tests:

| WO ID | Directory | Complexity | Depends On | Allowed Files | Objective |
|---|---|---|---|---|---|
| `WO-381.1` | `wo1-u8g2gl-module-and-portal-cutover` | `standard` | — | `modules/U8G2GLDisplay/`, `modules/U8G2Display/`, `web/display/display.js`, `web/portal/index.html` | Atomically move `carousel.js` → `modules/U8G2GLDisplay/web/carousel.js` and delete `modules/U8G2Display/`; wire `/carousel.js` tab + route; replace hardcoded `-I../../uidesign/...` with `U8G2GLUI` dep; fix PR-380 Audit R2 `NON-BLOCKING-2`/`3`/`5` & unused `TAG`; update portal comments. |
| `WO-381.2` | `wo2-board-contract-and-root-cutover` | `standard` | `WO-381.1` | `hardware/`, `platformio.ini`, `src/main.cpp`, `test/stubs/` | Add fail-loud `#error` for removed `WITH_DISPLAY_U8G2` + LVGL mutual exclusion in `board_contract.h`; flip `WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL` in-place (zero duplicate `*_u8g2gl` envs); add `uidesign/ssd1322-256x64` to `lib_extra_dirs` + `${u8g2gl.lib_deps}` on U8G2GL envs; wire `U8G2GLDisplayModule` in `src/main.cpp`; update `NativeU8G2DisplayType.h` comments. |
| `WO-381.3` | `wo3-unit-tests-and-legacy-test-removal` | `standard` | `WO-381.2` | `test/test_unit/test_u8g2Display/`, `test/test_unit/test_u8g2glDisplay/`, `test/test_unit/test_mcpServer/` | Delete `test/test_unit/test_u8g2Display/`; migrate `test_displayMcpTools.cpp` to real `U8G2GLDisplayModule` + remove `u8g2_module_mcp_stubs.cpp`; update `test_lifecycle.cpp` (`Carousel` tab), close PR-380 Audit R2 `NON-BLOCKING-1`/`4` test gaps; verify `native` & `native_ha` via `pio_test`. |
| `WO-381.4` | `wo4-consumer-apps-migration` | `architect` | `WO-381.3` | `sample-app/`, `template-app/` | Create `sample-app/uidesign/ssd1322-256x64/u8g2gl/` (8 contracted screens + `screen_weather.xml`, deterministic `generated/`) + `WeatherScreenController` replacing `WeatherBoard`/`WeatherWidget`; migrate `template-app/` reusing `../uidesign/ssd1322-256x64`; preserve CI Path B submodule `sed` smoke build (`tmp/pathb-smoke`). |
| `WO-381.5` | `wo5-ci-and-doc-sample-checker` | `standard` | `WO-381.4` | `scripts/check_doc_cpp_samples.py`, `.github/workflows/ci.yml` | Update `check_doc_cpp_samples.py` for `WITH_DISPLAY_U8G2GL` / `U8G2GLDisplay.hpp` (exempting legacy `IDisplayBoard` doc blocks deferred to `PR-382` / protected spec); update CI cache keys + `esp32s3nano_ble_ota` matrix coverage. |

### Key Design Decisions
- **Atomic `carousel.js` move (`WO-381.1`):** Deleting `modules/U8G2Display/` and creating `modules/U8G2GLDisplay/web/carousel.js` in the same WO prevents `scripts/portalBuilder.py` basename-collision failures at every commit.
- **Consumer UI ownership (`WO-381.1`, `WO-381.2`, `WO-381.4`):** `modules/U8G2GLDisplay/library.json` declares `{ "name": "U8G2GLUI" }` (no hardcoded relative `-I` path). Root and `template-app` provide `uidesign/ssd1322-256x64`; `sample-app` provides its own `sample-app/uidesign/ssd1322-256x64` (never `../uidesign/ssd1322-256x64`), honoring the single `ui_` namespace constraint.
- **Thread safety (`WO-381.1`, Audit R2 `NON-BLOCKING-2`):** HTTP/MCP mutating handlers enqueue `PendingControlCommand` into a FIFO `std::vector` queue drained inside `_drainPendingEvents()` on `tick()`; read handlers read a mutex-guarded `DisplayStatusSnapshot` (owned `std::string`s, updated on main loop / setters) and `getBrightness()`/`isDimmed()`/`isSleeping()` read cached atomics. `DisplayServiceHelper::registerBrightnessRoute()` is outside `PR-381` charter and noted as residual.
- **`captureStoredPNG()` (`WO-381.1`, Audit R2 `NON-BLOCKING-3`):** Intentionally remains `return false` to avoid running a 2 KiB snapshot copy + PNG encode on the 8 KiB `BOARD_HTTP_STACK_SIZE` httpd stack during `DeepStackExecutor` OOM fallback.

## 4. Outcome & Session Log

- `2026-12-25`: Claimed `PR-381` on `feat/pr-381-u8g2gl-cutover-and-retire-legacy` (stacked on `PR-380` @ `7bfff27d`). Authored 5 sequential single-writer Work Orders (`WO-381.1`..`WO-381.5`).
- `2026-12-25`: `WO-381.5` committed @ `5991f16a` (3 files, 45+/13-; `check_doc_cpp_samples.py`: 50 contracts / 40 samples / 0 failed, `pytest scripts/tests/`: 377 passed, `ci.yml` YAML valid + `pio-*-v4` + `esp32s3nano_ble_ota`). All 5 WOs complete; staging for Step 6A Cold-Firewall Audit.
