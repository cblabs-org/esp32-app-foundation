# Display Subsystem Overview

The App Foundation uses a decoupled, declarative display architecture. Out of the box, it provides two mutually exclusive display module options:
1. **[`U8G2GLDisplayModule`](../../../../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp)** (`-D WITH_DISPLAY_U8G2GL`, optional `-D WITH_U8G2GL_INPUT`): Monochrome dot-matrix OLED rendering via U8G2GL XML screens (`schema="0.7"`), reactive subjects, and thin [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers. See [`u8g2gl-display.md`](u8g2gl-display.md) for the complete reference.
2. **[`LVGLDisplayModule`](../../../../../modules/LVGLDisplay/LVGLDisplay.hpp)** (`-D WITH_DISPLAY_LVGL`): Optional full-colour TFT implementation using LVGL v9.5, LVGL Pro XML designs, and pluggable hardware adapters (e.g. [`CrowPanel128Adapter`](../../../../../adapters/lvgl/CrowPanel128Adapter.hpp)). See [`lvgl-display.md`](lvgl-display.md).

Enabling both flags together (or using retired `WITH_DISPLAY_U8G2`) triggers a compile-time `#error` in [`hardware/_common/board_contract.h`](../../../../../hardware/_common/board_contract.h). Headless operation (neither flag set) is fully supported.

## Display Modules & Implementations

### Monochromatic OLEDs (`U8G2GLDisplayModule`)
[`U8G2GLDisplayModule`](../../../../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp) owns the U8G2 instance, initializes the `u8g2gl` runtime (`u8g2gl_set_binding_pool()` owned by generated code in `U8G2GLUI`), and manages:
- **6 Framework Interfaces**: `ITickable`, `IConfigurable` (schema v3), `IWebContributor`, `IMCPContributor`, `IDisplayModule` (incl. `IBootReporter`), and `IOtaMaintenanceModule`.
- **Declarative UI Workflow (`uidesign/`)**: UI projects live under `uidesign/<target>/u8g2gl/` exporting library name `U8G2GLUI` and regenerate deterministically via [`scripts/u8g2gl_generate.py`](../../../../../scripts/u8g2gl_generate.py) (no SCons `AddBuildMiddleware`).
- **8 Contracted Screens & 31 Subjects**: 7 system screens (`Boot`, `Configuring`, `WiFi Wizard`, `OTA`, `Error`, `Gate Helper`, `Screensaver`) plus `DiagnosticsScreen`, bound to `sys_*` / `diag_*` subjects defined in [`uidesign/ssd1322-256x64/u8g2gl/globals.xml`](../../../../../uidesign/ssd1322-256x64/u8g2gl/globals.xml).
- **Fault Fallback**: [`U8G2GLFaultScreen`](../../../../../modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.hpp) is the sole direct-U8G2 fallback, activated only when `!ui_display_matches(_u8g2)`.
- **Opt-In Input (`WITH_U8G2GL_INPUT`)**: Guards deferred `ButtonModule` / `EncoderModule` EventBus forwarding into `u8g2gl_dispatch()` with zero flash/RAM penalty when undefined.
- **Carousel & Screensaver**: [`U8G2GLCarouselEngine`](../../../../../modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp) and [`U8G2GLScreensaverController`](../../../../../modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp) (3-state Active → Dimmed → Blanked, `localtime_r()` clock conversion).
- **Tear-Free Snapshots**: 2 KB (2,048 B on 256×64 SSD1322) 1bpp tile buffer snapshot under `_frameSnapshotMutex` for `capturePNG()`.

### Colour TFTs & LVGL v9 (`LVGLDisplayModule`)
The [`LVGLDisplayModule`](../../../../../modules/LVGLDisplay/LVGLDisplay.hpp) provides full-colour UI support powered by LVGL v9.5 and the LVGL Pro Editor. To keep generic logic separate from panel-specific hardware, it uses the [`ILVGLHardwareAdapter`](../../../../../modules/LVGLDisplay/ILVGLHardwareAdapter.hpp) interface pattern:
- **Generic Module**: Manages LVGL tick loop, SRAM draw buffers, focus groups, web portal tab, MCP tools (`display_status`, `display_control`, `capture_display`), and configuration (`display` namespace).
- **Hardware Adapter**: Handles hardware initialization (display controller, touch, encoder, keypad, backlight). Ships reference [`CrowPanel128Adapter`](../../../../../adapters/lvgl/CrowPanel128Adapter.hpp) for 1.28" circular TFTs.
- **Design-as-Library Architecture**: UI designs reside in `uidesign/<environment-id>/lvglpro/` and are built as a PlatformIO library via [library.json](../../../../../uidesign/crowpanel-128-rotary/lvglpro/library.json) through `lib_extra_dirs`.
- **Subject-Driven Contract**: 23 reactive `sys_*` subjects defined in [globals.xml](../../../../../uidesign/crowpanel-128-rotary/lvglpro/globals.xml) for boot progress, system overlays (error, OTA, WiFi setup, busy, message), and diagnostics.
- **Two-Stage Boot Splash**: Displays a Stage-1 compiled-in boot logo during pre-begin hardware bootstrap, then transitions to LVGL Pro UI via [`ui_init("")`](../../../../../uidesign/crowpanel-128-rotary/lvglpro/ui.h).

> [!NOTE]
> `LVGLDisplayModule` targets strictly require **16 MB Flash memory** (`partitions.esp32s3nano.csv`). 4 MB targets are unsupported.

## Two-Phase Bootstrap

Display initialization across all display modules follows a two-phase bootstrap process to ensure safe operation before the config system is fully online:

1. **Pre-Begin Bootstrap**: Display hardware initializes early in `Application::begin()` (via `bootstrapHardware()` / `beginEarly()`), enabling boot progress, OTA status, and critical failure screens even if LittleFS or config fails to load.
2. **Post-Begin Normal Operation**: Once modules are registered and `tick()` begins, the display drains deferred EventBus updates and renders the active XML screen (`U8G2GLCarouselEngine` or LVGL active screen).

## Multi-Interface Pattern

The display subsystem interacts with modules via specialized contracts:

- **[`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp)**: (U8G2GL) Thin controller wrapping a generated `u8g2gl_screen*` for `U8G2GLCarouselEngine` (replaces retired `IDisplayBoard` / `IU8G2SystemScreens`).
- **[`IDisplayModule`](../../../../../include/interfaces/IDisplayModule.hpp)**: Common dimensions, brightness, screensaver state, PNG capture, and `showSystemState()` contract shared via `DisplayServiceHelper`.
- **[`IStatusReporter`](../../../../../include/interfaces/IStatusReporter.hpp)**: Boot-phase status messages and unrecoverable error screens.
- **[`ILVGLHardwareAdapter`](../../../../../modules/LVGLDisplay/ILVGLHardwareAdapter.hpp)**: Decouples hardware initialization from generic LVGL module logic.
- **Reactive Subjects Contract**: Both `U8G2GLDisplayModule` (31 `sys_*` / `diag_*` subjects) and `LVGLDisplayModule` (23 `sys_*` subjects) decouple firmware state from XML layouts.

## CONFIGURING Phase Display Orchestration

- **`ConfiguringScreenController`**: (U8G2GL) Publishes precondition status rows (`sys_cfg_row_0..2`), startup progress (`sys_cfg_progress`), and connection footer (`sys_cfg_footer`) to `ui_screen_sys_configuring`.
- **Modals**: `WiFiWizardScreenController` (`ui_screen_sys_wifi_wizard`) and `GateHelperScreenController` (`ui_screen_sys_gate_helper`) replace retired `IU8G2SystemScreens` overrides.
- **LVGL System Screen**: Displays configuration states, WiFi setup portals, and system alerts via reactive visibility subjects (`sys_setup_visible`, `sys_error_visible`, `sys_busy_visible`, `sys_msg_visible`).
- Both `U8G2GLDisplayModule` and `LVGLDisplayModule` subscribe to `precondition.health`, `app.configuring`, `app.running`, and `data.source.health` using deferred cross-thread flags/queues drained inside `tick()`.

## Application Ownership

The `Application` class binds the display module lifecycle so boot, configuring, OTA, and panic states can be surfaced through `IDisplayModule` / `IBootReporter`.
