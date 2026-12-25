# Screensaver Controller (`U8G2GLScreensaverController`)

[`U8G2GLScreensaverController`](../../../../../modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp) manages display power states based on user inactivity using a 3-state machine: **`Active` → `Dimmed` → `Blanked`**. It prevents OLED burn-in via a bouncing clock overlay and saves power on battery-operated devices. (Replaces the legacy `ScreensaverController` / `IScreensaverAware` interface removed in `PR-381`.)

## Controller API

- `void resetActivity()`: Resets the inactivity timer and schedules wake if dimmed or blanked.
- `void forceTimeout()`: Forces the screensaver to engage immediately.
- `bool isActive() const` (`_dimmed || _blanked`), `bool isDimmed() const`, `bool isBlanked() const`: Current power state queries.
- `void setEnabled(bool enabled)` / `bool isEnabled() const`: Enable or disable inactivity transitions.
- `void setDimTimeout(unsigned long ms)` / `void setBlankTimeout(unsigned long ms)`: Inactivity thresholds (`DEFAULT_DIM_TIMEOUT_MS = 150000`, `DEFAULT_BLANK_TIMEOUT_MS = 300000`).
- `void setDimLevel(uint8_t level)`: Panel contrast while dimmed (`DEFAULT_DIM_LEVEL = 1`).
- `void setPolicy(U8G2GLScreensaverPolicy policy)`: `DimOnly` or `FullSleep` (default).
- `void setClockFontSize(uint8_t size)`: Bouncing clock size `1–3` (`DEFAULT_CLOCK_FONT_SIZE = 2`).
- `static uint32_t computeLocalDaySeconds(time_t nowEpoch)`: Converts epoch seconds to local seconds-since-midnight via `localtime_r()` (`u8g2gl_clock` computes `epoch_seconds_ % 86400` without TZ/DST conversion; returns `U8G2GL_TIME_UNKNOWN` if epoch `< 100000` or `localtime_r()` fails).
- `void tick(uint32_t currentMs, U8G2& display, uint8_t activeBrightness, uint16_t displayWidth, uint16_t displayHeight)`: Advances the state machine and updates `sys_clock_time`, `sys_clock_x`, `sys_clock_y`, and `sys_clock_size` on `ScreensaverScreenController` (`ui_screen_sys_screensaver`).

## 3-State Inactivity Policy & Bouncing Clock

1. **`Active`**: Normal brightness; `U8G2GLCarouselEngine` rotates active `IU8G2GLScreen` panels.
2. **`Dimmed`** (after `dimTimeout`): Reduces panel contrast to `dimLevel`, shows `ui_screen_sys_screensaver`, and steps the bouncing clock every `BOUNCE_INTERVAL_MS = 100` ms using bounding-box dimensions matching `screen_sys_screensaver.xml`.
3. **`Blanked`** (after `blankTimeout` when policy is `FullSleep`): Powers down / blanks the display panel until `resetActivity()` wakes it back to `Active`.

Legacy `/mod/display.json` configs containing `sleepTimeout` migrate automatically in schema v3 to `dimTimeout = sleepTimeout / 2` and `blankTimeout = sleepTimeout`.

## Display Sleep/Wake Events

Instead of the retired `IScreensaverAware` callback interface, modules subscribe to `EventBus` topics using captureless static callbacks:

- `U8G2GLDisplayEvents::DISPLAY_SLEEP` (`"display.sleep"`) — emitted when entering sleep/screensaver.
- `U8G2GLDisplayEvents::DISPLAY_WAKE` (`"display.wake"`) — emitted when returning to active state.

When `WITH_U8G2GL_INPUT` is defined, `ButtonModule` / `EncoderModule` events always call `resetActivity()` and swallow the waking event before forwarding subsequent inputs to `u8g2gl_dispatch()`.
