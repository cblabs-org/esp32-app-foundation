# Using Optional Modules

> ESP32 App Foundation (c) 2026 CB Labs
>
> Learn how to integrate platform-specific and feature-specific optional modules using the two-axis optionality model and explicit main.cpp composition pattern.

---

This guide explains how to work with **optional modules**: framework-level or application-level modules that add hardware-specific or feature-specific capabilities not every application needs. Because optional modules may depend on hardware SDKs or optional protocols (such as HomeAssistant MQTT), they follow a clean two-axis optionality model.

For the base module creation pattern, see [Creating a Module](creating-a-module.md).

---

## 1. What "Optional" Means & The Two-Axis Optionality Model

An **optional module** is any module (framework-level or application-level) that:

- Depends on hardware-specific libraries (SPI drivers, sensor SDKs, display controllers) or optional protocols (e.g., HomeAssistant MQTT)
- Is not required by every downstream application
- Can be excluded to reduce flash size, save RAM, or enable host-based unit testing (`native`)

### The Two-Axis Optionality Model

The framework governs optionality along two independent axes:

1. **Axis 1: Availability Flag (Compile-Time)** — Governed by preprocessor defines in `platformio.ini` (e.g., `-D WITH_HOMEASSISTANT`, `-D WITH_DISPLAY_U8G2GL`). When the flag is off, `#ifdef` guards exclude the module's headers and compilation units entirely, preserving binary flash and RAM space. Note that `hardware/_common/board_contract.h` fails compilation with `#error` if legacy `WITH_DISPLAY_U8G2` is defined, and enforces mutual exclusion between `WITH_DISPLAY_U8G2GL` and `WITH_DISPLAY_LVGL`.
2. **Axis 2: Explicit Composition (Registration)** — Framework optional modules (such as `HomeAssistantModule`) are no longer owned or hardcoded inside `Application`. Instead, they are explicitly instantiated and wired in `main.cpp` and registered via `app.registerModule()`, guarded by the feature flag.

This "honest `main.cpp` composition pattern" keeps `Application` decoupled as a core kernel hub, while making all optional dependencies explicit in the application entry point.

Examples in the framework include:
- **HomeAssistantModule** — MQTT discovery and telemetry reporting (guarded by `WITH_HOMEASSISTANT`)
- **U8G2GLDisplayModule** — Declarative monochrome OLED/LCD display module over U8G2 (guarded by `WITH_DISPLAY_U8G2GL`; optional input dispatch guarded by `WITH_U8G2GL_INPUT`)
- **LVGLDisplayModule** — Colour TFT display driver powered by LVGL v9.5 (guarded by `WITH_DISPLAY_LVGL`)
- **BLEManager** — Managed Bluetooth Low Energy peripheral and central stack for ESP32-S3 (guarded by `WITH_BLE`, see [Bluetooth Low Energy](bluetooth.md))

Optional modules are full framework citizens: they implement the same interfaces (`ITickable`, `IConfigurable`, `IWebContributor`, etc.) and are registered with the same `registerModule()` call.

---

## 2. The `#ifdef ESP_PLATFORM` Guard Pattern

### Why It Exists

The framework supports two build environments (see [Build System](build-system.md)):
- **Hardware environments** (`esp32dev`, `esp32s3nano`) — compile with the full Arduino + ESP-IDF toolchain
- **Native environment** (`native`) — compiles with the host CPU's C++ compiler for GoogleTest, without `ESP_PLATFORM` defined

Hardware-specific headers like `<U8g2lib.h>`, `<Wire.h>`, or `<SPI.h>` do not exist on the host machine. If your module `#include`s them unconditionally, the native build will fail to compile.

### How to Use It

Wrap all hardware-specific includes and member variables in `#ifdef ESP_PLATFORM` guards:

```cpp
#pragma once

#include "interfaces/ITickable.hpp"

// --- Hardware-only includes ---
#ifdef ESP_PLATFORM
#include <U8g2lib.h>
#include <ArduinoJson.h>
#endif

class MyDisplayModule : public ITickable {
public:
    void tick(uint32_t currentMillis) override;

private:
#ifdef ESP_PLATFORM
    // Hardware driver — only exists on target builds
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C _u8g2{U8G2_R0};
    const uint16_t _displayWidth  = _u8g2.getDisplayWidth();
    const uint16_t _displayHeight = _u8g2.getDisplayHeight();
#else
    // Native build defaults for test consistency
    const uint16_t _displayWidth  = 128;
    const uint16_t _displayHeight = 64;
#endif
};
```

### What Happens If You Forget

If you omit the guard:
1. `pio run -e native` will fail with "file not found" errors for hardware headers
2. All unit tests will be blocked from compiling
3. CI pipelines that run native tests will break

---

## 3. Display Module — Worked Example

The [U8G2GLDisplayModule](../../modules/U8G2GLDisplay/U8G2GLDisplay.hpp) is the most complex optional module in the framework. It demonstrates how a hardware-dependent module can implement six framework interfaces, drive declarative U8G2GL XML screens over U8G2, and expose sub-objects while remaining buildable in native unit tests.

> [!IMPORTANT]
> U8G2GL is a **replaceable reference implementation**, not a mandatory component. The framework's display architecture is designed so that downstream applications can swap to TFT, e-ink, or headless operation. See [Replacing the Display](#replacing-the-display) below.

### Interfaces Implemented

| Interface | Purpose |
|:---|:---|
| `IDisplayModule` | Unified display provider (extends `IBootReporter` / `IStatusReporter`) — geometry, brightness, PNG capture, boot/system state rendering |
| `ITickable` | Carousel rotation, screensaver state machine, dirty-gated `ui_handler()` rendering |
| `IConfigurable` | Persistent display settings (namespace: `"display"`, schema v3) |
| `IWebContributor` | REST API routes under `/api/display/*` and portal tabs (`Display`, `Settings`, `Screenshot`, `Carousel`) |
| `IMCPContributor` | `display_status` (read-safe), `display_control` (mutating), and `capture_display` (via `DisplayServiceHelper`) |
| `IOtaMaintenanceModule` | Tag admitting display UI during `BootMode::OtaMaintenance` |

### Tab Registration

The display module registers all its tabs (including sub-tabs) via `registerTabs()`:

```cpp no-compile
void U8G2GLDisplayModule::registerTabs(ITabRegistry& registry) {
    registry.addTab("Display", nullptr, 50, getTabIcon(), "/display.js");
    registry.addTab("Settings", "Display", 10);
    registry.addTab("Screenshot", "Display", 20);
    registry.addTab("Carousel", "Display", 30, nullptr, "/carousel.js");
}
```

Sub-tabs are declared in the same `registerTabs()` call by specifying a `parent` name. There is no need for separate stub classes or `registerModule()` calls for sub-tab registration — the `ITabRegistry` handles the hierarchy automatically.

### Two-Phase Hardware Bootstrap

The display uses a two-phase initialization pattern to show boot progress before the framework is fully initialized:

1. **Phase 1 — `bootstrapHardware()`:** Initializes the SPI bus, U8G2 driver, and `ui_init()`, checks `ui_display_matches(_u8g2)` (falling back to `U8G2GLFaultScreen` only on panel mismatch), and shows the boot splash screen with zero framework dependencies.
2. **Phase 2 — `begin(eventBus)`:** Completes framework integration by subscribing to EventBus topics (`ota.progress`, `display.message`, `app.configuring`, `app.running`, `precondition.health`, `data.source.health`) and transitioning to tick-driven rendering. Called *after* `app.begin()`.

### Hardware Guard in the Header

The display driver pins come from `board.h`, with compile-time guards handling hardware vs. native defaults:

```cpp no-compile
#if defined(PIN_DISPLAY_CS) && PIN_IS_VALID(PIN_DISPLAY_CS)
    U8G2_DISPLAY_TYPE _u8g2{
        U8G2_R0,
        static_cast<uint8_t>(PIN_DISPLAY_CS),
        static_cast<uint8_t>(PIN_DISPLAY_DC),
        PIN_IS_VALID(PIN_DISPLAY_RST) ? static_cast<uint8_t>(PIN_DISPLAY_RST) : static_cast<uint8_t>(U8X8_PIN_NONE)
    };
#else
    U8G2_DISPLAY_TYPE _u8g2{U8G2_R0};
#endif

    // Refreshed after _u8g2.begin() inside bootstrapHardware()/begin()
    uint16_t _displayWidth = _u8g2.getDisplayWidth();
    uint16_t _displayHeight = _u8g2.getDisplayHeight();
```

### Opt-In Input Dispatch (`WITH_U8G2GL_INPUT`)

Defining `-D WITH_U8G2GL_INPUT` enables deferred `EventBus` forwarding of `ButtonModule` / `EncoderModule` events into `u8g2gl_dispatch()` during `tick()` (leaving flash and RAM unchanged when omitted).

### The `IU8G2GLScreen` Interface

The [`IU8G2GLScreen`](../../modules/U8G2GLDisplay/IU8G2GLScreen.hpp) interface defines the contract for any screen controller (or `U8G2GLScreenAdapter` wrapper) that participates in `U8G2GLCarouselEngine` rotation or modal display.

```cpp no-compile
class IU8G2GLScreen {
public:
    virtual ~IU8G2GLScreen() = default;
    virtual u8g2gl_screen* screen() = 0;
    virtual const u8g2gl_screen* screen() const = 0;
    virtual bool isExpired() const = 0;
    virtual bool canAdvance() const { return true; }
    virtual const char* getScreenName() const = 0;
    virtual void onActivate() {}
    virtual void onDeactivate() {}
    virtual void tick(uint32_t currentMillis) { (void)currentMillis; }
};
```

#### Full Lifecycle

`U8G2GLCarouselEngine` manages screen transitions through these lifecycle hooks (actual rendering runs declaratively through `ui_handler(_u8g2)`):

```mermaid
stateDiagram-v2
    [*] --> Registered: add()
    Registered --> Active: onActivate()
    Active --> Active: tick() → ui_handler()
    Active --> Inactive: onDeactivate()
    Inactive --> Active: onActivate()
    Active --> Evicted: isExpired() == true
    Inactive --> Evicted: isExpired() == true
    Evicted --> [*]
```

| Step | Method | Description |
|:---|:---|:---|
| 1 | `onActivate()` | Called when the screen becomes active. Flag immediate subject refresh or reset scroll state. |
| 2 | `tick(uint32_t currentMillis)` | Called periodically while active. Update bound UI subjects using stack buffers — no heap allocation or blocking I/O. |
| 3 | `canAdvance()` | Optional hold hook returning `false` to defer automatic carousel rotation (bounded by `maxHoldMs`). |
| 4 | `onDeactivate()` | Called when the screen ceases to be active (rotation or manual advance). |
| 5 | `isExpired()` | Polled every tick by the engine. Return `true` to evict transient screens from the pool. |

> [!NOTE]
> `tick()` executes synchronously on the main thread and MUST be fast. Do not perform blocking I/O or heap allocations during screen updates.

### `U8G2GLCarouselEngine` API

`U8G2GLCarouselEngine` orchestrates rotation of `IU8G2GLScreen*` controllers in the display content layer:

| Method | Description |
|:---|:---|
| `add(IU8G2GLScreen* screen)` | Register a screen in the pool (ignores nulls and duplicates) |
| `remove(IU8G2GLScreen* screen)` | Unregister a screen from the pool |
| `clear()` | Remove all screens and reset rotation state |
| `show(IU8G2GLScreen* screen, unsigned long currentMs)` | Force-show a registered screen and reset rotation timer |
| `nextScreen(unsigned long currentMs)` | Advance immediately (bypasses `canAdvance()`) |
| `previousScreen(unsigned long currentMs)` | Move back immediately (bypasses `canAdvance()`) |
| `suspend()` / `resume()` | Pause or resume automatic rotation |
| `setInterval(unsigned long ms)` / `setMaxHoldMs(unsigned long ms)` | Configure rotation interval and bounded hold ceiling |

In `main.cpp`, register screen controllers on the display module instance after `displayModule.begin(&app.getEventBus())`:

```cpp no-compile
displayModule.getCarousel().add(&myScreen);
```

### `U8G2GLScreensaverController`

`U8G2GLScreensaverController` manages the 3-state inactivity machine (`Active` → `Dimmed` → `Blanked`) to prevent OLED burn-in and drives bouncing clock subjects on `ui_screen_sys_screensaver`.

#### API

| Method | Description |
|:---|:---|
| `resetActivity()` | Reset inactivity timer to zero (call on any user interaction) |
| `forceTimeout()` | Force transition into screensaver immediately |
| `setEnabled(bool)` | Enable or disable inactivity dimming/blanking |
| `setDimTimeout(unsigned long ms)` | Configure idle timeout before dimming (default 150 s) |
| `setBlankTimeout(unsigned long ms)` | Configure idle timeout before blanking (default 300 s) |
| `setPolicy(U8G2GLScreensaverPolicy)` | Select `DimOnly` or `FullSleep` |
| `isActive()` / `isDimmed()` / `isBlanked()` | Query current power state |

#### Inactivity Policy

When idle time exceeds `dimTimeout`, the controller dims contrast and activates `ui_screen_sys_screensaver` with the bouncing clock. When `blankTimeout` elapses (under `FullSleep`), `U8G2GLDisplayModule`:
1. Calls U8G2 power-save mode (`setPowerSave(1)`)
2. Halts carousel rotation updates
3. Publishes `U8G2GLDisplayEvents::DISPLAY_SLEEP` (`"display.sleep"`) on `EventBus`

#### Display Sleep/Wake Events

Other modules react to display power transitions by subscribing to `U8G2GLDisplayEvents::DISPLAY_SLEEP` (`"display.sleep"`) and `U8G2GLDisplayEvents::DISPLAY_WAKE` (`"display.wake"`) on `EventBus` (see [Event Bus](event-bus.md)).

### 3.4 LVGL Display Module (Colour TFT & Hardware Adapters)

For full-colour TFT screens, the framework provides [LVGLDisplayModule](../../modules/LVGLDisplay/README.md) as a peer to `U8G2GLDisplayModule`. Powered by LVGL v9.5, it separates generic display lifecycle and framework interface implementation from board-specific hardware drivers using the [`ILVGLHardwareAdapter`](../../modules/LVGLDisplay/ILVGLHardwareAdapter.hpp) pattern.

#### Architecture Highlights

- **5 Framework Interfaces**: Implements `ITickable`, `IConfigurable`, `IStatusReporter`, `IWebContributor`, and `IMCPContributor`.
- **Hardware Isolation**: Display controllers, touch sensors, encoders, and backlight PWM are implemented in hardware adapters (such as the reference [`CrowPanel128Adapter`](../../adapters/lvgl/CrowPanel128Adapter.hpp)).
- **Two-Stage Boot Splash (D8)**: Displays a Stage-1 compiled-in boot logo during Phase 1 (`bootstrapHardware()`) before LittleFS or ConfigManager mount, and hands off to the LVGL Pro UI via `ui_init()`.
- **Asset Storage & 16 MB Requirement (D9)**: UI graphics and fonts are compiled directly into the binary (`rodata`), ensuring asset updates flow through standard firmware OTA without touching LittleFS config. Requires a minimum of **16 MB Flash memory** (`partitions.esp32s3nano.csv`).

For full details, see the [LVGLDisplayModule README](../../modules/LVGLDisplay/README.md) and [Adapter Authoring Guide](../../adapters/lvgl/README.md).

---

## 4. Adding Your Own Optional Module

Follow this recipe to create a new hardware-dependent module:

### Step 1 — Create Your Module Class

Implement the interfaces your module needs. See [Creating a Module](creating-a-module.md) for the base pattern.

```cpp
// modules/MySensor/MySensorModule.hpp
#pragma once

#include "interfaces/ITickable.hpp"
#include "interfaces/IDataSource.hpp"

#ifdef ESP_PLATFORM
#include <Wire.h>
#include "MySensorDriver.h"
#endif

class MySensorModule : public ITickable, public IDataSource {
public:
    void tick(uint32_t currentMillis) override;

    // IDataSource
    UpdateStatus  fetchUpdate(const FetchContext& ctx) override;
    uint32_t      getUpdateIntervalMs() const override { return 60000; }
    const char*   getSourceName() const override { return "my_sensor"; }
    PriorityTier  getPriorityTier() const override { return PriorityTier::Normal; }

private:
#ifdef ESP_PLATFORM
    MySensorDriver _driver;
#endif
    float _lastReading = 0.0f;
};
```

### Step 2 — Guard Hardware Code in the Implementation

Provide both real and no-op implementations:

```cpp
// modules/MySensor/MySensorModule.cpp
#include "MySensorModule.hpp"

void MySensorModule::tick(uint32_t currentMillis) {
    // Non-blocking periodic logic (works on both targets)
}

#ifdef ESP_PLATFORM
UpdateStatus MySensorModule::fetchUpdate() {
    // Real hardware read on the DataManager's FreeRTOS task
    _lastReading = _driver.readTemperature();
    return UpdateStatus::Success;
}
#else
UpdateStatus MySensorModule::fetchUpdate() {
    // No-op for native test builds
    return UpdateStatus::Success;
}
#endif
```

### Step 3 — Register in main.cpp

```cpp
#include "AppFoundation.h"
#include "myApp.hpp"

#ifdef ESP_PLATFORM
#include "MySensorModule.hpp"
MySensorModule sensor;
#endif

Application app;
MyApp myApp;

void setup() {
    app.registerModule(&myApp);

#ifdef ESP_PLATFORM
    app.registerModule(&sensor);
#endif

    FrameworkConfig config;
    app.begin(config);
}
```

> **Important:** The `#include` and global instantiation of the sensor module are *both* guarded. If you only guard the `registerModule()` call but not the `#include`, the native build will still fail because the hardware header is parsed.

### Framework Optional Module Example: HomeAssistantModule

Framework optional modules follow the exact same composition rules as custom modules. Rather than being owned inside `Application`, `HomeAssistantModule` is declared statically at file scope in `main.cpp`, wired with its kernel dependencies, and registered with `app.registerModule()` guarded by `#ifdef WITH_HOMEASSISTANT`:

```cpp
#include "AppFoundation.h"

static Application app;

#ifdef WITH_HOMEASSISTANT
#include "HomeAssistant.hpp"
static HomeAssistantModule haModule;
#endif

void setup() {
    // Basic framework setup
    app.getWifiManager().setDefaultHostname("esp32-foundation");

#ifdef WITH_HOMEASSISTANT
    // Inject core kernel dependencies before registering
    haModule.setKeyManager(&app.getKeyManager());
    haModule.setEventBus(&app.getEventBus());
    haModule.setConfigManager(&app.getConfigManager());
    haModule.setAppName(app.getAppName());
    haModule.setAppVersion(BUILD_VERSION);

    // Register the optional module with the framework hub
    app.registerModule(&haModule);
#endif

    FrameworkConfig config;
    app.begin(config);
}
```

### Framework Optional Module Example: BLEManager

`BLEManager` provides concurrent Peripheral (GATT server) and Central (client discovery and subscriptions) BLE capabilities for ESP32-S3 targets. It follows the same explicit composition pattern:

```cpp
#include "AppFoundation.h"

static Application app;

#ifdef WITH_BLE
#include "BLEManager/BLEManager.hpp"
static BLEManager bleManager;
#endif

void setup() {
    app.getWifiManager().setDefaultHostname("sensor-hub");

#ifdef WITH_BLE
    // Register custom service / client providers before app.begin()
    bleManager.registerServiceProvider(&myServiceProvider);
    bleManager.registerClientProvider(&myClientProvider);

    // Register BLEManager with the Application kernel hub
    app.registerModule(&bleManager);
#endif

    FrameworkConfig config;
    app.begin(config);

#ifdef WITH_BLE
    // Connect BLEManager to Application and EventBus
    bleManager.begin(app);
#endif
}
```

For full details on provider contracts, threading rules, and Wi-Fi/BLE coexistence, see [Bluetooth Low Energy](bluetooth.md).

### Framework Optional Module Example: `TimeManager` (NTP & DHCP Discovery)

`TimeManager` (`WITH_TIME`) follows the same static composition pattern across `src/main.cpp`, `sample-app/src/main.cpp`, and `template-app/src/main.cpp`. It requires **both** `ConfigManager` (Schema v2 fallback settings) and `EventBus` (to receive `"wifi.connected"` events without polling):

```cpp
#include "AppFoundation.h"

static Application app;

#ifdef WITH_TIME
#include "TimeManager.hpp"
#include "TimePreconditionContributor.hpp"
static TimeManager timeManager;
static TimePreconditionContributor timePrecondition{timeManager};
#endif

void setup() {
    app.getWifiManager().setDefaultHostname("esp32-foundation");

#ifdef WITH_TIME
    timeManager.setConfigManager(&app.getConfigManager());
    timeManager.setEventBus(&app.getEventBus());
    app.registerModule(&timeManager);
    app.registerModule(&timePrecondition);
#endif

    FrameworkConfig config;
    app.begin(config);

#ifdef WITH_TIME
    timeManager.begin();
#endif
}
```

**DHCP Option 42 & RFC 4833 Option 100/101 Architecture:**

- **DHCP NTP (RFC 2132 Option 42):** `TimeManager` enables `esp_sntp_servermode_dhcp` when `dhcpNtp` is `true` and dynamically re-populates cleared trailing SNTP slots with configured static fallback servers (`_ntpServer1`–`_ntpServer3`) when DHCP returns fewer than 3 servers or none.
- **DHCP Timezone (RFC 4833 Options 100 & 101):** [include/lwip_dhcp_tz_hooks.h](../../include/lwip_dhcp_tz_hooks.h) injects `LWIP_DHCP_OPTION_TZ_PCODE` (`100`) and `LWIP_DHCP_OPTION_TZ_TCODE` (`101`) into LwIP's Option 55 Parameter Request List. Because LwIP invokes `lwip_dhcp_on_extra_option()` on the TCPIP task thread, `TimeManager.cpp` stages the raw ASCII payload into a `portMUX_TYPE` spinlock-guarded fixed buffer and drains it safely on the main loop inside `TimeManager::tick()` via `lwip_dhcp_tz_take_pending()`.
- **Precedence, Streaming Lookup & Zero Flash Wear:** Option `100` (`PCode`, direct POSIX TZ rule) takes precedence over Option `101` (`TCode`, IANA name), which is resolved by streaming `/timezones.json` on LittleFS using fixed 256-byte stack buffers. Discovered DHCP NTP servers and timezones live strictly in RAM and **never** overwrite persisted fallback config in `/mod/time.json`.
- **Non-Goal — DHCP Option 2 Exclusion:** RFC 2132 Option 2 (`Time Offset`) supplies only a static UTC offset in seconds with no DST transition rules and is superseded by RFC 4833; it is intentionally **not** implemented.
- **REST Contract (`/api/time/config`):** `GET /api/time/config` returns both persisted fallback fields (`timezone`, `posix`, `ntpServer1..3`, `dhcpNtp`, `dhcpTz`) and runtime effective/DHCP telemetry (`activeTimezone`, `activePosix`, `dhcpNtpActive`, `dhcpNtpServers`, `dhcpTzActive`, `dhcpTzSource`, `configured`, `syncStatus`, `localTime`). `POST /api/time/config` updates persisted settings (`timezone`, `posix`, `ntpServer1..3`, `dhcpNtp`, `dhcpTz`) cleanly.

### Step 4 — Provide Native Build Stubs or Mocks

For unit testing, you have two options:

1. **Guard with `#else` blocks** (shown above) — provide a no-op implementation for each method that touches hardware.
2. **Create a mock class** — use GoogleTest's `gmock` to create a mock that can be injected during tests.

---

## 5. Developer Checklist

When creating optional modules:

- [ ] **Guard all hardware includes** with `#ifdef ESP_PLATFORM`
- [ ] **Guard hardware member variables** — provide native-build defaults for any values tests depend on
- [ ] **Guard the global instantiation** in `main.cpp` — both the `#include` and the variable declaration
- [ ] **Test the native build** — run `pio run -e native` to verify compilation succeeds
- [ ] **Follow the 10ms tick budget** — optional modules are still bound by the main-loop timing contract
- [ ] **Use `registerModule()`** — never manually register with individual subsystems; the universal API handles it

---

## 6. Replacing the Display

The framework is designed to allow complete replacement of the display hardware or running in headless mode without any display attached. U8G2GL and LVGL are reference implementations, not hard dependencies.

### The `IDisplayModule` Interface

Display hardware modules implement the `IDisplayModule` interface ([`IDisplayModule.hpp`](../../include/interfaces/IDisplayModule.hpp)), which provides a unified contract across display drivers for:
- **Geometry**: `getDisplayWidth()`, `getDisplayHeight()`
- **Brightness**: `setBrightness()`, `getBrightness()`
- **Screensaver / Power State**: `resetActivity()`, `isDimmed()`, `isSleeping()`
- **PNG Capture**: `capturePNG(Print& sink)`
- **System Lifecycle Display**: `showSystemState(const SystemDisplayParams& params)` (renders boot progress, errors, or configuration status screens)

Shared HTTP routes (`/api/display/brightness`, `/api/display/screenshot.png`) and remote MCP tools (`capture_display`) are provided across display implementations via `DisplayServiceHelper`.

### Native Rendering Paradigms

While `IDisplayModule` unifies hardware orchestration, brightness, power state management, screenshot capture, and system state overlays, low-level drawing paradigms remain native to the underlying graphics engine:
- Monochromatic OLEDs (`U8G2GLDisplayModule`) render declarative U8G2GL XML screens via `ui_handler(_u8g2)` over U8G2 (with `U8G2GLFaultScreen` as the sole direct-U8G2 fallback on `!ui_display_matches(_u8g2)`).
- Colour TFT displays (`LVGLDisplayModule`) build UI trees using LVGL (`lv_obj_t*`).

> [!IMPORTANT]
> The framework manages module lifecycle, brightness, power states, screenshots, and system overlays through `IDisplayModule`, but lower-level UI board/screen layout and component rendering remain native to the chosen graphics library.

### How to Implement a New Display Type

To support a custom display controller or alternative graphics engine:
1. Implement `IDisplayModule` alongside standard framework interfaces (`ITickable`, `IConfigurable`, `IWebContributor`, `IMCPContributor`).
2. Utilize `DisplayServiceHelper` to handle standard REST endpoints and MCP tool implementations (`capture_display`).
3. Instantiate your custom display module in `main.cpp` and register it with `app.registerModule(&myDisplay)`.

### Headless Operation

If the application requires no physical display:
1. Simply do not instantiate or register any `IDisplayModule` in `main.cpp`.
2. The framework gracefully operates in headless mode without a display module — core kernel services, web server, MQTT, and MCP continue functioning normally without requiring special dummy drivers or `#define HEADLESS_MODE` flags.
