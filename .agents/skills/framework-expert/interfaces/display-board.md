# `IDisplayBoard` (Retired — Removed in `PR-381`)

> [!IMPORTANT]
> **`IDisplayBoard`, `IU8G2SystemScreens`, `modules/U8G2Display/`, and `-D WITH_DISPLAY_U8G2` have been removed.**
> This file is retained as a migration pointer so existing links do not break.

## Replacement Contract

Monochrome OLED UIs are now built declaratively with U8G2GL XML screens (`schema="0.7"`) driven by reactive subjects and thin [`IU8G2GLScreen`](../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) controllers inside `U8G2GLDisplayModule` (`-D WITH_DISPLAY_U8G2GL`).

| Retired Symbol | Replacement |
|---|---|
| `IDisplayBoard` | [`IU8G2GLScreen`](../../../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) + declarative XML screen (`uidesign/<target>/u8g2gl/screens/`) |
| `U8G2DisplayModule` | [`U8G2GLDisplayModule`](../../../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp) |
| `IU8G2SystemScreens` | 8 contracted `ui_screen_sys_*` / `ui_screen_diagnostics` XML screens + `sys_*` / `diag_*` subjects |
| `CarouselEngine` | [`U8G2GLCarouselEngine`](../../../../modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp) |
| `-D WITH_DISPLAY_U8G2` | `-D WITH_DISPLAY_U8G2GL` (plus opt-in `-D WITH_U8G2GL_INPUT`) |

## Quick Migration

1. Define your screen layout in XML under `uidesign/<target>/u8g2gl/screens/` and bind widgets to subjects in `globals.xml`.
2. Regenerate via `U8G2GL_CLI=/path/to/cli.js python3 scripts/u8g2gl_generate.py`.
3. Implement `IU8G2GLScreen` (returning `u8g2gl_screen*`, `isExpired()`, `getScreenName()`, optional `canAdvance()`, `onActivate()`, `onDeactivate()`, `tick(uint32_t)`), updating subjects without heap allocation in `tick()`. See [`sample-app/src/WeatherScreenController.hpp`](../../../../sample-app/src/WeatherScreenController.hpp).
4. Add the screen pointer to `display.getCarousel().add(&screen)`.

## See Also

- [`../systems/display/u8g2gl-display.md`](../systems/display/u8g2gl-display.md) — Full `U8G2GLDisplayModule` reference
- [`../systems/display/carousel.md`](../systems/display/carousel.md) — `U8G2GLCarouselEngine` API & bounded `canAdvance()` hold
- [`../systems/display/custom-boards.md`](../systems/display/custom-boards.md) — Authoring declarative screens and `IU8G2GLScreen` controllers
