# ADR: Standalone U8G2GL Display Integration & Legacy Cutover

## Status

Accepted

## Context

The framework's original monochrome display module (`modules/U8G2Display/`, `U8G2DisplayModule`) coupled firmware layout, strings, icons, and boot/system screens directly to imperative U8g2 C++ draw calls behind `IDisplayBoard` and `IU8G2SystemScreens`. That architecture created four concrete problems:

1. **Imperative UI maintenance cost:** Adjusting layout, typography, or branding for 256×64 SSD1322 panels required hand-editing coordinate math across C++ board classes and duplicating font/state logic per consumer app.
2. **No designer workflow or host-verifiable panel contract:** Layout mismatches (wrong width, height, or rotation) could not be caught systematically against an exported target contract, and screens could not be authored declaratively in XML.
3. **Unbounded portal asset collisions:** `scripts/portalBuilder.py` enforces global basename uniqueness across all scanned web directories because each file generates a single C symbol and include guard. Keeping legacy `modules/U8G2Display/web/carousel.js` alongside a replacement module would trigger an immediate build failure.
4. **Flash headroom on 4 MB targets:** `esp32dev` and `esp32dev_ota` operate inside 1.5 MiB (`1,572,864 B`) OTA app slots, so any replacement display runtime had to preserve predictable flash/RAM budgets, zero overhead on LVGL targets, and zero overhead for optional input integration.

## Decision

Replace legacy `modules/U8G2Display/` with the standalone declarative [`U8G2GLDisplayModule`](../../../modules/U8G2GLDisplay/README.md) (`modules/U8G2GLDisplay/`), executing an in-place cutover from `WITH_DISPLAY_U8G2` to `WITH_DISPLAY_U8G2GL` across the framework, `sample-app`, `template-app`, CI, and documentation.

### 1. Upstream Pin & Runtime Contract

- Pin `u8g2gl` using the **full 40-character commit SHA** (GitHub shallow fetches reject short SHAs):
  `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`
- Runtime version: `0.29.8` (MIT license), dependency `olikraus/U8g2 ^2.36.18`, schema `0.7`.
- Generator version note: pinned upstream CLI `0.47.12`; local CLI `0.47.18` used to regenerate the checked-in `generated/` files in `PR-383` (runtime floor `0.29.8`, schema `0.7`, zero `runtime/` diff from pinned upstream `#f1882b87`).

### 2. In-Place `WITH_DISPLAY_U8G2GL` Rename & Compile-Time Guards

- Rename the hardware availability flag in place from `WITH_DISPLAY_U8G2` to `WITH_DISPLAY_U8G2GL` on all dot-matrix PlatformIO environments rather than introducing parallel `*_u8g2gl` environments.
- Enforce two fail-loud `#error` guards in [`hardware/_common/board_contract.h`](../../../hardware/_common/board_contract.h):
  - `#ifdef WITH_DISPLAY_U8G2` → `#error` instructing consumers to migrate to `WITH_DISPLAY_U8G2GL`, U8G2GL XML, and `IU8G2GLScreen`.
  - `#if defined(WITH_DISPLAY_U8G2GL) && defined(WITH_DISPLAY_LVGL)` → `#error` enforcing mutual exclusion of display drivers per environment.

### 3. Standalone 6-Interface Module & Single `ui_` Namespace (`U8G2GLUI`)

- `U8G2GLDisplayModule` implements 6 framework interfaces: `ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`, `IDisplayModule` (inheriting `IBootReporter` / `IStatusReporter`), and `IOtaMaintenanceModule`.
- `modules/U8G2GLDisplay/library.json` declares `"name": "U8G2GLUI"`, resolved from each consumer environment's `lib_extra_dirs` (for example, `sample-app` points to its own `uidesign/ssd1322-256x64`; `template-app` points to `../uidesign/ssd1322-256x64`).
- All 8 contracted framework screens (`screen_sys_boot`, `screen_sys_configuring`, `screen_sys_wifi_wizard`, `screen_sys_ota`, `screen_sys_error`, `screen_sys_gate_helper`, `screen_sys_screensaver`, `screen_diagnostics`) and 31 subjects (27 `sys_*` + 4 `diag_*`) share a single `ui_` namespace with static generated buffers.
- `ui.hpp` is always included first so `u8g2gl_generated_config.h` precedes runtime capacity defaults.

### 4. Zero SCons `AddBuildMiddleware` & `portalBuilder.py` Basename Rule

- **No SCons `AddBuildMiddleware`:** Starting in `u8g2gl` runtime `0.29.8+`, committed `generated/` sources own `ui_binding_pool` via `u8g2gl_set_binding_pool()`. Forced header injection and build middleware are unnecessary.
- **Thin codegen wrapper:** [`scripts/u8g2gl_generate.py`](../../../scripts/u8g2gl_generate.py) provides an optional thin wrapper (`U8G2GL_CLI` env var or `custom_u8g2gl_cli` option; committed `generated/` is used untouched when unconfigured, and `--check` verifies freshness without mutating outputs).
- **Atomic portal asset move:** Because `scripts/portalBuilder.py` enforces global basename uniqueness across all scanned web directories to avoid C symbol / include-guard ODR clashes, `modules/U8G2GLDisplay/web/carousel.js` moved atomically with the deletion of `modules/U8G2Display/` in `PR-381`.

### 5. Fault Fallback, Schema v3, Clock TZ Fix, & Tear-Free Capture

- **`U8G2GLFaultScreen`:** The sole direct-U8G2 code-drawn fallback, activated strictly when `!ui_display_matches(_u8g2)` (panel size or rotation mismatch against `U8G2GL_TARGET_WIDTH`, `U8G2GL_TARGET_HEIGHT`, `U8G2GL_TARGET_ROTATION`).
- **Config schema v3:** Namespace `"display"` stores `brightness`, `flip`, `screensaverEnabled`, `dimTimeout`, `blankTimeout`, `rotationInterval`, `targetFps`, and `clockFontSize`. Legacy `sleepTimeout` falls back cleanly (`dimTimeout = sleepTimeout / 2`, `blankTimeout = sleepTimeout`).
- **Timezone-corrected screensaver clock:** `u8g2gl_clock` computes `epoch_seconds_ % 86400` without TZ/DST conversion, so `U8G2GLScreensaverController::computeLocalDaySeconds()` applies `localtime_r()` before updating `sys_clock_time`.
- **Tear-free 2 KiB snapshot capture:** `_frameSnapshot` caches the 1bpp U8g2 tile buffer (`2,048 B` / `2 KiB` on 256×64 SSD1322) under `_frameSnapshotMutex`, copied before `PngWriter::writeGrayscale1bppFromTiles()` encodes PNG on `png_worker` (`DeepStackExecutor`). `captureStoredPNG()` streams `PngWriter::writeGrayscale1bppFromTiles()` directly under `_frameSnapshotMutex` (0 B heap, ~40 B stack, no 2 KiB copy), enabling tear-free `/api/display/screenshot` and MCP `capture_display` on zero-PSRAM boards (`esp32dev`) when PSRAM-only `DeepStackExecutor` is unavailable, while remaining safe on the 8 KiB `BOARD_HTTP_STACK_SIZE` `httpd` stack.

### 6. Opt-In Zero-Overhead Input Wiring (`WITH_U8G2GL_INPUT`)

- Guard `ButtonModule` (`"button.click"`, `"button.long_press"`) and `EncoderModule` (`"encoder.rotate"`) EventBus subscriptions strictly behind `#ifdef WITH_U8G2GL_INPUT`.
- Defer events into a bounded, mutex-protected zero-heap `std::array` FIFO (`MAX_PENDING_INPUT_EVENTS = 16`, `MAX_ENCODER_STEPS_PER_EVENT = 16`) drained on `tick()`, calling `u8g2gl_dispatch()` directly (generated `ui_dispatch()` is emitted only when a UI defines a focus ring or `<event_cb>` and wraps `return u8g2gl_dispatch(event);`).
- Always reset the screensaver inactivity timer on non-empty input, **swallow** the waking event when `_screensaver.isActive()`, and discard queued input while `_faultMode` is true.
- Leave zero fields, includes, subscriptions, or `u8g2gl_dispatch()` references compiled when `WITH_U8G2GL_INPUT` is undefined. Default `[env:native]` leaves `WITH_U8G2GL_INPUT` undefined for zero-overhead parity, while CI (`native-tests` job in `.github/workflows/ci.yml`) additionally compiles and runs `test_u8g2gl_input.cpp` with `-DWITH_U8G2GL_INPUT` on the host.

### 7. Breaking SemVer Impact & `esp32dev_all_on` Log Ceiling

- Removing `modules/U8G2Display/`, `IDisplayBoard`, `IU8G2SystemScreens`, and `WITH_DISPLAY_U8G2` is a **breaking SemVer change** requiring downstream migration when tagged for release:
  1. Replace `-D WITH_DISPLAY_U8G2` with `-D WITH_DISPLAY_U8G2GL` and replace `U8G2Display` in `lib_deps` with `U8G2GLDisplay` + pinned `u8g2gl` (`#f1882b87f2130c83ea78afe9b7428ec49813d73a`).
  2. Supply a `U8G2GLUI` directory in `lib_extra_dirs` (reuse `uidesign/ssd1322-256x64` or author custom XML screens in the single `ui_` namespace).
  3. Port custom `IDisplayBoard` implementations to `IU8G2GLScreen` / `U8G2GLScreenAdapter`.
  4. Migrate `display` configs if relying on custom `sleepTimeout` behavior (automatic fallback remains supported).
  5. Opt in to `-D WITH_U8G2GL_INPUT` only when hardware buttons or rotary encoders should drive `u8g2gl_dispatch()`.
- For the compile-only `sample-app esp32dev_all_on` environment (which overflowed at `1,585,155 B` / `100.8%` under `INFO` logs), `sample-app/sdkconfig.defaults.esp32dev_all_on` lowers the ESP-IDF log ceiling from `INFO` (3) to `WARN` (2), bringing it to `1,550,711 B` (`98.6%`) in `PR-381`, `1,547,535 B` (`98.4%`) in `PR-383`, and `1,551,583 B` (`98.7%`, `20.4 KiB` free on `.bin`) in `PR-384` with Unicode re-enabled for `°C`/`°F`. Production/default `sample-app` targets remain at `INFO` (3).

### 8. Flash Optimization Pass (`PR-383`)

Following the `PR-381`/`PR-382` cutover, `PR-383` reclaimed `-3,080 B` to `-5,128 B` (`-3.01 to -5.01 KiB` binary / `-3.08 to -5.13 KB` decimal) across all 6 rebuilt targets via three framework-side optimizations:

1. **Unlink `u8g2gl_scroll_label.cpp.o` via `long_mode="dots"`:** Changed `sys_error_message` (`screen_sys_error.xml`) and `sys_gate_help` (`screen_sys_gate_helper.xml`) from `long_mode="scroll"` to `long_mode="dots"` in both root and `sample-app` UI projects. Verified `u8g2gl_scroll_label.cpp.o` = `0 B` in `.text`/`.rodata`/`.data`/`.bss` (`0` symbols in `firmware.elf`).
2. **Switch `u8g2_font_helvR08_tf` → `u8g2_font_helvR08_tr` + ASCII `" | "` separator:** Updated both UI projects and `U8G2GLFaultScreen` from `_tf` (`2,180 B`) to `_tr` (`1,041 B`, saving `1,139 B`; `u8g2_font_helvR08_tf` = `0 B` / `0` symbols in `firmware.elf` and `0` linked sections in `firmware.map`), and switched `DiagnosticsScreen` from UTF-8 middle dot to ASCII `" | "`, while preserving `u8g2_font_helvB14_tf` (`3,681 B`) in `sample-app` for `°C`.
3. **Zero-heap fixed snapshot & control arrays:** Replaced `std::vector<BoardSnapshot>` (with `std::string`), `std::string activeBoard`, and `std::vector<PendingControlCommand>` in `U8G2GLDisplayModule` with bounded `std::array` and `char[32]` buffers (`MAX_SNAPSHOT_BOARDS = 16`, `BOARD_NAME_CAPACITY = 32`, `MAX_PENDING_CONTROL_COMMANDS = 16`), splitting compact `DisplayStatusSnapshot` from `_boardSnapshots` to conserve HTTP/MCP task stacks (`0` symbols for `std::vector<BoardSnapshot>` and `std::vector<PendingControlCommand>`; static `.bss` RAM `+1,088 B` to `+1,112 B` eliminating dynamic heap fragmentation). Also updated `_syncStatusSnapshot()` so `entry.isActive` checks `!_screensaver.isActive()`.

### 9. Hardware Correctness & Exemplar Pass (`PR-384`)

Live `esp32s3nano` hardware bench testing and adversarial review surfaced timing, SPI concurrency, Unicode, and layout issues fixed in `PR-384` without regressing the `PR-383` link-time invariants (`0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` on `root esp32dev` and `sample-app esp32dev`):

1. **Uniform 32-bit `uint32_t` monotonic timing & `screensaverPolicy`:** Converted monotonic millisecond timestamps across `U8G2GLScreensaverController`, `U8G2GLCarouselEngine`, `U8G2GLDisplay`, `SystemScreens`, and `DiagnosticsScreen` to `uint32_t` with wrap/skew-safe signed difference guards, atomic `_activityResetPending` latching inside `U8G2GLScreensaverController::tick()`, `blankTimeout == 0` ("Never") support, and end-to-end `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`) across config schema v3, REST, and MCP.
2. **Thread-safe deferred brightness route:** Added an optional `BrightnessCallback` hook on `DisplayServiceHelper::registerBrightnessRoute()` (preserving 1-arg backward compatibility for `LVGLDisplay`) so `POST /api/display/brightness` enqueues onto `U8G2GLDisplayModule`'s main-loop control queue instead of touching U8g2 SPI or LittleFS config on the 8 KiB `httpd` task.
3. **`sample-app` Unicode `°C`/`°F`, precondition cache, & zero-heap weather tick:** Removed `-DU8G2_WITHOUT_UNICODE` from `sample-app/platformio.ini` so `u8g2_font_helvB14_tf` renders real `°C`/`°F` via `drawUTF8()`; cached `std::atomic<bool> _hasApiKey` in `WeatherModule` so `PreconditionEngine` avoids per-tick LittleFS/JSON/AES-GCM thrash; added buffer-filling `copyUnits()` / `copyCondition()` overloads on `IWeatherDataProvider` for zero-heap `WeatherScreenController::tick()` plus RAII unsubscribe and `Mist`/`Fog`/`Haze` icon mapping; hardened `sample-app/src/main.cpp` `button.click` handling (wake-and-swallow, carousel suspension, wrap-safe timing, `#ifndef WITH_U8G2GL_INPUT` guard).
4. **XML glyph-box heights & diagnostics polish:** Adjusted vertical label heights in both root and `sample-app` UI XMLs so ascenders/descenders never clip under `setFontRefHeightAll()`, switched `screen_diagnostics.xml` to `long_mode="dots"`, formatted `WiFi.localIP()` octets directly into stack buffers in `DiagnosticsScreen`, fixed initial `< 1000 ms` refresh, and refreshed `diag_hostname` on tick.
5. **Exemplar split, functional fixes, & CI verification:** Split `U8G2GLDisplayWeb.cpp` and `U8G2GLDisplayMCP.cpp` out of `U8G2GLDisplay.cpp`, serialized `/api/display/status` into a stack buffer, honored `DisplayMessagePayload::durationMs` auto-expiry, preserved OTA failure reason text, synced `u8g2gl_set_active_screen()` before `_drainPendingInput()`, replaced `_pendingPreconditionUpdates` with a fixed bounded array, removed dead `DATA_SOURCE_HEALTH` subscription and redundant `vTaskDelay(1)`, wired `_bootLogo`, throttled `_syncStatusSnapshot()` via revision tracking, fixed `U8G2GLCarouselEngine` activation/eviction/overflow edge cases, deduplicated native U8g2 test stubs into `test/test_helpers/`, and added a `WITH_U8G2GL_INPUT` host test step to `.github/workflows/ci.yml`.

## Alternatives Considered

### Alternative 1: Pathway A Guest-Host / Hybrid `U8G2Display` Wrapper

Wrapping `u8g2gl` inside the legacy `U8G2DisplayModule` alongside `IDisplayBoard` and `IU8G2SystemScreens` was rejected because it preserved imperative drawing code, forced two competing screen models to coexist, risked `portalBuilder.py` asset collisions, and inflated flash usage on constrained 4 MB `esp32dev_ota` targets.

### Alternative 2: Parallel `*_u8g2gl` PlatformIO Environments

Adding duplicate `esp32dev_u8g2gl` / `esp32s3nano_u8g2gl` environments alongside legacy `U8G2Display` environments was rejected because it doubled CI build matrices, fragmented hardware testing, and left the deprecated path compiling indefinitely.

### Alternative 3: SCons `AddBuildMiddleware` Forced Header Injection

Injecting generated configuration headers globally via SCons `AddBuildMiddleware` was rejected because `u8g2gl` runtime `0.29.8+` natively owns `ui_binding_pool` via `u8g2gl_set_binding_pool()`, making compiler-flag mutation brittle across downstream Path B submodule builds and native host tests.

### Alternative 4: Dynamic Runtime Screen Allocation

Dynamically allocating screen widgets or multiple UI namespaces at runtime was rejected because ESP32 firmware avoids unnecessary heap fragmentation and the single `ui_` namespace keeps XML-generated state static, deterministic, and inspectable at link time.

## Consequences

- **Positive:** Declarative XML UI authoring with designer/host-render workflows, strict panel-contract verification (`ui_display_matches`), single `ui_` namespace with static buffers, tear-free 1bpp PNG snapshots, zero overhead on LVGL targets (`+32 B`) and when `WITH_U8G2GL_INPUT` is undefined, zero-heap fixed snapshot/control arrays (`PR-383`, reclaiming `-3.01 to -5.01 KiB` binary / `-3.08 to -5.13 KB` decimal flash vs `PR-381`), and removal of legacy imperative display board classes.
- **Negative / Breaking:** Consumers migrating from `U8G2DisplayModule` face a breaking SemVer change (`WITH_DISPLAY_U8G2` → `WITH_DISPLAY_U8G2GL`, `IDisplayBoard` → `IU8G2GLScreen`, `U8G2GLUI` dependency). Post-`PR-383`, U8G2GL adds `+15.6–18.5 KiB` binary (`+16.0–18.9 KB` decimal) of flash across INFO-level rebuilt targets (down from `+19.9–21.8 KiB` / `+20.3–22.3 KB` in `PR-381`) and `+1,088–1,112 B` static `.bss` RAM for zero-heap snapshot/control arrays, giving `esp32dev_ota` `87.5 KiB` free on `.bin` (`87.9 KiB` binary / `90.0 KB` decimal ELF free) while retaining the `WARN` log ceiling on the compile-only `sample-app esp32dev_all_on` target (`98.4%`, `24.3 KiB` free).
- **Testing coverage:** Default `[env:native]` leaves `WITH_U8G2GL_INPUT` undefined to assert zero-overhead parity, while CI (`native-tests` job in `.github/workflows/ci.yml`) additionally compiles and executes `test_u8g2gl_input.cpp` with `-DWITH_U8G2GL_INPUT` on the host.

## Measured Footprint (`PR-381` → `PR-383`)

Measured against Dec 20–23 legacy `U8G2Display` baselines across the 6 targets rebuilt in `PR-383`:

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
| root `crowpanel-128-rotary` | 1,947,743 B / 46.4% (66,068 B) | 1,947,775 B / 46.4% (66,068 B) | +32 B | `PR-381` baseline; LVGL target |
| `sample-app esp32s3nano_ble` | 1,803,847 B / 43.0% (65,676 B) | 1,826,127 B / 43.5% (65,988 B) | +22,280 B (+21.8 KiB / +22.3 KB) | `PR-381` baseline; upper bound pre-`PR-383` |
| `tmp/pathb-smoke esp32dev` | — | 1,350,107 B / 85.8% (58,052 B) | — | `PR-381` baseline; matches `template-app esp32dev` |

**Delta range summary (`PR-383`):**
- **Reclamation vs `PR-381` (6 rebuilt targets):** `-3,080 B` (`root esp32dev_ota`) to `-5,128 B` (`root esp32dev`) = **`-3.01 to -5.01 KiB`** binary (`-3.08 to -5.13 KB` decimal); static `.bss` RAM `+1,088 B` to `+1,112 B`.
- **Updated delta vs legacy `U8G2Display` (INFO-level rebuilt U8G2GL targets):** `+15,952 B` (`root esp32dev`) to `+18,928 B` (`root esp32dev_ota`) = **`+15.6–18.5 KiB`** binary (`+16.0–18.9 KB` decimal).

### Measured Footprint (`PR-384` Final)

Verified via `pio_build` (`forceExecution: true`), `scripts/check_firmware_size.py`, and `xtensa-esp32-elf-nm` (`0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` on both `root esp32dev` and `sample-app esp32dev`):

| Project / Environment | `PR-384` ELF Flash (RAM) | `.bin` (`check_firmware_size.py`) | Notes |
|---|---|---|---|
| root `esp32dev` | `1,390,719 B` (`61,488 B` RAM) | `1,391,120 B` (`88.4%`, `177.5 KiB` free) | `0` symbols: `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, `u8g2gl_dispatch` |
| root `esp32dev_ota` | `1,486,927 B` (`68,408 B` RAM) | `1,487,328 B` (`94.6%`, `83.5 KiB` free) | 1.5 MiB OTA slot |
| root `esp32s3nano` | `1,420,579 B` (`63,756 B` RAM) | `1,420,976 B` (`33.9%`, `2,708.3 KiB` free) | 4 MiB app slot |
| root `crowpanel-128-rotary` | `1,947,811 B` (`66,068 B` RAM) | `1,948,208 B` (`46.4%`, `2,193.5 KiB` free) | LVGL target (unaffected) |
| `sample-app esp32dev` | `1,483,087 B` (`61,860 B` RAM) | `1,483,488 B` (`94.3%`, `87.3 KiB` free) | Unicode enabled (`°C`/`°F`); `0` scroll/helvR08_tf/dispatch symbols |
| `sample-app esp32dev_all_on` | `1,551,583 B` (`69,788 B` RAM) | `1,551,984 B` (`98.7%`, `20.4 KiB` free) | `WARN` ceiling, Unicode enabled |
| `sample-app esp32s3nano` | `1,498,859 B` (`64,244 B` RAM) | `1,499,264 B` (`35.7%`, `2,631.9 KiB` free) | Unicode enabled |
| `template-app esp32dev` | `1,350,443 B` (`59,964 B` RAM) | `1,350,848 B` (`85.9%`, `216.8 KiB` free) | Consumer template |

## Follow-Ups & Gates

- **Pre-merge human gate:** Physical hardware bench verification on `esp32s3nano` + `esp32dev` SSD1322 hardware following Tag → Build → Flash (`.agents/rules/03-versioning.md`).
- **Manual closure reminder:** Close superseded draft PR **`#292`** on GitHub manually (not closed autonomously in `local_git` mode).
- **Completed in `PR-384`:**
  - ~~Thread-safe brightness route (`PR-381` Audit R1 `NON-BLOCKING-2`)~~ — `DisplayServiceHelper::registerBrightnessRoute()` now supports an optional deferred `BrightnessCallback`, wired by `U8G2GLDisplayWeb.cpp` to enqueue onto the main-loop control queue.
  - ~~Remove obsolete doc-sample exemptions~~ — deleted the two legacy exemptions in `scripts/check_doc_cpp_samples.py` (`custom-branding.md:178`, `sample-app-walkthrough.md:602`).
  - ~~Refresh stale CI comment~~ — updated `.github/workflows/ci.yml` to reflect `98.7%` (`20.4 KiB` free with Unicode enabled).
  - ~~Update stale header comment~~ — updated `include/interfaces/IBootReporter.hpp`, `include/types/BootBranding.h`, and `include/utils/BufferStream.h` from `U8G2DisplayModule` to `U8G2GLDisplayModule`.
  - ~~Buffer-filling overloads on `IWeatherDataProvider`~~ — added `copyUnits()` / `copyCondition()` and converted `WeatherScreenController::tick()` to zero-heap formatting.
  - ~~Deduplicate shared native U8g2 test stubs~~ — consolidated into `test/test_helpers/u8g2_native_stubs.c` and `test/test_helpers/test_native_u8g2_hooks.h`.
  - ~~Unit tests for remaining display POST HTTP routes~~ — added coverage for `/api/display/flip`, `/sleep`, `/interval`, `/clockFontSize`, plus `DisplayServiceHelper` deferred brightness callback.
  - ~~CI `WITH_U8G2GL_INPUT` host test step~~ — added `Run WITH_U8G2GL_INPUT host unit tests` to `.github/workflows/ci.yml` (`native-tests` job).
