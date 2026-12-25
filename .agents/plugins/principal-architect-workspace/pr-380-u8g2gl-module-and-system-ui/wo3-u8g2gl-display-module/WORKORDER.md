---
schema_version: 1
wo_id: WO-380.3
pr_id: PR-380
title: Implement standalone modules/U8G2GLDisplay/ with full LVGLDisplay/U8G2Display
  interface parity
complexity: architect
depends_on:
- WO-380.1
- WO-380.2
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/
forbidden_files:
- modules/U8G2GLDisplay/web/
- modules/U8G2Display/
- hardware/
- src/
- sample-app/
- template-app/
- platformio.ini
- uidesign/
- test/
required_skills:
- embedded-systems
- framework-expert
verification_command: 'python3 scripts/check_newlib_printf.py && python3 -c "import
  pathlib, re, json; m = pathlib.Path(''modules/U8G2GLDisplay''); assert not (m /
  ''web'').exists(), ''web/ forbidden in PR-380 (portalBuilder collision)''; req =
  [''library.json'',''IU8G2GLScreen.hpp'',''U8G2GLCarouselEngine.hpp'',''U8G2GLCarouselEngine.cpp'',''U8G2GLScreensaverController.hpp'',''U8G2GLScreensaverController.cpp'',''U8G2GLDisplay.hpp'',''U8G2GLDisplay.cpp'',''screens/U8G2GLFaultScreen.hpp'',''screens/U8G2GLFaultScreen.cpp'',''screens/DiagnosticsScreen.hpp'',''screens/DiagnosticsScreen.cpp'',''screens/SystemScreens.hpp'',''screens/SystemScreens.cpp''];
  assert all((m / f).is_file() for f in req), f''missing files: {[f for f in req if
  not (m/f).is_file()]}''; hpp = (m / ''U8G2GLDisplay.hpp'').read_text(); cls = re.search(r''class\s+U8G2GLDisplayModule\s*:[^{]+'',
  hpp); assert cls, ''U8G2GLDisplayModule class header missing''; [None for i in (''ITickable'',''IConfigurable'',''IWebContributor'',''IMCPContributor'',''IDisplayModule'',''IOtaMaintenanceModule'')
  if re.search(r''\b'' + i + r''\b'', cls.group(0)) or (_ for _ in ()).throw(AssertionError(f''missing
  base interface {i}''))]; strip_c = lambda s: re.sub(r''/\*.*?\*/|//[^\n]*'', '''',
  s, flags=re.S); code = ''\n''.join(strip_c(p.read_text()) for p in m.rglob(''*'')
  if p.is_file() and p.suffix in (''.hpp'',''.h'',''.cpp'',''.json'')); assert not
  re.search(r''#include\s+[<"].*U8G2Display|\bU8G2DisplayModule\b|\bIDisplayBoard\b'',
  code), ''forbidden U8G2Display dependency''; lib = json.loads((m / ''library.json'').read_text());
  assert ''f1882b87'' in json.dumps(lib.get(''dependencies'', [])) and ''U8G2Display''
  not in json.dumps(lib.get(''dependencies'', [])); diag = (m / ''screens'' / ''DiagnosticsScreen.cpp'').read_text();
  assert ''copyHostname'' in diag and ''copySSID'' in diag and ''getHostname()'' not
  in diag and ''getSSID()'' not in diag; assert ''\\xC2\\xB7'' in diag and ''\\xB7''
  not in diag.replace(''\\xC2\\xB7'', ''''); cpp = (m / ''U8G2GLDisplay.cpp'').read_text();
  assert ''ui_display_matches'' in cpp and ''writeGrayscale1bppFromTiles'' in cpp;
  rt = re.search(r''void\s+U8G2GLDisplayModule::registerTabs\s*\([^)]*\)\s*\{([^}]*)\}'',
  cpp, re.S); assert rt, ''registerTabs body missing''; assert ''carousel.js'' not
  in rt.group(1) and ''Carousel'' not in rt.group(1)"'
max_attempts: 5
max_structural_failures: 2
spec_hash: baff4da3de733cef78b069ee14e7cd5cc557e025c7dc21992579348197a5ac97
completion:
  status: COMPLETED
  receipt_id: null
  commit_sha: e83c92944c2ca2594b381f4c6ee58c7076357a34
  files_modified:
  - modules/U8G2GLDisplay/
  verification_summary: "Exact verification_command exited 0 (check_newlib_printf: OK, 0 violations; all 14 required files present; no web/ dir; all 6 base interfaces inherited; zero U8G2Display/U8G2DisplayModule/IDisplayBoard dependencies; library.json pins f1882b87; DiagnosticsScreen uses copyHostname/copySSID and UTF-8 \\xC2\\xB7; ui_display_matches and writeGrayscale1bppFromTiles present; registerTabs has no Carousel/carousel.js). Additional clang++ -std=c++17 -fsyntax-only -Wall -Wextra checks passed with 0 errors and 0 warnings in module sources across all 7 .cpp files (including U8G2GLDisplay.cpp both with and without -DWITH_OTA against real U8G2GL/src, generated ui.hpp, and native U8g2/ArduinoJson). pa wo verify WO-380.3 exited 1 solely due to pre-existing dirty/untracked .agents/plugins/principal-architect-workspace/ files."
---

# WO-380.3 — Implement standalone modules/U8G2GLDisplay/ with full LVGLDisplay/U8G2Display interface parity

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.3` for `PR-380` (`prog-u8g2gl-display`).
Implement the standalone `modules/U8G2GLDisplay/` library mirroring `modules/LVGLDisplay/` with ZERO dependency on `modules/U8G2Display/`, wired against the generated `uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp` symbols from `WO-380.2` and pinned `cblabs-org/u8g2gl#f1882b87`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `modules/U8G2GLDisplay/` ONLY.
- **Hard Prohibitions:**
  - **NO** `modules/U8G2GLDisplay/web/` directory or `carousel.js` (`scripts/portalBuilder.py` exits `1` on basename collision while `modules/U8G2Display/web/carousel.js` exists — deferred to `PR-381`).
  - **NO** reference to, include of, or dependency on `modules/U8G2Display/`, `U8G2DisplayModule`, or `IDisplayBoard`.
  - **NO** `WITH_U8G2GL_INPUT` (`PR-382`).
  - **NO** changes to `hardware/`, `src/`, `sample-app/`, `template-app/`, `platformio.ini`, `uidesign/`, or `test/`.
- **Newlib-nano Printf Safety:** Use `%lu` with `unsigned long` casts or `%u` — NEVER `%zu`, `%lld`, `%j*`, `%t*`, or `PRI*64` (`scripts/check_newlib_printf.py`).
- **Native Testability:** Guard hardware-only includes (`PngWriter.h`, `DisplayServiceHelper.h`, `portal_assets/*`, `SPI.h`, `freertos/*`) with `#ifndef UNIT_TEST` (matching `modules/LVGLDisplay/LVGLDisplay.hpp`) so the **real** `U8G2GLDisplay.cpp` compiles and runs in `WO-380.4`'s `env:native` suite against real `cblabs-org/u8g2gl#f1882b87`!
- First inspect `uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp` (from `WO-380.2`) so every `ui_screen_*` and `ui_set_*()` symbol matches verbatim.
- Also read `modules/LVGLDisplay/LVGLDisplay.hpp`, `modules/U8G2Display/U8G2Display.cpp` (for schema v3 & REST/MCP parity), `include/interfaces/IDisplayModule.hpp`, `include/interfaces/IOtaMaintenanceModule.hpp`, and `modules/WifiManager/WifiManager.hpp` (verify exact `copyHostname()` / `copySSID()` signatures!).

## 3. Line-Item Instructions

1. **`modules/U8G2GLDisplay/library.json`:**
   - `"name": "U8G2GLDisplay"`, `"version": "0.1.0"`, `"license": "Apache-2.0"`, `"frameworks": "*"`, `"platforms": "*"`.
   - Canonical array `"dependencies"`: `[{"name": "ArduinoJson", "owner": "bblanchon", "version": "^7.4.3"}, {"name": "U8g2", "owner": "olikraus", "version": "^2.36.18"}, {"name": "u8g2gl", "version": "https://github.com/cblabs-org/u8g2gl.git#f1882b87"}]`. (Do NOT list `"U8G2Display"` or unregistered `"U8G2GLUI"` while `uidesign/ssd1322-256x64` is not yet in `lib_extra_dirs`.)
   - `build.flags`: `["-I.", "-I../../include", "-I../../uidesign/ssd1322-256x64/u8g2gl/generated"]` (with a short note that `PR-381` replaces this include path with `"U8G2GLUI"` once `uidesign/ssd1322-256x64` enters `lib_extra_dirs`).
2. **`modules/U8G2GLDisplay/IU8G2GLScreen.hpp`:**
   - Pure abstract screen interface: `screen()` (`u8g2gl_screen*`), `isExpired()`, `canAdvance()` (default `true`), `getScreenName()`, `onActivate()`, `onDeactivate()`, `tick(uint32_t currentMillis)`.
   - Also provide lightweight `U8G2GLScreenAdapter` wrapping `(u8g2gl_screen* scr, const char* name)` with `isExpired() == false`.
3. **`modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp` / `.cpp`:**
   - Standalone carousel engine mirroring `CarouselEngine` over `IU8G2GLScreen*` (`add`, `remove`, `clear`, `contains`, `screenCount`, `getScreen`, `currentScreen`, `activeIndex`, `show`, `nextScreen`, `previousScreen`, `suspend`, `resume`, `isSuspended`, `setInterval`, `getInterval`, `setMaxHoldMs`, `getMaxHoldMs`, `tick`).
   - Evicts expired screens every tick even while `canAdvance()` defers rotation; bounded max hold defaults to `30000 ms` beyond interval (`8000 ms` default).
4. **`modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp` / `.cpp`:**
   - Standalone 3-state inactivity manager (`Active -> Dimmed -> Blanked`) using `enum class U8G2GLScreensaverPolicy : uint8_t { DimOnly, FullSleep }`.
   - Defaults: `enabled = true`, `dimTimeoutMs = 150000`, `blankTimeoutMs = 300000`, `dimLevel = 1`, `clockFontSize = 2` (clamped `[1, 3]`).
   - Safe unsigned `millis()` wraparound arithmetic.
   - `tick(uint32_t currentMs, U8G2& display, uint8_t activeBrightness)`: dims via `setContrast(_dimLevel)`, blanks via `setPowerSave(1)`, wakes via `setPowerSave(0)` + `setContrast(activeBrightness)`.
   - Manages bouncing clock coordinates (`sys_clock_x`, `sys_clock_y`, `sys_clock_time`, `sys_clock_size`) on ~100 ms interval while dimmed:
     - **CRITICAL timezone fix:** `u8g2gl_clock` computes `day_seconds = epoch_seconds_ % 86400` with zero timezone/DST conversion! So derive local seconds-since-midnight from `localtime_r(&now, &ti)` (`static_cast<uint32_t>(ti.tm_hour * 3600 + ti.tm_min * 60 + ti.tm_sec)`) when `now >= 100000` and `localtime_r()` succeeds; otherwise pass `U8G2GL_TIME_UNKNOWN` (`--:--`).
     - Clamp bouncing `sys_clock_x` / `sys_clock_y` to `[0, displayW - clockW]` / `[0, displayH - clockH]` using the active `clockFontSize` widget box matching `screen_sys_screensaver.xml` (defaulting to `36x12`, `48x14`, `56x16` — verify against `WO-380.2`'s `## Completion Report` / `screen_sys_screensaver.xml`!).
     - Only call `ui_set_sys_clock_x()`/`y()` when position actually changes so idle frames stay clean.
   - Exposes `forceTimeout()`, `resetActivity()`, `isActive()`, `isDimmed()`, `isBlanked()`, `setClockFontSize()`, `getClockFontSize()`.
5. **`modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.hpp` / `.cpp`:**
   - Minimal direct-U8G2 fallback screen mirroring `modules/LVGLDisplay/screens/FaultScreen`.
   - Shown **ONLY** if `!ui_display_matches(_u8g2)`.
   - Stores `_active`, `_title[48]`, `_detail[128]`; `render(U8G2& display)` clears buffer, draws centered title + detail (guarding null font pointers safely on `UNIT_TEST`!), and calls `sendBuffer()`.
6. **`modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp` / `.cpp`:**
   - Salvage `DiagnosticsInputs`, `DiagnosticsLines`, `readDiagnosticsInputs(WifiManager*)`, `formatDiagnostics(const DiagnosticsInputs&, DiagnosticsLines&)` from `/Users/mcneillm/Documents/Projects/esp32-app-foundation-u8g2gl/modules/U8G2GLDisplay/boards/DiagnosticsScreenBoard.*`.
   - **CRITICAL:** Update `readDiagnosticsInputs()` to use `WifiManager::copyHostname(buf, sizeof(buf))` and `WifiManager::copySSID(buf, sizeof(buf))` (the current thread-safe API in `modules/WifiManager/WifiManager.hpp`!).
   - Keep `formatDiagnostics()` pure and byte-for-byte identical to legacy (UTF-8 middle dot `"\xC2\xB7"`, Newlib-nano safe `%lu`).
   - `DiagnosticsScreen` inherits `IU8G2GLScreen`, binds `ui_screen_diagnostics` (`"APP: Diagnostics"`), refreshes every `1000 ms` in `tick()`.
7. **`modules/U8G2GLDisplay/screens/SystemScreens.hpp` / `.cpp`:**
   - Thin subject-feeding `IU8G2GLScreen` controllers (zero custom drawing!) for the other 7 contracted XML screens:
     - `BootScreenController` (`ui_screen_sys_boot`, `"SYS: Boot"`): `activate(version, appTitle)`, `setStatus(msg, progress)` (auto-transitions splash -> loading via `sys_boot_loading` after `splashDurationMs`), `setComplete()`, `isExpired()`.
     - `ConfiguringScreenController` (`ui_screen_sys_configuring`, `"SYS: Configuring"`): caches up to 12 `PreconditionSnapshot` items, Startup-only progress percentage, formats up to 3 rows (or 2 + `"+%u more"`) with cause prefixes (`*`, `~`/`>`, `!`, `-`, `?`, `>`), `setActionableGateName()`, `setConnectionInfo()`, `updatePrecondition()`, `dismiss()`.
     - `WiFiWizardScreenController` (`ui_screen_sys_wifi_wizard`, `"SYS: WiFi Wizard"`): `configure(ssid, ip)`.
     - `OtaProgressScreenController` (`ui_screen_sys_ota`, `"SYS: OTA Progress"`): `setProgress(progress, status)`, `setComplete(success)` (auto-expires on success; persists `kFailureTimeoutMs = 10000` on failure), `reset()`.
     - `ErrorScreenController` (`ui_screen_sys_error`, `"SYS: Error"`): `showError(title, message, code, fatal)`, `dismiss()`, `isFatal()`.
     - `GateHelperScreenController` (`ui_screen_sys_gate_helper`, `"SYS: Gate Helper"`): `configure(gateName, helpText, deviceIP)`.
     - `ScreensaverScreenController` (`ui_screen_sys_screensaver`, `"SYS: Screensaver"`): `activate()`, `deactivate()`, `isExpired()`.
8. **`modules/U8G2GLDisplay/U8G2GLDisplay.hpp` / `.cpp`:**
   - Class `U8G2GLDisplayModule : public ITickable, public IConfigurable, public IWebContributor, public IMCPContributor, public IDisplayModule, public IOtaMaintenanceModule`.
   - `U8G2GLDisplayEvents` namespace with `"display.sleep"`, `"display.wake"`, `"display.board.changed"`, `"display.message"`.
   - Guard `DisplayMessagePayload` with `#ifndef DISPLAY_MESSAGE_PAYLOAD_DEFINED` and `DisplayBoardChangedPayload` with `#ifndef DISPLAY_BOARD_CHANGED_PAYLOAD_DEFINED`.
   - Define standalone `struct U8G2GLBootLogo { uint16_t width; uint16_t height; const uint8_t* bits; };` (do NOT include `U8G2Display/U8G2BootLogo.h`).
   - Default `U8G2_DISPLAY_TYPE` -> `U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI` (if undefined); construct `_u8g2` with `PIN_DISPLAY_CS`, `PIN_DISPLAY_DC`, `PIN_DISPLAY_RST` (`U8X8_PIN_NONE` if invalid) when defined & valid, else `U8G2_DISPLAY_TYPE _u8g2{U8G2_R0}`.
   - Default `U8G2GL_TICK_BUDGET_MS` = `66`; `getTickName()` = `"U8G2GLDisplay"`.
   - Support optional `const BootBranding*`, `const U8G2GLBootLogo*` (optional metadata/override), and optional `u8g2gl_tick_cb_t` (injectable clock hook for deterministic unit tests).
   - **`_displayWidth` / `_displayHeight` refresh:** initialize from `_u8g2.getDisplayWidth()` / `getDisplayHeight()`, AND refresh them **inside `bootstrapHardware()` and `begin()` after `_u8g2.begin()`** (making them mutable `uint16_t`, not `const`) so unit tests can re-run `u8g2_Setup_ssd1322_nhd_256x64_f` on `getU8g2()` before `bootstrapHardware()` and observe consistent 256×64 geometry and 2048-byte snapshot size!
   - **Complete `IDisplayModule` / `IBootReporter` contracts:**
     - `reportStatus(msg, progress)`: activates `_bootScreen` as modal if not already visible, updates status/progress (`_bootScreen.setStatus()`), renders immediately in `_bootstrapMode` (or lets `tick()` render in normal mode), resets activity.
     - `reportError(msg)`: routes to `_errorScreen.showError("ERROR", msg, "", true)` as modal (NOT `U8G2GLFaultScreen`, which is strictly reserved for `!ui_display_matches(_u8g2)`!), renders immediately in `_bootstrapMode`, resets activity.
     - `clearStatus()`: marks `_bootScreen.setComplete()`, clears modal if `_bootScreen` is active.
     - `setAppTitle(const char* title)`: caches `_appTitle` and publishes `ui_set_sys_app_title()` if `_uiInitialized`.
     - `showSystemState(const SystemDisplayParams& params)`: handles `DisplayState::Normal` (clear modal/base override), `DisplayState::Error` (fatal `_errorScreen` modal), `DisplayState::Configuring` (update `_configuringScreen` gate/connection info and show as base), and unknown state (non-fatal `_errorScreen` modal), then `resetActivity()`.
   - **`bootstrapHardware()` / `beginEarly()`:**
     - Explicit `SPI.begin(PIN_DISPLAY_SCK, PIN_DISPLAY_MISO, PIN_DISPLAY_MOSI, -1)` (guarded `#ifndef UNIT_TEST` and `#if defined(PIN_DISPLAY_SCK) && defined(PIN_DISPLAY_MOSI)`).
     - `_u8g2.begin()`, `setDrawColor(1)`, `setFontMode(1)`, `setFontRefHeightAll()`, `setFontPosTop()`, `setContrast(0)`, `setFlipMode(_flipScreen ? 1 : 0)`.
     - Register tick cb (`u8g2gl_set_tick_cb`) and call `ui_init()` once (`_uiInitialized`).
     - Check `if (!ui_display_matches(_u8g2))`: format `"Panel mismatch: exp %ux%u got %ux%u"` (using `%u`!), trigger `_faultScreen.setFault("DISPLAY MISMATCH", detail)`, render `_faultScreen.render(_u8g2)`, `_faultMode = true`, update `_frameSnapshot`, and return! Do NOT trigger `_faultScreen` when `ui_display_matches(_u8g2)` returns `true`.
     - Otherwise activate `_bootScreen`, render via `ui_handler(_u8g2)`, update `_frameSnapshot`, run smooth fade-in (skipped under `UNIT_TEST`), set `_bootstrapMode = true`.
   - **`begin(EventBus* eventBus)`:** subscribe to `OTA_PROGRESS` (`#ifdef WITH_OTA`), `DISPLAY_MESSAGE`, `APP_CONFIGURING`, `APP_RUNNING`, `PRECONDITION_HEALTH`, `DATA_SOURCE_HEALTH` using **deferred atomics + mutex/vector** (matching `LVGLDisplay`), exit `_bootstrapMode`, `resetActivity()`.
   - **`tick(uint32_t now)`:**
     - Drain all deferred EventBus updates safely on main loop (`_onAppConfiguring` 3-tier dispatch: WiFi wizard for `PreconditionNames::WIFI_STATION`, else generic helper; `app.running` clears modal/base & resumes carousel).
     - If `_faultMode`: keep fault screen rendered (no U8G2GL screen calls), return.
     - Tick `_screensaver`; publish `DISPLAY_SLEEP` / `DISPLAY_WAKE` on blank transitions; return early when blanked.
     - Auto-clear expired modals; tick `_carousel`; resolve visible screen (`Modal -> Base -> Screensaver -> Carousel`); call `visible->tick(now)`.
     - Switch `u8g2gl_set_active_screen(target)` on change and publish `DISPLAY_BOARD_CHANGED` with `DisplayBoardChangedPayload` (or nullptr-safe).
     - Rate-cap `ui_handler(_u8g2)` by `_targetFrameIntervalMs` (`1000UL / _targetFps`, default 30 FPS -> 33 ms). When active screen is clean and no pending render due, avoid redundant SPI flush (and `ui_handler` itself skips `clearBuffer`/`render`/`sendBuffer` when `!dirty`).
     - Update `_frameSnapshot` under `_frameSnapshotMutex` whenever framebuffer bytes change (2 KB `memcmp` -> `memcpy` only on change), keeping snapshot coherent & tear-free!
     - Yield `vTaskDelay(1)` after render (under `#ifndef UNIT_TEST`).
   - **Tear-free `capturePNG(Print& sink)`:**
     - Lock `_frameSnapshotMutex`, check non-empty, copy `_frameSnapshot` (2048 bytes on 256×64) into a local buffer, unlock immediately.
     - Under `#ifndef UNIT_TEST`, call `PngWriter::writeGrayscale1bppFromTiles(sink, _displayWidth, _displayHeight, localCopy.data())`. Under `UNIT_TEST`, return `false` (expose `getFrameSnapshotSize()` & `copyFrameSnapshot(uint8_t*, size_t)` for host verification!).
     - `captureStoredPNG()` returns `false`.
   - **`IConfigurable` namespace `"display"` schema v3:**
     - Keys: `brightness` (`255`), `flip` (`false`), `screensaverEnabled` (`true`), `dimTimeout` (`150000`), `blankTimeout` (`300000`), `rotationInterval` (`8000`), `targetFps` (`30`, clamped `1..60`, `0 -> 30`), `clockFontSize` (`2`, clamped `1..3`).
     - Legacy `sleepTimeout` migration fallback: when `dimTimeout` is null and `sleepTimeout` is non-null -> `dimTimeout = sleepTimeout / 2`, `blankTimeout = sleepTimeout`.
     - Store `_targetFps` directly so `serializeConfig()` returns the exact configured FPS without rounding drift.
   - **`IWebContributor`:**
     - `getApiPrefix()` -> `"/api/display"`; `getTabIcon()` -> Feather monitor SVG geometry.
     - `registerTabs(ITabRegistry&)`: register `"Display"` (50, icon, `"/display.js"`), `"Settings"` (10), `"Screenshot"` (20). **NO** `"Carousel"` tab in `PR-380`!
     - `registerRoutes(PsychicHttpServer&)`: under `#ifndef UNIT_TEST`, serve `/display.js`, `/screenshot.js`, `/screenshot.html` (NO `/carousel.js`!), wire `_serviceHelper` brightness & screenshot routes (with OTA predicate under `#ifdef WITH_OTA`), and `/api/display/status`, `/api/display/flip`, `/api/display/sleep`, `/api/display/boards`, `/api/display/interval`, `/api/display/clockFontSize`, `/api/display/show`.
   - **`IMCPContributor`:**
     - `_serviceHelper.registerCaptureTool(registry)` under `#ifndef UNIT_TEST`.
     - `display_status` (read-safe) and `display_control` (mutating) with full parity (`action`, `brightness`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `flip`, `clockFontSize`, `rotationInterval`).
   - Also expose public accessors for testing & future `PR-381`/`PR-382`: `isFaultMode()`, `getFaultScreen()`, `getCarousel()`, `getScreensaver()`, `getDiagnostics()`, `getBootScreen()`, `getFrameSnapshotSize()`, `copyFrameSnapshot()`, `setTickCallback()`, `getTickCallback()`, and **non-const `U8G2& getU8g2()`** (plus `const U8G2& getU8g2() const`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `pa_wo_verify(wo_id="WO-380.3", path="/Users/mcneillm/Documents/Projects/esp32-app-foundation")`.
- Record receipt ID, commit SHA, modified files, and verification output in `## Completion Report`.
- Report any `WifiManager` or `DisplayServiceHelper` signature mismatch cleanly via `ESCALATED_TO_PA` instead of editing forbidden files.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (all files under `modules/U8G2GLDisplay/` implemented, verified, and left cleanly in place).
- **Files created (all under `allowed_files: modules/U8G2GLDisplay/`, zero `web/` dir):**
  - `modules/U8G2GLDisplay/library.json` (canonical array `dependencies`: `ArduinoJson ^7.4.3`, `U8g2 ^2.36.18`, `u8g2gl#f1882b87`; `build.flags` includes `../../uidesign/ssd1322-256x64/u8g2gl/generated` pending `PR-381` `U8G2GLUI` transition)
  - `modules/U8G2GLDisplay/IU8G2GLScreen.hpp` (`IU8G2GLScreen` pure abstract interface + `U8G2GLScreenAdapter`)
  - `modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp` / `.cpp` (standalone pool engine over `IU8G2GLScreen*`; evicts expired screens every tick including while `canAdvance()` holds; defaults `interval=8000 ms`, `maxHold=30000 ms`)
  - `modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp` / `.cpp` (`Active -> Dimmed -> Blanked` with `U8G2GLScreensaverPolicy::{DimOnly, FullSleep}`; defaults `dim=150000 ms`, `blank=300000 ms`, `dimLevel=1`, `clockFontSize=2`; TZ-safe `computeLocalDaySeconds()` via `localtime_r()`, `U8G2GL_TIME_UNKNOWN` when `epoch < 100000` or `localtime_r()` fails; clock boxes `36x12` / `48x14` / `56x16` matching `screen_sys_screensaver.xml`; position published only on change)
  - `modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.hpp` / `.cpp` (minimal direct-U8G2 fallback shown strictly when `!ui_display_matches(_u8g2)`)
  - `modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp` / `.cpp` (salvaged `formatDiagnostics()` byte-for-byte with UTF-8 `"\xC2\xB7"` and `%lu`; `readDiagnosticsInputs()` and `configure()` updated to thread-safe `WifiManager::copySSID()` / `WifiManager::copyHostname()`, zero `getHostname()`/`getSSID()` calls; 1000 ms refresh)
  - `modules/U8G2GLDisplay/screens/SystemScreens.hpp` / `.cpp` (thin subject-feeding controllers for `sys_boot`, `sys_configuring`, `sys_wifi_wizard`, `sys_ota` with `kFailureTimeoutMs = 10000`, `sys_error` with fatal resistance to expiry, `sys_gate_helper`, `sys_screensaver`)
  - `modules/U8G2GLDisplay/U8G2GLDisplay.hpp` / `.cpp` (inherits `ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, `IOtaMaintenanceModule`; schema v3 `"display"` with legacy `sleepTimeout` migration and exact `_targetFps` round-trip; mutable `_displayWidth`/`_displayHeight` refreshed after `_u8g2.begin()` in `bootstrapHardware()` and `begin()`; tear-free `_frameSnapshot` tile buffer updated via `memcmp`->`memcpy` under `_frameSnapshotMutex` and unlocked copy in `capturePNG()`; deferred EventBus dispatch with mutex-protected payloads; `reportError()` routes to `ErrorScreenController`, never `U8G2GLFaultScreen`; `registerTabs()` registers `Display`, `Settings`, `Screenshot` only; `registerRoutes()` omits `/carousel.js`; `registerMCPTools()` registers `display_status`, `display_control` with full parity, and `capture_display` under `#ifndef UNIT_TEST`; hardware-only headers guarded by `#ifndef UNIT_TEST`; `getU8g2()`, `getFrameSnapshotSize()`, `copyFrameSnapshot()`, `setTickCallback()`/`getTickCallback()` exposed)
- **Verification Results:**
  - Exact `verification_command`: **EXIT 0** (`check_newlib_printf: OK (0 violations)`, `WO-380.3 verification_command: OK`)
  - Host syntax checks (`clang++ -std=c++17 -fsyntax-only -Wall -Wextra` against real `/Users/mcneillm/Documents/Projects/U8G2GL/src`, `uidesign/ssd1322-256x64/u8g2gl/generated`, `.pio/libdeps/native/U8g2/src`, `.pio/libdeps/native/ArduinoJson/src`, and `test/stubs/platform`): **EXIT 0** for all 7 `.cpp` files, including `U8G2GLDisplay.cpp` both with `-DWITH_OTA` and without `-DWITH_OTA` (0 errors, 0 warnings in `modules/U8G2GLDisplay/`).
  - `/Users/mcneillm/.local/bin/pa wo verify WO-380.3 --path /Users/mcneillm/Documents/Projects/esp32-app-foundation`: **EXIT 1** — blocked solely by pre-existing dirty/untracked files under `.agents/plugins/principal-architect-workspace/` (none touched or staged by this worker).
- **Receipt / Commit:** Not stamped due to pre-existing dirty PA workspace blocking `pa wo verify`; verified files left cleanly in place on branch `pr-380-u8g2gl-module-and-system-ui/wo3-u8g2gl-display-module`.
- **Notes for `WO-380.4`:**
  - On `env:native`, `U8G2GLDisplay.hpp` expects `NativeU8G2DisplayType.h` (or `-DU8G2_DISPLAY_TYPE=...`) before inclusion, and `U8G2GLDisplay.cpp` compiles cleanly both with and without `-DWITH_OTA`.
  - `_displayWidth`/`_displayHeight` refresh inside `bootstrapHardware()` and `begin()`, so re-running `u8g2_Setup_ssd1322_nhd_256x64_f` on `display.getU8g2().getU8g2()` before `bootstrapHardware()` produces `256x64` geometry and a `2048`-byte `_frameSnapshot`.
  - Note for `PR-381`: replace `-I../../uidesign/ssd1322-256x64/u8g2gl/generated` in `modules/U8G2GLDisplay/library.json` with a `"U8G2GLUI"` dependency once `uidesign/ssd1322-256x64` enters `lib_extra_dirs`, and migrate `web/carousel.js` + `/carousel.js` route + `"Carousel"` sub-tab.
