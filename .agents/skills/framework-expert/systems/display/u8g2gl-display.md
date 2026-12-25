# U8G2GL Display Module

The [`U8G2GLDisplayModule`](../../../../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp) provides monochrome dot-matrix OLED rendering powered by declarative U8G2GL XML screens (`schema="0.7"`), reactive subjects, and thin [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers. It replaces the retired `U8G2DisplayModule` (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`) as the peer to [`LVGLDisplayModule`](../../../../../modules/LVGLDisplay/LVGLDisplay.hpp).

## Upstream Pin & Build Flags

- **Upstream pin:** `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`
  - Runtime `0.29.8` (`u8g2gl_set_binding_pool()` owned by generated code; no SCons `AddBuildMiddleware` or forced header injection).
  - CLI `0.47.12`, XML schema `0.7`, `olikraus/U8g2 ^2.36.18`, MIT license.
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
# Regenerate using an explicit CLI checkout
U8G2GL_CLI=/path/to/cli.js python3 scripts/u8g2gl_generate.py

# Verify committed generated/ matches XML (no edits)
U8G2GL_CLI=/path/to/cli.js python3 scripts/u8g2gl_generate.py --check
```

`U8G2GL_CLI` overrides the optional `custom_u8g2gl_cli` option in `platformio.ini`. If neither is set, builds use the committed `generated/` output; if a configured path does not exist, the script fails loudly.

## Contracted System & Diagnostics Screens (8)

Every `U8G2GLUI` library targeting `U8G2GLDisplayModule` must define these 8 XML screens (`schema="0.7"`) backed by thin, zero-draw controllers in [`modules/U8G2GLDisplay/screens/`](../../../../../modules/U8G2GLDisplay/screens/SystemScreens.hpp):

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

After dirty-gated rendering, `U8G2GLDisplayModule::_updateFrameSnapshot()` copies the U8G2 tile buffer under `_frameSnapshotMutex` (**2,048 bytes / 2 KB** for a 256×64 SSD1322 1bpp panel) only when bytes change. `capturePNG()` encodes from a local copy via `PngWriter::writeGrayscale1bppFromTiles()`, keeping HTTP/MCP captures tear-free and decoupled from `ui_handler()`. `captureStoredPNG()` intentionally returns `false` because the DeepStackExecutor OOM path runs on the 8 KiB `httpd` stack where copying 2 KiB plus PNG encoding risks stack/heap exhaustion.

## Flash Footprint vs Legacy `U8G2Display`

Measured against Dec 20–23 legacy `U8G2Display` baselines (`PR-381`): **`+19.9–21.8 KiB`** (`+20.3–22.3 KB` decimal) across built U8G2GL targets:

| Target | Flash Used | % | Delta vs Legacy | Notes |
|---|---|---|---|---|
| `root esp32dev` | `1,390,355 B` | `88.4%` | `+21,080 B` | Primary 4 MB reference |
| `root esp32dev_ota` | `1,485,979 B` | `94.5%` | `+22,008 B` | `86,885 B` (`84.8 KiB`) free |
| `root esp32s3nano` | `1,420,279 B` | `33.9%` | `+20,348 B` | 8 MB+ flash |
| `root esp32s3nano_ble_ota` | `1,839,451 B` | `43.9%` | `+21,484 B` | BLE + OTA |
| `sample-app esp32dev` | `1,482,803 B` | `94.3%` | `+20,340 B` | Declarative weather UI |
| `sample-app esp32dev_all_on` | `1,550,711 B` | `98.6%` | — | Uses `WARN` log ceiling (`INFO` overflowed at `100.8%`) |
| `sample-app esp32s3nano_ble` | `1,826,127 B` | `43.5%` | `+22,280 B` | BLE + weather UI |
| `template-app esp32dev` | `1,350,107 B` | `85.8%` | `+21,068 B` | Minimal starter |
| `crowpanel-128-rotary` | `1,947,775 B` | `46.4%` | `+32 B` | LVGL unaffected |

## Related References

- [`overview.md`](overview.md) — Display subsystem overview
- [`carousel.md`](carousel.md) — `U8G2GLCarouselEngine`
- [`screensaver.md`](screensaver.md) — `U8G2GLScreensaverController`
- [`custom-boards.md`](custom-boards.md) — Authoring `IU8G2GLScreen` controllers and XML screens
- [`../../interfaces/display-module.md`](../../interfaces/display-module.md) — `IDisplayModule` contract
- [`../../interfaces/display-board.md`](../../interfaces/display-board.md) — Retirement notice for legacy `IDisplayBoard`
