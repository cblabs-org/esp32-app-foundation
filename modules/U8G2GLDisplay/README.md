<!--
  ESP32 App Foundation (c) 2026 CB Labs
  SPDX-License-Identifier: Apache-2.0

  Module: modules/U8G2GLDisplay/README.md
  Description: Developer guide and API reference for the standalone U8G2GL declarative display module.
-->

# U8G2GL Display Module (`U8G2GLDisplayModule`)

The `U8G2GLDisplayModule` provides declarative, XML-authored monochrome OLED/LCD display integration for the ESP32 App Foundation framework using the pinned [u8g2gl](https://github.com/cblabs-org/u8g2gl) runtime over U8g2. It operates as an optional Ring-2 service module and acts as a peer to [`LVGLDisplayModule`](../LVGLDisplay/README.md).

This module replaces the retired legacy `U8G2DisplayModule` (`modules/U8G2Display/`), `IDisplayBoard`, `IU8G2SystemScreens`, and `WITH_DISPLAY_U8G2` flag. All screens, layouts, fonts, images, and reactive data bindings are generated from XML into a consumer-supplied `U8G2GLUI` PlatformIO library, eliminating imperative U8g2 drawing callbacks in application code.

---

## Key Features

- **Declarative U8G2GL Runtime**: Pins `u8g2gl` at `#runtime-v1.0.0` (commit `14ff4783550cde2896765ec4ca790375998e6212`, runtime `1.0.0`, CLI `1.1.1`, schema `1.0`, `olikraus/U8g2 ^2.36.18`, MIT license) with dirty-gated, deadline-scheduled `ui_handler()` rendering.
- **6 Framework Interfaces**: Implements `ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule`, and `IOtaMaintenanceModule` (with `IDisplayModule` inheriting `IBootReporter` and `IStatusReporter`).
- **8 Contracted XML Screens**: Ships complete SSD1322 256×64 system and diagnostics UI definitions in `uidesign/ssd1322-256x64/u8g2gl/`, driven strictly through 31 reactive `sys_*` / `diag_*` subjects.
- **Single `ui_` Namespace (`U8G2GLUI`)**: Resolves generated UI sources via PlatformIO `lib_extra_dirs` with zero SCons `AddBuildMiddleware` or forced header injection.
- **Strict Fault Fallback**: Reserves direct U8g2 drawing exclusively for `U8G2GLFaultScreen`, activated only when `!ui_display_matches(_u8g2)`.
- **Opt-In Input Dispatch (`WITH_U8G2GL_INPUT`)**: Routes `ButtonModule` and `EncoderModule` EventBus events through a bounded, zero-heap FIFO queue to `u8g2gl_dispatch()` on `tick()`, with zero flash/RAM overhead when undefined.
- **Tear-Free Screenshot Capture**: Snapshots the 1bpp U8g2 tile buffer under a mutex before encoding PNG off the HTTP stack on `png_worker`.
- **Web Portal & MCP Remote Management**: Implemented in dedicated [`U8G2GLDisplayWeb.cpp`](U8G2GLDisplayWeb.cpp) and [`U8G2GLDisplayMCP.cpp`](U8G2GLDisplayMCP.cpp) translation units exposing `/api/display/*` REST routes (including a deferred main-loop brightness callback via `DisplayServiceHelper::registerBrightnessRoute()`), portal sub-tabs (`Settings`, `Screenshot`, `Carousel`), and remote MCP tools (`display_status`, `display_control`, `capture_display`).

---

## Hardware & Flash Footprint

The default reference layout targets a **256×64 SSD1322** panel (`U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI`, rotation `U8G2_R0`). Enabling `-D WITH_DISPLAY_U8G2GL` triggers compile-time contract checks in [`hardware/_common/board_contract.h`](../../hardware/_common/board_contract.h):

- **Legacy Flag Guard**: Defining the removed `WITH_DISPLAY_U8G2` macro fails loudly with `#error`.
- **Driver Mutual Exclusion**: Defining both `WITH_DISPLAY_U8G2GL` and `WITH_DISPLAY_LVGL` fails loudly with `#error`.
- **Required Board Symbols**: `PIN_DISPLAY_CS`, `PIN_DISPLAY_DC`, `PIN_DISPLAY_SCK`, `PIN_DISPLAY_MISO`, `PIN_DISPLAY_MOSI`, `PIN_DISPLAY_RST` (use `PIN_UNASSIGNED` if unwired), and `U8G2_DISPLAY_TYPE`.

### Measured Flash & RAM Deltas (`PR-381` → `PR-383`)

`PR-383` applied three framework-side flash quick-wins that reclaimed **`-3,080 B` to `-5,128 B`** (**`-3.01 to -5.01 KiB`** binary / `-3.08 to -5.13 KB` decimal) across all 6 rebuilt firmware targets (with static `.bss` RAM `+1,088 B` to `+1,112 B` replacing dynamic heap allocations):

1. **Ellipsis truncation (`long_mode="dots"`):** Switched `sys_error_message` and `sys_gate_help` from `long_mode="scroll"` to `long_mode="dots"`, completely unlinking `u8g2gl_scroll_label.cpp.o` (`0 B` in `.text`/`.rodata`/`.data`/`.bss`; `0` symbols in `firmware.elf`).
2. **ASCII font subset (`u8g2_font_helvR08_tr`) & `" | "` separator:** Switched `u8g2_font_helvR08_tf` (`2,180 B`) to `u8g2_font_helvR08_tr` (`1,041 B`, saving `1,139 B`; `u8g2_font_helvR08_tf` = `0 B` / `0` symbols in `firmware.elf` and `0` linked sections in `firmware.map`) across UI XMLs and `U8G2GLFaultScreen`, and changed `DiagnosticsScreen` from UTF-8 middle dot to ASCII `" | "` (preserving `u8g2_font_helvB14_tf` at `3,681 B` in `sample-app` for `°C`).
3. **Zero-heap fixed snapshot & control arrays:** Replaced `std::vector<BoardSnapshot>` (with `std::string`), `std::string activeBoard`, and `std::vector<PendingControlCommand>` with bounded `std::array`/`char[32]` buffers (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`), leaving `0` symbols for `std::vector<BoardSnapshot>` and `std::vector<PendingControlCommand>` and eliminating dynamic heap fragmentation.

Measured against the Dec 20–23 legacy `U8G2Display` baselines, the post-`PR-383` delta across the INFO-level rebuilt U8G2GL targets is **`+15,952 B` to `+18,928 B`** (**`+15.6–18.5 KiB`** binary / `+16.0–18.9 KB` decimal):

| Project / Environment | Legacy `U8G2Display` Flash (RAM) | `PR-381` U8G2GL Flash (RAM) | `PR-383` Flash (RAM) | Delta vs `PR-381` | Delta vs Legacy | `.bin` (`check_firmware_size.py`) |
|---|---|---|---|---|---|---|
| root `esp32dev` | 1,369,275 B / 87.1% (59,424 B) | 1,390,355 B / 88.4% (59,576 B) | **1,385,227 B / 88.1% (60,672 B)** | **-5,128 B** (-5.01 KiB / -5.13 KB) | +15,952 B (+15.6 KiB / +16.0 KB) | 1,385,632 B (88.1%, 182.8 KiB free) |
| root `esp32dev_ota` | 1,463,971 B / 93.1% (66,280 B) | 1,485,979 B / 94.5% (66,512 B) | **1,482,899 B / 94.3% (67,608 B)** | **-3,080 B** (-3.01 KiB / -3.08 KB) | +18,928 B (+18.5 KiB / +18.9 KB) | 1,483,296 B (94.3%, 87.5 KiB free; ELF free 89,965 B = 87.9 KiB / 90.0 KB) |
| root `esp32s3nano` | 1,399,931 B / 33.4% (61,676 B) | 1,420,279 B / 33.9% (61,844 B) | **1,417,139 B / 33.8% (62,932 B)** | **-3,140 B** (-3.07 KiB / -3.14 KB) | +17,208 B (+16.8 KiB / +17.2 KB) | 1,417,536 B (33.8%, 2,711.7 KiB free) |
| `sample-app esp32dev` | 1,462,463 B / 93.0% (59,668 B) | 1,482,803 B / 94.3% (59,948 B) | **1,479,599 B / 94.1% (61,060 B)** | **-3,204 B** (-3.13 KiB / -3.20 KB) | +17,136 B (+16.7 KiB / +17.1 KB) | 1,480,000 B (94.1%, 90.7 KiB free) |
| `sample-app esp32dev_all_on` | 1,553,719 B / 98.8% (65,020 B) | 1,550,711 B / 98.6% (67,876 B) | **1,547,535 B / 98.4% (68,988 B)** | **-3,176 B** (-3.10 KiB / -3.18 KB) | -6,184 B (-6.04 KiB / -6.18 KB) | 1,547,936 B (98.4%, 24.3 KiB free; `WARN` ceiling unchanged) |
| `template-app esp32dev` | 1,329,039 B / 84.5% (57,908 B) | 1,350,107 B / 85.8% (58,052 B) | **1,346,855 B / 85.6% (59,164 B)** | **-3,252 B** (-3.18 KiB / -3.25 KB) | +17,816 B (+17.4 KiB / +17.8 KB) | 1,347,264 B (85.7%, 220.3 KiB free) |

Targets not rebuilt in `PR-383` retain their `PR-381` baseline measurements:

| Project / Environment (`PR-381` Baseline) | Legacy `U8G2Display` Flash (RAM) | `PR-381` U8G2GL Flash (RAM) | Flash Delta vs Legacy (`PR-381`) | Notes |
|---|---|---|---|---|
| root `esp32dev_ha` | — | 1,442,631 B / 91.7% (59,952 B) | — | `PR-381` baseline (not rebuilt in `PR-383`) |
| root `esp32s3nano_ble_ota` | 1,817,967 B / 43.3% (72,100 B) | 1,839,451 B / 43.9% (72,324 B) | +21,484 B (+21.0 KiB / +21.5 KB) | `PR-381` baseline; BLE + OTA (not rebuilt in `PR-383`) |
| root `crowpanel-128-rotary` | 1,947,743 B / 46.4% (66,068 B) | 1,947,775 B / 46.4% (66,068 B) | +32 B | `PR-381` baseline; LVGL target (unaffected) |
| `sample-app esp32s3nano_ble` | 1,803,847 B / 43.0% (65,676 B) | 1,826,127 B / 43.5% (65,988 B) | +22,280 B (+21.8 KiB / +22.3 KB) | `PR-381` baseline; BLE + weather UI (not rebuilt in `PR-383`) |
| `tmp/pathb-smoke esp32dev` | — | 1,350,107 B / 85.8% (58,052 B) | — | `PR-381` baseline; matches `template-app esp32dev` |

> [!NOTE]
> `sample-app/sdkconfig.defaults.esp32dev_all_on` lowers the ESP-IDF log ceiling from `INFO` (3) to `WARN` (2) for the compile-only `esp32dev_all_on` environment so all feature flags remain inside the 1.5 MiB app slot. Default/production `sample-app` targets remain at `INFO` (3).
>
> **Post-`PR-384` hardware correctness & exemplar measurements** (preserving `0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` on `root esp32dev` and `sample-app esp32dev`, with Unicode re-enabled in `sample-app` for `°C`/`°F`): `root esp32dev` ELF `1,390,719 B` (`61,488 B` RAM; `.bin` `1,391,120 B`, `88.4%`, `177.5 KiB` free), `root esp32dev_ota` ELF `1,486,927 B` (`68,408 B` RAM; `.bin` `1,487,328 B`, `94.6%`, `83.5 KiB` free), `root esp32s3nano` ELF `1,420,579 B` (`63,756 B` RAM; `.bin` `1,420,976 B`, `33.9%`, `2,708.3 KiB` free), `root crowpanel-128-rotary` ELF `1,947,811 B` (`66,068 B` RAM; `.bin` `1,948,208 B`, `46.4%`, `2,193.5 KiB` free), `sample-app esp32dev` ELF `1,483,087 B` (`61,860 B` RAM; `.bin` `1,483,488 B`, `94.3%`, `87.3 KiB` free), `sample-app esp32dev_all_on` ELF `1,551,583 B` (`69,788 B` RAM; `.bin` `1,551,984 B`, `98.7%`, `20.4 KiB` free), `sample-app esp32s3nano` ELF `1,498,859 B` (`64,244 B` RAM; `.bin` `1,499,264 B`, `35.7%`, `2,631.9 KiB` free), and `template-app esp32dev` ELF `1,350,443 B` (`59,964 B` RAM; `.bin` `1,350,848 B`, `85.9%`, `216.8 KiB` free).

---

## Implemented Framework Interfaces

Exact inheritance list from [`U8G2GLDisplay.hpp`](U8G2GLDisplay.hpp):

| Interface | Purpose |
|---|---|
| [`ITickable`](../../include/interfaces/ITickable.hpp) | Drains deferred EventBus/control/input queues, drives screensaver and carousel timers, and calls `ui_handler()` only when dirty or deadline-due (`U8G2GL_TICK_BUDGET_MS = 66` ms). |
| [`IConfigurable`](../../include/interfaces/IConfigurable.hpp) | Persists `display` namespace configuration (schema v3) with legacy `sleepTimeout` migration fallback. |
| [`IWebContributor`](../../include/interfaces/IWebContributor.hpp) | Registers `/api/display/*` REST routes and portal tabs (`Display`, `Settings`, `Screenshot`, `Carousel`). |
| [`IMCPContributor`](../../include/interfaces/IMCPContributor.hpp) | Registers `display_status`, `display_control`, and `capture_display` MCP tools. |
| [`IDisplayModule`](../../include/interfaces/IDisplayModule.hpp) | Geometry, brightness, inactivity reset, dim/sleep queries, PNG capture, and system state display. Inherits [`IBootReporter`](../../include/interfaces/IBootReporter.hpp) (which inherits [`IStatusReporter`](../../include/interfaces/IStatusReporter.hpp)). |
| [`IOtaMaintenanceModule`](../../include/interfaces/IOtaMaintenanceModule.hpp) | Tag interface keeping `U8G2GLDisplayModule` active during `BootMode::OtaMaintenance` for OTA progress rendering (screenshot worker is skipped). |

---

## Configuration Schema

Configuration is managed by `ConfigManager` under namespace `"display"`, **schema version 3**:

```json
{
  "display": {
    "brightness": 255,
    "flip": false,
    "screensaverEnabled": true,
    "screensaverPolicy": "FullSleep",
    "dimTimeout": 150000,
    "blankTimeout": 300000,
    "rotationInterval": 8000,
    "targetFps": 30,
    "clockFontSize": 2
  }
}
```

### Properties

| Key | Type | Default | Range / Notes |
|---|---|---|---|
| `brightness` | `uint8_t` | `255` | Clamped to `0`–`255` (maps to U8g2 contrast). |
| `flip` | `bool` | `false` | Rotates display 180° via `setFlipMode(flip ? 1 : 0)`. |
| `screensaverEnabled` | `bool` | `true` | Enables/disables `Active -> Dimmed -> Blanked` transitions. |
| `screensaverPolicy` | `string` | `"FullSleep"` | `"DimOnly"` (stay dimmed on bouncing clock, never power-save) or `"FullSleep"` (dim then blank). |
| `dimTimeout` | `uint32_t` | `150000` | Inactivity ms before dimming and showing the bouncing clock (`0` disables timeout). |
| `blankTimeout` | `uint32_t` | `300000` | Inactivity ms before blanking (`setPowerSave(1)`); `0` disables blanking ("Never"). |
| `rotationInterval` | `uint32_t` | `8000` | Carousel rotation interval in ms (`U8G2GLCarouselEngine::DEFAULT_INTERVAL_MS`). |
| `targetFps` | `uint8_t` | `30` | Clamped to `1`–`60` (`0` resets to `30`); sets `_targetFrameIntervalMs = 1000 / targetFps`. |
| `clockFontSize` | `uint8_t` | `2` | Screensaver clock size: `1` (small 36×12), `2` (medium 48×14), `3` (large 56×16). |

### Legacy `sleepTimeout` Migration Fallback

When neither `dimTimeout` nor `blankTimeout` is present in a loaded config section, `applyConfig()` checks for legacy `sleepTimeout` and derives:

- `dimTimeout = sleepTimeout / 2`
- `blankTimeout = sleepTimeout`

If none of the three keys are present, defaults (`150000` / `300000`) are applied.

---

## Boot & System Screens Architecture

All 8 framework screens are authored as declarative XML in [`uidesign/ssd1322-256x64/u8g2gl/screens/`](../../uidesign/ssd1322-256x64/u8g2gl/screens/) and wrapped by thin subject-feeding [`IU8G2GLScreen`](IU8G2GLScreen.hpp) controllers with zero custom drawing:

| XML Screen File | Generated Handle | Controller Class | Screen Name |
|---|---|---|---|
| `screen_sys_boot.xml` | `ui_screen_sys_boot` | `BootScreenController` | `"SYS: Boot"` |
| `screen_sys_configuring.xml` | `ui_screen_sys_configuring` | `ConfiguringScreenController` | `"SYS: Configuring"` |
| `screen_sys_wifi_wizard.xml` | `ui_screen_sys_wifi_wizard` | `WiFiWizardScreenController` | `"SYS: WiFi Wizard"` |
| `screen_sys_ota.xml` | `ui_screen_sys_ota` | `OtaProgressScreenController` | `"SYS: OTA Progress"` |
| `screen_sys_error.xml` | `ui_screen_sys_error` | `ErrorScreenController` | `"SYS: Error"` |
| `screen_sys_gate_helper.xml` | `ui_screen_sys_gate_helper` | `GateHelperScreenController` | `"SYS: Gate Helper"` |
| `screen_sys_screensaver.xml` | `ui_screen_sys_screensaver` | `ScreensaverScreenController` | `"SYS: Screensaver"` |
| `screen_diagnostics.xml` | `ui_screen_diagnostics` | `DiagnosticsScreen` | `"APP: Diagnostics"` |

Layer precedence inside `visibleScreen()` is: **modal** (`_modal`) → **base** (`_baseScreen`) → **screensaver** (`_screensaverScreen`) → **carousel** (`_carousel.currentScreen()`). `U8G2GLCarouselEngine` evicts expired screens each tick and honors bounded `canAdvance()` holds (`DEFAULT_MAX_HOLD_MS = 30000` ms).

### Strict Fault Fallback (`U8G2GLFaultScreen`)

During `_initHardwareAndUi()`, the module calls `ui_init()` and validates the constructed U8g2 panel against the generated display contract (`U8G2GL_TARGET_WIDTH = 256`, `U8G2GL_TARGET_HEIGHT = 64`, `U8G2GL_TARGET_ROTATION = U8G2_R0`):

- **`U8G2GLFaultScreen`** is the **sole** direct-U8G2 code-drawn fallback in the module.
- It activates **strictly when `!ui_display_matches(_u8g2)`** (panel size or rotation mismatch), displays `"DISPLAY MISMATCH"` with expected vs actual dimensions, and sets `_faultMode = true`.

### Timezone-Corrected Screensaver Clock (`localtime_r()`)

Because upstream `u8g2gl_clock` computes `epoch_seconds_ % 86400` without timezone or DST conversion, `U8G2GLScreensaverController::computeLocalDaySeconds(time_t nowEpoch)` converts the POSIX epoch through `localtime_r()` into local seconds-since-midnight before publishing `ui_set_sys_clock_time()`. Epochs `< 100000` or `localtime_r()` failures return `U8G2GL_TIME_UNKNOWN`.

---

## Framework Subject Contract (`sys_*` and `diag_*`)

Verified verbatim against [`uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp`](../../uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp) and [`globals.xml`](../../uidesign/ssd1322-256x64/u8g2gl/globals.xml) (31 subjects total: 27 `sys_*` + 4 `diag_*`):

| Subject Name | Type | Max Len / Capacity | Default | Screen / Description |
|---|---|---|---|---|
| `sys_app_title` | `string` | `48` | `"ESP32 App Foundation"` | Boot: runtime application title |
| `sys_boot_version` | `string` | `32` | `"v0.0.0"` | Boot: firmware version string |
| `sys_boot_status` | `string` | `64` | `"Starting..."` | Boot: current initialization phase text |
| `sys_boot_progress` | `int` | `int32_t` | `0` | Boot: progress percentage (0–100) |
| `sys_boot_loading` | `bool` | `bool` (4 observers) | `false` | Boot: loading indicator state |
| `sys_cfg_title` | `string` | `32` | `"Configuring..."` | Configuring: screen header |
| `sys_cfg_row_0` | `string` | `64` | `"Waiting..."` | Configuring: precondition row 0 |
| `sys_cfg_row_1` | `string` | `64` | `""` | Configuring: precondition row 1 |
| `sys_cfg_row_2` | `string` | `64` | `""` | Configuring: precondition row 2 |
| `sys_cfg_progress` | `int` | `int32_t` | `0` | Configuring: startup gate progress |
| `sys_cfg_footer` | `string` | `48` | `""` | Configuring: network / URL footer |
| `sys_wifi_title` | `string` | `32` | `"Connect to WiFi:"` | WiFi Wizard: header |
| `sys_wifi_ssid` | `string` | `48` | `""` | WiFi Wizard: setup AP SSID |
| `sys_wifi_url` | `string` | `48` | `"visit: http://192.168.4.1"` | WiFi Wizard: setup portal URL |
| `sys_ota_title` | `string` | `32` | `"Firmware Update"` | OTA: header |
| `sys_ota_progress` | `int` | `int32_t` | `0` | OTA: progress percentage (0–100) |
| `sys_ota_status` | `string` | `64` | `"Checking for updates..."` | OTA: phase status text |
| `sys_error_title` | `string` | `32` | `"ERROR"` | Error: fault header |
| `sys_error_message` | `string` | `128` | `""` | Error: message body (dots truncation) |
| `sys_error_code` | `string` | `32` | `""` | Error: optional error code |
| `sys_gate_title` | `string` | `48` | `"Configuration"` | Gate Helper: actionable gate name |
| `sys_gate_help` | `string` | `96` | `""` | Gate Helper: help text (dots truncation) |
| `sys_gate_url` | `string` | `48` | `""` | Gate Helper: device portal URL |
| `sys_clock_time` | `time` | `uint32_t` (3 observers) | — | Screensaver: local seconds-since-midnight (via `localtime_r()`) |
| `sys_clock_x` | `int` | `int32_t` (3 observers) | `96` | Screensaver: bouncing clock X coordinate |
| `sys_clock_y` | `int` | `int32_t` (3 observers) | `24` | Screensaver: bouncing clock Y coordinate |
| `sys_clock_size` | `int` | `int32_t` (3 observers) | `2` | Screensaver: font size selector (`1`, `2`, `3`) |
| `diag_hostname` | `string` | `64` | `""` | Diagnostics: device hostname |
| `diag_wifi` | `string` | `64` | `"WiFi: Not connected"` | Diagnostics: Wi-Fi connection summary |
| `diag_uptime` | `string` | `32` | `"Up: 0h 0m 0s"` | Diagnostics: formatted uptime |
| `diag_heap` | `string` | `48` | `"Heap: 0KB  v0.0.0"` | Diagnostics: free heap and firmware version |

---

## Consumer `U8G2GLUI` Workflow

`modules/U8G2GLDisplay/library.json` declares a library dependency on `"U8G2GLUI"` and pins `u8g2gl` via a full 40-character commit SHA (GitHub shallow fetch rejects short SHAs):

```json
{
  "name": "U8G2GLDisplay",
  "dependencies": [
    { "name": "ArduinoJson", "owner": "bblanchon", "version": "^7.4.3" },
    { "name": "U8g2", "owner": "olikraus", "version": "^2.36.18" },
    { "name": "u8g2gl", "version": "https://github.com/cblabs-org/u8g2gl.git#runtime-v1.0.0" },
    { "name": "U8G2GLUI" }
  ]
}
```

- **Single `ui_` Namespace**: Each consumer app supplies exactly one `U8G2GLUI` library directory via `lib_extra_dirs` in its `platformio.ini` (for example, `uidesign/ssd1322-256x64` in `sample-app/platformio.ini` for custom weather screens, or `../uidesign/ssd1322-256x64` in `template-app/platformio.ini` to reuse the framework's default 8-screen UI).
- **Include Order**: Always `#include "ui.hpp"` *before* other U8G2GL runtime headers so `u8g2gl_generated_config.h` precedes runtime capacity defaults.
- **Custom Consumer Screens**: Wrap generated `u8g2gl_screen` handles with `U8G2GLScreenAdapter` or implement [`IU8G2GLScreen`](IU8G2GLScreen.hpp), then register them with `displayModule.getCarousel().add(&screen)`.
- **Regeneration Without Build Middleware**: Upstream runtime `0.29.8+` lets committed `generated/` sources own `ui_binding_pool` via `u8g2gl_set_binding_pool()`, so no SCons `AddBuildMiddleware` or forced `-include` injection is needed. Use [`scripts/u8g2gl_generate.py`](../../scripts/u8g2gl_generate.py) manually (or optionally as a thin `pre:` hook) to regenerate or verify committed outputs:

```bash
# Regenerate both root and sample-app UI projects (uses U8G2GL_CLI or `u8g2gl` on PATH)
python3 scripts/u8g2gl_generate.py --all

# Check freshness without modifying files
python3 scripts/u8g2gl_generate.py --all --check
```

`U8G2GL_CLI` accepts either a native `u8g2gl` binary or a `.js` CLI script (run via `node`) and overrides `custom_u8g2gl_cli`. In manual runs, leaving `U8G2GL_CLI` unset falls back to `u8g2gl` on `PATH`. In the opt-in SCons hook, when neither `U8G2GL_CLI` nor `custom_u8g2gl_cli` is set, the script leaves the committed `uidesign/ssd1322-256x64/u8g2gl/generated/` files untouched. Generator note: the checked-in `generated/` files target `#runtime-v1.0.0` (`14ff4783`, runtime `1.0.0`, schema `1.0`) and were regenerated with CLI `1.1.1`.

### Upgrading U8G2GL

Follow this checklist whenever bumping the pinned `u8g2gl` ref:

1. **Update all 7 pin files together** (enforced by `TestU8g2glPinConsistency` in `scripts/tests/test_u8g2gl_generate.py`):
   - `platformio.ini` (`[u8g2gl] lib_deps`)
   - `sample-app/platformio.ini`
   - `template-app/platformio.ini`
   - `modules/U8G2GLDisplay/library.json`
   - `uidesign/ssd1322-256x64/u8g2gl/library.json`
   - `sample-app/uidesign/ssd1322-256x64/u8g2gl/library.json`
   - `test/render/CMakeLists.txt` (`U8G2GL_PINNED_SHA`; keep `test/render/main.cpp`'s pin comment in sync)
   Use a release tag (e.g. `#runtime-v1.0.0`) or a full 40-character commit SHA so shallow fetches succeed.
2. **Match CLI version to target runtime:** Verify `u8g2gl --version` targets the pinned runtime (e.g. CLI `1.1.1` → runtime `1.0.0`).
3. **Bump XML schema & validate both projects:** Update `schema="..."` in both `u8g2gl.xml` files if required, fix any new validation warnings, and confirm zero errors/warnings on both:
   - `u8g2gl validate uidesign/ssd1322-256x64/u8g2gl`
   - `u8g2gl validate sample-app/uidesign/ssd1322-256x64/u8g2gl`
4. **Regenerate both projects & inspect diffs:** Run `python3 scripts/u8g2gl_generate.py --all`, remove any obsolete files dropped by the generator, and verify shared screen parity (`TestU8g2glSharedScreenParity`).
5. **Clear stale dependency caches:** Remove `.pio/libdeps/*/u8g2gl`, `sample-app/.pio/libdeps/*/u8g2gl`, `template-app/.pio/libdeps/*/u8g2gl`, and `tmp/render-build` so PlatformIO and CMake fetch the new ref.
6. **Verify end-to-end:**
   - `python3 scripts/u8g2gl_generate.py --all --check`
   - `pytest scripts/tests/`
   - `native` and `native_ha` PlatformIO tests (confirm resolved `u8g2gl@<version>`)
   - CI `WITH_U8G2GL_INPUT` host test command (`.github/workflows/ci.yml`)
   - `test/render` CMake build (`tmp/render-build`) and `render_harness`
   - Firmware builds across root, `sample-app`, and `template-app`, plus `scripts/check_firmware_size.py` delta review (watch `sample-app esp32dev_all_on` against the 1.5 MiB slot) and `nm` 0-symbol checks (`u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, `u8g2gl_dispatch`).
7. **Sync docs & notices:** Update `modules/U8G2GLDisplay/README.md`, `THIRD-PARTY-NOTICES.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, `.agents/skills/framework-expert/systems/display/u8g2gl-display.md`, any stale `schema="..."` references, and `CHANGELOG.md`.

> [!IMPORTANT]
> **Portal Asset Basename Uniqueness (`scripts/portalBuilder.py`)**: Asset collision detection is global across all framework and consumer web directories because each file generates a C symbol and include guard from its basename. `modules/U8G2GLDisplay/web/carousel.js` was moved atomically alongside deletion of `modules/U8G2Display/` in `PR-381` to preserve uniqueness; consumer apps must not add another `carousel.js`, `display.js`, `screenshot.js`, or `screenshot.html`.

---

## Opt-In Input Dispatch (`WITH_U8G2GL_INPUT`)

Input integration is strictly opt-in behind `-D WITH_U8G2GL_INPUT`. When undefined, zero input fields, includes, EventBus subscriptions, or `u8g2gl_dispatch()` references are compiled — yielding **zero flash/RAM overhead**.

When `-D WITH_U8G2GL_INPUT` is defined:

- **Subscriptions**: `begin()` subscribes to `ButtonModule` (`"button.click"`, `"button.long_press"`) and `EncoderModule` (`"encoder.rotate"`) using captureless static callbacks; `~U8G2GLDisplayModule()` unsubscribes them.
- **Deferred Zero-Heap Queue**: Callbacks push mapped `u8g2gl_event_t` values into a bounded, mutex-protected `std::array` FIFO (`MAX_PENDING_INPUT_EVENTS = 16`, `MAX_ENCODER_STEPS_PER_EVENT = 16`) so `u8g2gl_dispatch()` is never called from an ISR or EventBus callback.
- **Event Mapping**:
  - `"button.click"`: `"next"` / `"down"` / `"right"` → `U8G2GL_EVENT_BUTTON_NEXT`; `"prev"` / `"previous"` / `"up"` / `"left"` → `U8G2GL_EVENT_BUTTON_PREV`; `"encoder"` / `"enc"` → `U8G2GL_EVENT_ENCODER_CLICK`; all other IDs (including `nullptr`, `"ok"`, `"select"`) → `U8G2GL_EVENT_BUTTON_PRESS`.
  - `"button.long_press"`: `"encoder"` / `"enc"` → `U8G2GL_EVENT_ENCODER_LONG_CLICK`; all other IDs → `U8G2GL_EVENT_BUTTON_LONG_PRESS`.
  - `"encoder.rotate"`: `delta > 0` → `U8G2GL_EVENT_ENCODER_CW`; `delta < 0` → `U8G2GL_EVENT_ENCODER_CCW`; `delta == 0` → `U8G2GL_EVENT_NONE` (clamped safely using `int64_t` to avoid `INT32_MIN` overflow).
- **Screensaver & Fault Semantics**: Drained on `tick()` after `_drainPendingEvents()` and before `_screensaver.tick()`. Every non-empty drained event calls `resetActivity()`; if `_screensaver.isActive()` was true, the waking event is **swallowed** so waking a dimmed/blanked display never triggers an accidental press. Events drained while `_faultMode` is true are discarded.
- **Why `u8g2gl_dispatch()` Directly**: Generated `ui_dispatch()` is only emitted when a UI project defines a focus ring or `<event_cb>`, and wraps `return u8g2gl_dispatch(event);`. Calling `u8g2gl_dispatch()` directly works identically for both focus-less framework UIs and focus-enabled consumer UIs.

> [!NOTE]
> Default `[env:native]` leaves `WITH_U8G2GL_INPUT` undefined to preserve zero-overhead parity; CI (`native-tests` job in `.github/workflows/ci.yml`) additionally compiles and runs `test_u8g2gl_input.cpp` with `-DWITH_U8G2GL_INPUT` on the host.

---

## Tear-Free Screenshot Capture

`U8G2GLDisplayModule` maintains an internal 1bpp tile snapshot buffer (`_frameSnapshot`, `tileW * tileH * 8` = **2,048 bytes** on 256×64 SSD1322) updated after each `ui_handler()` render:

1. `capturePNG(Print& sink)` locks `_frameSnapshotMutex`, copies the 2 KiB (`2,048 B`) tile buffer into a local vector, releases the mutex immediately, and calls `PngWriter::writeGrayscale1bppFromTiles(sink, w, h, localCopy.data())`.
2. `DisplayServiceHelper` executes `capturePNG()` on the dedicated `png_worker` task (`DeepStackExecutor`) to avoid exhausting the 8 KiB `httpd` stack.
3. **`captureStoredPNG(Print& sink)` streams directly with zero heap**: Calls `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, avoiding the 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when `DeepStackExecutor` is unavailable (safe on the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack). Under `UNIT_TEST` (where `PngWriter` is in `env:native` `lib_ignore`), it returns `!_frameSnapshot.empty()`.

---

## Web Portal & MCP Tools

### Portal Tabs & Assets

| Tab | Parent | Order | Asset |
|---|---|---|---|
| `Display` | — | `50` | `/display.js` |
| `Settings` | `Display` | `10` | *(inside `/display.js`)* |
| `Screenshot` | `Display` | `20` | `/screenshot.js`, `/screenshot.html` |
| `Carousel` | `Display` | `30` | `/carousel.js` |

### REST API Endpoints (`/api/display/*`)

HTTP (`U8G2GLDisplayWeb.cpp`) and MCP (`U8G2GLDisplayMCP.cpp`) readers pull status and board metadata from bounded, zero-heap fixed buffers guarded by `_statusMutex` (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`), and mutating control requests — including `POST /api/display/brightness` via `DisplayServiceHelper`'s optional deferred brightness callback — enqueue into a bounded fixed array (`MAX_PENDING_CONTROL_COMMANDS = 16`) drained on the main `tick()` loop so hardware SPI and flash config writes never execute on the 8 KiB `httpd` task.

| Method | Path | Source | Description |
|---|---|---|---|
| `GET` | `/api/display/status` | `U8G2GLDisplayWeb.cpp` | Geometry, brightness, dim/sleep state, flip, `screensaverEnabled`, `screensaverPolicy`, timeouts, interval, `boardCount`, `clockFontSize`, `targetFps`, `activeBoard`. |
| `POST` | `/api/display/brightness` | `DisplayServiceHelper` (deferred callback) | Enqueues brightness (`{"value": 0..255}`) onto the main-loop control queue and persists config on `tick()`. |
| `GET` | `/api/display/screenshot` | `DisplayServiceHelper` | Return PNG screenshot (`503` while OTA is active). |
| `POST` | `/api/display/flip` | `U8G2GLDisplayWeb.cpp` | Rotate display 180° (`{"value": bool}`). |
| `POST` | `/api/display/sleep` | `U8G2GLDisplayWeb.cpp` | Force `"sleep"`/`"wake"`, enable/disable screensaver, set `screensaverPolicy` (`"DimOnly"`/`"FullSleep"`), `dimTimeout`/`blankTimeout`, or legacy `timeout`. |
| `GET` | `/api/display/boards` | `U8G2GLDisplayWeb.cpp` | List carousel screens (`index`, `name`, `isActive`, `isExpired`). |
| `POST` | `/api/display/interval` | `U8G2GLDisplayWeb.cpp` | Set carousel rotation interval in ms (`{"value": ms}`). |
| `POST` | `/api/display/clockFontSize` | `U8G2GLDisplayWeb.cpp` | Set screensaver clock size (`{"value": 1..3}`). |
| `POST` | `/api/display/show` | `U8G2GLDisplayWeb.cpp` | Force-display carousel screen by index (`{"index": n}`). |

### EventBus Topics Published

- `display.sleep` / `display.wake` (`U8G2GLDisplayEvents::DISPLAY_SLEEP`, `DISPLAY_WAKE`)
- `display.board.changed` (`DisplayBoardChangedPayload`: `boardName`, `boardIndex`)
- Subscribes to `display.message` (`DisplayMessagePayload`, honoring `durationMs` auto-expiry when `> 0`), `APP_CONFIGURING`, `APP_RUNNING`, `PRECONDITION_HEALTH`, and (under `WITH_OTA`) `OTA_PROGRESS`.

### MCP Tools

| Tool | Mutates State | Description |
|---|---|---|
| `display_status` | `false` | Brightness, flip, `clockFontSize`, `targetFps`, `activeBoard`, `screensaverPolicy`, screensaver state/timeouts, and carousel metadata. |
| `display_control` | `true` | Deferred main-loop control for `action` (`"wake"`/`"sleep"`), `brightness`, `screensaverEnabled`, `screensaverPolicy`, `dimTimeout`, `blankTimeout`, `flip`, `clockFontSize`, and `rotationInterval`. |
| `capture_display` | `false` | Base64-encoded PNG capture via `DisplayServiceHelper`. |

---

## Application Wiring Example

Matches the framework entry point in [`src/main.cpp`](../../src/main.cpp):

```cpp no-compile
#include "AppFoundation.h"
#include <types/BootBranding.h>
#include "U8G2GLDisplay.hpp"

static Application app;
static constexpr BootBranding branding{"ESP32 App Foundation"};
static U8G2GLDisplayModule displayModule(&branding);

void setup() {
    FrameworkConfig config;
    app.setAppName("ESP32 Sample App");
    app.registerModule(&displayModule);

    if (!app.begin(config)) {
        delay(5000);
        app.softReset();
    }

    displayModule.setConfigManager(&app.getConfigManager());
    displayModule.begin(&app.getEventBus());
    displayModule.getDiagnostics().configure(&app.getWifiManager());
    displayModule.getCarousel().add(&displayModule.getDiagnostics());
}

void loop() {
    app.tick();
    delay(1);
}
```

---

## Reference Links

- [ADR: Standalone U8G2GL Display Integration & Legacy Cutover](../../docs/developer/adr/adr-u8g2gl-display-integration.md)
- [LVGL Display Module README](../LVGLDisplay/README.md)
- [Using Optional Modules](../../docs/developer/using-optional-modules.md)
- [Framework Display Subsystem Overview](../../.agents/skills/framework-expert/systems/display/overview.md)
- [U8G2GL Codegen Wrapper (`scripts/u8g2gl_generate.py`)](../../scripts/u8g2gl_generate.py)
- [Board Contract Guards (`hardware/_common/board_contract.h`)](../../hardware/_common/board_contract.h)
