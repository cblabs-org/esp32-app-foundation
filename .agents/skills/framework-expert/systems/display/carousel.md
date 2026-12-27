# Carousel Engine (`U8G2GLCarouselEngine`)

[`U8G2GLCarouselEngine`](../../../../../modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp) manages the rotation of multiple declarative U8G2GL screens wrapped as [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) pointers. (It replaces the legacy `CarouselEngine` / `IDisplayBoard` removed in `PR-381`.)

## Core API

The engine exposes a runtime-mutable pool API:

- `void add(IU8G2GLScreen* screen)`: Registers a screen in the pool (null pointers and duplicates are ignored).
- `bool remove(IU8G2GLScreen* screen)`: Unregisters a screen from the pool.
- `void clear()`: Removes all screens and resets rotation state.
- `bool contains(IU8G2GLScreen* screen) const`: Checks whether a screen is already registered.
- `int screenCount() const`: Number of screens currently in the pool.
- `IU8G2GLScreen* getScreen(int index) const`: Returns a screen by index, or `nullptr` if out of bounds.
- `IU8G2GLScreen* currentScreen() const` / `int activeIndex() const`: Active screen pointer or index (`-1` if empty).
- `void show(IU8G2GLScreen* screen, unsigned long currentMs)`: Force-shows a specific pool screen and resets the rotation timer.
- `void nextScreen(unsigned long currentMs)`: Advances immediately to the next screen (bypasses `canAdvance()`).
- `void previousScreen(unsigned long currentMs)`: Moves immediately to the previous screen (bypasses `canAdvance()`).
- `void suspend()` / `void resume()` / `bool isSuspended() const`: Globally pauses/resumes auto-rotation.
- `void setInterval(unsigned long ms)` / `unsigned long getInterval() const`: Rotation interval (default `8000` ms).
- `void setMaxHoldMs(unsigned long ms)` / `unsigned long getMaxHoldMs() const`: Bounded hold ceiling beyond interval for `canAdvance()` defers (default `30000` ms).
- `void tick(unsigned long currentMs)`: Evicts expired screens every tick and rotates when the interval elapses.

## Screen Pool & Registration

Modules or app code register [`IU8G2GLScreen`](../../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers (or lightweight `U8G2GLScreenAdapter` wrappers around generated `u8g2gl_screen*` handles) on `U8G2GLDisplayModule::getCarousel()`:

```cpp
// In setup() after display initialization:
display.getCarousel().add(&weatherScreen);
```

## Rotation Timing

Auto-rotation is driven by `U8G2GLDisplayModule::tick()` calling `tick(currentMs)` on `_carousel`.

1. **Eviction First**: Every tick polls `isExpired()` on pool screens and evicts any that return `true`.
2. **Rotation Interval**: Default `DEFAULT_INTERVAL_MS = 8000` ms, configurable via `setInterval()` or `/mod/display.json` (`rotationInterval`).
3. **Transition**: Calls `onDeactivate()` on the outgoing screen, advances index, calls `onActivate()` on the incoming screen, and resets the rotation timer.

### Bounded Hold: `canAdvance()`

Once the rotation interval elapses, the engine queries the active screen's `canAdvance()`:

- Returning `true` (the default) rotates normally.
- Returning `false` defers rotation while a multi-step view or animation completes; the engine re-checks each tick.
- Once elapsed time exceeds `getInterval() + getMaxHoldMs()` (`DEFAULT_MAX_HOLD_MS = 30000`), the engine forces rotation and logs a warning so a screen cannot wedge the display.
- Eviction (`isExpired()`) is unaffected by holds.

### Screen Eviction (Expiry)

- **Permanent screens** (e.g. `DiagnosticsScreen`, `WeatherScreenController`): Return `false` from `isExpired()`.
- **Transient screens** (e.g. `BootScreenController`, `OtaProgressScreenController`, `ErrorScreenController`): Return `true` when complete/dismissed so the engine evicts them cleanly.
