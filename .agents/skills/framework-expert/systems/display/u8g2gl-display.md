# U8G2GL Display Module

The [`U8G2GLDisplayModule`](../../../../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp) provides monochrome dot-matrix OLED rendering powered by declarative U8G2GL XML screens (`schema="1.0"`), reactive subjects, and thin [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers. It replaces the retired `U8G2DisplayModule` (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`) as the peer to [`LVGLDisplayModule`](../../../../../modules/LVGLDisplay/LVGLDisplay.hpp).

## Upstream Pin & Build Flags

- **Upstream pin:** `https://github.com/cblabs-org/u8g2gl.git#runtime-v1.0.0` (commit `14ff4783550cde2896765ec4ca790375998e6212`)
  - Runtime `1.0.0` (`u8g2gl_set_binding_pool()` owned by generated code; no SCons `AddBuildMiddleware` or forced header injection).
  - CLI `1.1.1` (targets runtime `1.0.0`, schema `1.0`), `olikraus/U8g2 ^2.36.18`, MIT license.
- **Required build flag:** `-D WITH_DISPLAY_U8G2GL`
  - Enabling retired `-D WITH_DISPLAY_U8G2` triggers a compile-time `#error` in [`hardware/_common/board_contract.h`](../../../../../hardware/_common/board_contract.h).
  - Mutually exclusive with `-D WITH_DISPLAY_LVGL` (compile-time `#error`).
- **Opt-in input flag:** `-D WITH_U8G2GL_INPUT`
  - Guards deferred `ButtonModule` / `EncoderModule` EventBus forwarding into `u8g2gl_dispatch()` with **zero flash/RAM penalty** when undefined (note: generated `ui_dispatch()` wraps `u8g2gl_dispatch()` when a UI defines focus rings or `<event_cb>` handlers).
- **Mandatory board pins:** `PIN_DISPLAY_CS`, `PIN_DISPLAY_DC`, `PIN_DISPLAY_SCK`, `PIN_DISPLAY_MISO`, `PIN_DISPLAY_MOSI`, `PIN_DISPLAY_RST` (`PIN_UNASSIGNED` if unwired), and `U8G2_DISPLAY_TYPE`.
- **Portal asset uniqueness:** Every file in `modules/*/web/*` must have a unique basename (`scripts/portalBuilder.py` exits on duplicate basenames).

## Implemented Interfaces (6)

`U8G2GLDisplayModule` implements six framework interfaces:

- **[`ITickable`](../../../../../include/interfaces/ITickable.hpp)**: Dirty-gated `ui_handler()` rendering, carousel rotation, screensaver ticking, and deferred EventBus drain (`getTickBudgetMs() == 66`, `getTickName() == "U8G2GLDisplay"`).
- **[`IConfigurable`](../../../../../include/interfaces/IConfigurable.hpp)**: `"display"` namespace, **schema v3** (`/mod/display.json`).
- **[`IWebContributor`](../../../../../include/interfaces/IWebContributor.hpp)**: Serves `/display.js`, `/carousel.js`, `/screenshot.js`, `/screenshot.html` and REST endpoints under `/api/display/{status,flip,sleep,boards,interval,clockFontSize,show}`, plus the Display portal tab.
- **[`IMCPContributor`](../../../../../include/interfaces/IMCPContributor.hpp)**: Registers `display_status`, `display_control`, and `capture_display` (via `DisplayServiceHelper`).
- **[`IDisplayModule`](../../../../../include/interfaces/IDisplayModule.hpp)** (includes `IBootReporter`): `beginEarly()`, `getDisplayWidth()`, `getDisplayHeight()`, `setBrightness()`, `getBrightness()`, `resetActivity()`, `isDimmed()`, `isSleeping()`, `capturePNG()`, `captureStoredPNG()`, `showSystemState()`, `reportStatus()`, `reportError()`, `clearStatus()`, and `setAppTitle()`.
- **[`IOtaMaintenanceModule`](../../../../../include/interfaces/IOtaMaintenanceModule.hpp)**: Supports OTA maintenance boot display handoff.

## `U8G2GLUI` Workflow & Code Generation

UI projects live under `uidesign/<target>/u8g2gl/` (e.g. [`uidesign/ssd1322-256x64/u8g2gl/`](../../../../../uidesign/ssd1322-256x64/u8g2gl/u8g2gl.xml)) and export a PlatformIO library named **`U8G2GLUI`** via `library.json` (`srcDir`/`includeDir`: `generated`).

- Consume the project via `lib_extra_dirs` in `platformio.ini` (and pin `u8g2gl` in `lib_deps`).
- Generated sources under `generated/` are committed so builds succeed with no Node.js / CLI checkout.
- Regenerate or drift-check deterministically via [`scripts/u8g2gl_generate.py`](../../../../../scripts/u8g2gl_generate.py):

```bash
# Regenerate both root and sample-app UI projects (uses U8G2GL_CLI or `u8g2gl` on PATH)
python3 scripts/u8g2gl_generate.py --all

# Verify committed generated/ matches XML (no edits)
python3 scripts/u8g2gl_generate.py --all --check
```

`U8G2GL_CLI` accepts either a native `u8g2gl` executable or a `cli.js` path (run via `node`) and overrides the optional `custom_u8g2gl_cli` option in `platformio.ini`. Manual CLI runs fall back to `u8g2gl` on `PATH`; the opt-in SCons hook leaves committed `generated/` untouched when unconfigured, and fails loudly if a configured path does not exist.

## Contracted System & Diagnostics Screens (8)

Every `U8G2GLUI` library targeting `U8G2GLDisplayModule` must define these 8 XML screens (`schema="1.0"`) backed by thin, zero-draw controllers in [`modules/U8G2GLDisplay/screens/`](../../../../../modules/U8G2GLDisplay/screens/SystemScreens.hpp):

| XML File | Generated Screen | Controller | Purpose |
|---|---|---|---|
| `screen_sys_boot.xml` | `ui_screen_sys_boot` | `BootScreenController` | Boot splash, app title, version, progress |
| `screen_sys_configuring.xml` | `ui_screen_sys_configuring` | `ConfiguringScreenController` | Precondition rows and startup progress bar |
| `screen_sys_wifi_wizard.xml` | `ui_screen_sys_wifi_wizard` | `WiFiWizardScreenController` | SoftAP SSID and portal URL prompt |
| `screen_sys_ota.xml` | `ui_screen_sys_ota` | `OtaProgressScreenController` | OTA progress bar and status (10 s failure hold) |
| `screen_sys_error.xml` | `ui_screen_sys_error` | `ErrorScreenController` | Error title, detail message, and code |
| `screen_sys_gate_helper.xml` | `ui_screen_sys_gate_helper` | `GateHelperScreenController` | Actionable precondition help modal |
| `screen_sys_screensaver.xml` | `ui_screen_sys_screensaver` | `ScreensaverScreenController` | Bouncing digital clock |
| `screen_diagnostics.xml` | `ui_screen_diagnostics` | `DiagnosticsScreen` | Hostname, Wi-Fi, uptime, heap telemetry |

### Contracted Subjects (31)

Defined in [`uidesign/ssd1322-256x64/u8g2gl/globals.xml`](../../../../../uidesign/ssd1322-256x64/u8g2gl/globals.xml):

- **Boot (5):** `sys_app_title`, `sys_boot_version`, `sys_boot_status`, `sys_boot_progress`, `sys_boot_loading`
- **Configuring (6):** `sys_cfg_title`, `sys_cfg_row_0`, `sys_cfg_row_1`, `sys_cfg_row_2`, `sys_cfg_progress`, `sys_cfg_footer`
- **Wi-Fi Wizard (3):** `sys_wifi_title`, `sys_wifi_ssid`, `sys_wifi_url`
- **OTA (3):** `sys_ota_title`, `sys_ota_progress`, `sys_ota_status`
- **Error (3):** `sys_error_title`, `sys_error_message`, `sys_error_code`
- **Gate Helper (3):** `sys_gate_title`, `sys_gate_help`, `sys_gate_url`
- **Screensaver (4):** `sys_clock_time`, `sys_clock_x`, `sys_clock_y`, `sys_clock_size`
- **Diagnostics (4):** `diag_hostname`, `diag_wifi`, `diag_uptime`, `diag_heap`

Consumer apps add custom subjects (e.g. `weather_*` in [`sample-app/uidesign/ssd1322-256x64/u8g2gl/`](../../../../../sample-app/uidesign/ssd1322-256x64/u8g2gl/globals.xml)) and pair them with thin [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers (see [`sample-app/src/WeatherScreenController.hpp`](../../../../../sample-app/src/WeatherScreenController.hpp)).

## Fault Fallback (`U8G2GLFaultScreen`)

[`U8G2GLFaultScreen`](../../../../../modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.hpp) is the **sole code-drawn fallback**. During `bootstrapHardware()`, `U8G2GLDisplayModule` checks `ui_display_matches(_u8g2)`. Only on a panel size or rotation mismatch does it enter fault mode and render a centered title and diagnostic detail directly onto `U8G2`.

## Configuration Schema v3 (`/mod/display.json`)

| Key | Type | Default | Notes |
|---|---|---|---|
| `brightness` | `uint8` | `255` | Panel contrast (`0–255`) |
| `flip` | `bool` | `false` | 180° flip via `setFlipMode()` |
| `screensaverEnabled` | `bool` | `true` | Enables inactivity state machine |
| `dimTimeout` | `ulong` | `150000` | Ms before dimming |
| `blankTimeout` | `ulong` | `300000` | Ms before blanking |
| `rotationInterval` | `ulong` | `8000` | Carousel rotation interval (ms) |
| `targetFps` | `uint8` | `30` | Clamped `1–60` (`0` resets to `30`) |
| `clockFontSize` | `uint8` | `2` | Bouncing clock size (`1–3`) |

Legacy configs containing `sleepTimeout` (without `dimTimeout` / `blankTimeout`) auto-migrate to `dimTimeout = sleepTimeout / 2` and `blankTimeout = sleepTimeout`.

## Screensaver & `localtime_r()` Clock Conversion

[`U8G2GLScreensaverController`](../../../../../modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp) drives a 3-state machine (`Active` → `Dimmed` → `Blanked`) with `DimOnly` / `FullSleep` policies and publishes `DISPLAY_SLEEP` (`"display.sleep"`) / `DISPLAY_WAKE` (`"display.wake"`). Because `u8g2gl_clock` computes `epoch_seconds_ % 86400` without timezone/DST rules, `U8G2GLScreensaverController::computeLocalDaySeconds(time_t)` converts epoch seconds via `localtime_r()` before updating `sys_clock_time`.

## Tear-Free Snapshot Capture

After dirty-gated rendering, `U8G2GLDisplayModule::_updateFrameSnapshot()` copies the U8G2 tile buffer under `_frameSnapshotMutex` (**2,048 bytes / 2 KiB** for a 256×64 SSD1322 1bpp panel) only when bytes change. `capturePNG()` encodes from a local copy via `PngWriter::writeGrayscale1bppFromTiles()`, keeping HTTP/MCP captures tear-free and decoupled from `ui_handler()`. `captureStoredPNG()` streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, no 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when `DeepStackExecutor` is unavailable.

## Flash Footprint vs Legacy `U8G2Display`

`PR-383` reclaimed **`-3,080 B` to `-5,128 B`** (**`-3.01 to -5.01 KiB`** binary / `-3.08 to -5.13 KB` decimal) across the 6 rebuilt targets (static `.bss` RAM `+1,088 B` to `+1,112 B`) via three optimizations:

1. **`long_mode="dots"` (zero `scroll_label`):** Switched `sys_error_message` and `sys_gate_help` from `scroll` to `dots`, unlinking `u8g2gl_scroll_label.cpp.o` (`0 B` in `.text`/`.rodata`/`.data`/`.bss`; `0` symbols in `firmware.elf`).
2. **`u8g2_font_helvR08_tr` + ASCII `" | "` separator:** Replaced `u8g2_font_helvR08_tf` (`2,180 B`, now `0 B` / `0` symbols) with `u8g2_font_helvR08_tr` (`1,041 B`, saving `1,139 B`) across UI XMLs and `U8G2GLFaultScreen`, and changed `DiagnosticsScreen` to ASCII `" | "` (preserving `u8g2_font_helvB14_tf` at `3,681 B` in `sample-app` for `°C`).
3. **Zero-heap fixed snapshot/control arrays:** Replaced `std::vector`/`std::string` snapshot and control-queue buffers in `U8G2GLDisplayModule` with bounded `std::array`/`char[32]` buffers (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`; `0` symbols for `std::vector<BoardSnapshot>` / `std::vector<PendingControlCommand>`).

Measured against Dec 20–23 legacy `U8G2Display` baselines, the updated post-`PR-383` delta across the INFO-level rebuilt U8G2GL targets is **`+15,952 B` to `+18,928 B`** (**`+15.6–18.5 KiB`** binary / `+16.0–18.9 KB` decimal):

| Target | `PR-383` Flash (RAM) | % | Delta vs `PR-381` | Delta vs Legacy | `.bin` (`check_firmware_size.py`) / Notes |
|---|---|---|---|---|---|
| `root esp32dev` | `1,385,227 B` (`60,672 B`) | `88.1%` | `-5,128 B` (`-5.01 KiB` / `-5.13 KB`) | `+15,952 B` (`+15.6 KiB` / `+16.0 KB`) | `1,385,632 B` (`88.1%`, `182.8 KiB` free) |
| `root esp32dev_ota` | `1,482,899 B` (`67,608 B`) | `94.3%` | `-3,080 B` (`-3.01 KiB` / `-3.08 KB`) | `+18,928 B` (`+18.5 KiB` / `+18.9 KB`) | `1,483,296 B` (`94.3%`, `87.5 KiB` free; ELF free `89,965 B` = `87.9 KiB` / `90.0 KB`) |
| `root esp32s3nano` | `1,417,139 B` (`62,932 B`) | `33.8%` | `-3,140 B` (`-3.07 KiB` / `-3.14 KB`) | `+17,208 B` (`+16.8 KiB` / `+17.2 KB`) | `1,417,536 B` (`33.8%`, `2,711.7 KiB` free) |
| `sample-app esp32dev` | `1,479,599 B` (`61,060 B`) | `94.1%` | `-3,204 B` (`-3.13 KiB` / `-3.20 KB`) | `+17,136 B` (`+16.7 KiB` / `+17.1 KB`) | `1,480,000 B` (`94.1%`, `90.7 KiB` free) |
| `sample-app esp32dev_all_on` | `1,547,535 B` (`68,988 B`) | `98.4%` | `-3,176 B` (`-3.10 KiB` / `-3.18 KB`) | `-6,184 B` (`-6.04 KiB` / `-6.18 KB`) | `1,547,936 B` (`98.4%`, `24.3 KiB` free; `WARN` ceiling unchanged) |
| `template-app esp32dev` | `1,346,855 B` (`59,164 B`) | `85.6%` | `-3,252 B` (`-3.18 KiB` / `-3.25 KB`) | `+17,816 B` (`+17.4 KiB` / `+17.8 KB`) | `1,347,264 B` (`85.7%`, `220.3 KiB` free) |

Targets not rebuilt in `PR-383` (`PR-381` baseline):

| Target (`PR-381` Baseline) | `PR-381` Flash (RAM) | % | Delta vs Legacy (`PR-381`) | Notes |
|---|---|---|---|---|
| `root esp32dev_ha` | `1,442,631 B` (`59,952 B`) | `91.7%` | — | `PR-381` baseline (not rebuilt in `PR-383`) |
| `root esp32s3nano_ble_ota` | `1,839,451 B` (`72,324 B`) | `43.9%` | `+21,484 B` (`+21.0 KiB` / `+21.5 KB`) | `PR-381` baseline; BLE + OTA |
| `sample-app esp32s3nano_ble` | `1,826,127 B` (`65,988 B`) | `43.5%` | `+22,280 B` (`+21.8 KiB` / `+22.3 KB`) | `PR-381` baseline; BLE + weather UI |
| `crowpanel-128-rotary` | `1,947,775 B` (`66,068 B`) | `46.4%` | `+32 B` | `PR-381` baseline; LVGL unaffected |
| `tmp/pathb-smoke esp32dev` | `1,350,107 B` (`58,052 B`) | `85.8%` | — | `PR-381` baseline; matches `template-app esp32dev` |

## Related References

- [`overview.md`](overview.md) — Display subsystem overview
- [`carousel.md`](carousel.md) — `U8G2GLCarouselEngine`
- [`screensaver.md`](screensaver.md) — `U8G2GLScreensaverController`
- [`custom-boards.md`](custom-boards.md) — Authoring `IU8G2GLScreen` controllers and XML screens
- [`../../interfaces/display-module.md`](../../interfaces/display-module.md) — `IDisplayModule` contract
- [`../../interfaces/display-board.md`](../../interfaces/display-board.md) — Retirement notice for legacy `IDisplayBoard`
