# Custom Screens (U8G2GL Display UI)

> **Disambiguation:** This document is about creating custom **U8G2GL UI screens** (`IU8G2GLScreen` controllers paired with declarative XML layouts). To define hardware pins for your ESP32, author your own `board.h` — see the [Custom Board Authoring Guide](../../../../../docs/developer/custom-boards.md).

> [!NOTE]
> Legacy `IDisplayBoard` / `IU8G2SystemScreens` / `CarouselEngine` were retired in `PR-381`. See [`../../interfaces/display-board.md`](../../interfaces/display-board.md) for the migration table.

Custom monochrome screens are built in two parts:
1. **Declarative XML layout & subjects** under `uidesign/<target>/u8g2gl/` (`schema="0.7"`), exporting library name `U8G2GLUI`.
2. **Thin [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controller** that subscribes to EventBus topics via captureless static callbacks and pushes formatted values to generated `ui_set_*()` subject setters — zero direct `U8G2` drawing calls and zero heap allocation in `tick()`.

## `IU8G2GLScreen` Lifecycle

Managed by [`U8G2GLCarouselEngine`](../../../../../modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp):

1. **Registration**: `display.getCarousel().add(&myScreen)`.
2. **Activation**: `onActivate()` runs when the screen becomes visible — mark state dirty for an immediate subject refresh.
3. **Tick**: `tick(uint32_t currentMillis)` drains atomic flags and updates subjects only when values change (so `u8g2gl` dirty-gating skips redundant frame pushes).
4. **Deactivation**: `onDeactivate()` runs when transitioning away.
5. **Expiry**: `isExpired()` is polled every tick; return `false` for permanent screens or `true` to evict transient screens.
6. **Optional Pacing**: Override `canAdvance()` to defer rotation (bounded by `getInterval() + getMaxHoldMs()`).

## Reference Pattern: `WeatherScreenController`

See [`sample-app/src/WeatherScreenController.hpp`](../../../../../sample-app/src/WeatherScreenController.hpp) and [`sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_weather.xml`](../../../../../sample-app/uidesign/ssd1322-256x64/u8g2gl/screens/screen_weather.xml):

- **Subjects in `globals.xml`**:
  ```xml
  <enum name="weather_icon" values="clear,clouds,rain,thunderstorm,snow" value="clear" />
  <string name="weather_temp" value="-- °C" max_len="24" />
  <string name="weather_condition" value="No Data" max_len="32" />
  ```
- **Controller structure**:
  - Stores a narrow data-provider interface pointer (`IWeatherDataProvider*`) and `EventBus*`.
  - Uses a captureless static EventBus callback (`onWeatherUpdated`) setting `std::atomic<bool> _needsRefresh{true}` (GRAVE-05: no `std::function`).
  - Buffers last-published `char[]` values (`TEMP_BUFFER_SIZE`, `CONDITION_BUFFER_SIZE`) so `tick()` calls `ui_set_weather_*()` only on changes with zero heap allocation.
- **Static XML screens with no dynamic logic**: Wrap directly with `U8G2GLScreenAdapter(&ui_screen_my_panel, "My Panel")`.

## Built-In System Screen Controllers (8)

Shipped in [`modules/U8G2GLDisplay/screens/`](../../../../../modules/U8G2GLDisplay/screens/SystemScreens.hpp):

- `BootScreenController` (`ui_screen_sys_boot`)
- `ConfiguringScreenController` (`ui_screen_sys_configuring`) — consumes `precondition.health` and `app.configuring` payloads via deferred queues in `U8G2GLDisplayModule`
- `WiFiWizardScreenController` (`ui_screen_sys_wifi_wizard`)
- `OtaProgressScreenController` (`ui_screen_sys_ota`)
- `ErrorScreenController` (`ui_screen_sys_error`)
- `GateHelperScreenController` (`ui_screen_sys_gate_helper`)
- `ScreensaverScreenController` (`ui_screen_sys_screensaver`)
- `DiagnosticsScreen` (`ui_screen_diagnostics`)

`U8G2GLFaultScreen` is the **sole code-drawn fallback**, displayed only if `!ui_display_matches(_u8g2)`.

## Regenerating Your UI Library

Always keep all 8 contracted screens and 31 `sys_*` / `diag_*` subjects in your forked `uidesign/<target>/u8g2gl/`, then regenerate via:

```bash
U8G2GL_CLI=/path/to/cli.js python3 scripts/u8g2gl_generate.py
```

Commit `generated/` so builds work without a local CLI checkout. See [`u8g2gl-display.md`](u8g2gl-display.md) for the full subject list and flash budget.
