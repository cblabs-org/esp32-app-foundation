# App Developer Quickstart: Building a Custom Application

This guide walks you through building an application (like a weather station or sensor dashboard) on the ESP32 App Foundation. The framework uses a **Progressive Capability Model** — your module starts simple and gains capabilities by inheriting from specific interfaces.

> **Before you start**: Read the [Embedded Safety Constraints](../embedded-safety/memory-rules.md) to understand critical rules around memory allocation and thread safety.

## Step 1: Author Your `board.h`

The framework ships with stock boards (e.g. `esp32dev`, `esp32s3nano`), but these are just **reference implementations**. Consumer applications should always **author their own `board.h`** using `hardware/_TEMPLATE/board.h` as a starting point. This is the normal workflow, not an advanced override. Your custom board header is the single source of truth for all your pins.

## Step 2: The Basic Module Template

Every app starts as a basic module registered with the `Application` instance. There is no base `IModule` class. A module is defined by the interfaces it implements. Start with `ITickable` for periodic logic, then add more interfaces as your module's capabilities grow.

```cpp
#pragma once
#include "AppFoundation.h"

class MyApp : public ITickable {
public:
    void tick(uint32_t currentMillis) override {
        // Your periodic logic here
    }
};
```
*Next, register it in `src/main.cpp`:*
```cpp
Application app;
MyApp myApp;

void setup() {
    app.registerModule(&myApp);
    FrameworkConfig config;
    app.begin(config);
}

void loop() { app.tick(); }
```
*Read more: [Registration & Boot Sequence](../references/registration.md)*

## Step 3: Adding a Background Loop (`ITickable`)

To poll sensors or manage state, add `ITickable`.

```cpp
class WeatherStation : public ITickable {
public:
    void tick(uint32_t currentMillis) override {
        // Called every cycle. MUST NOT block for > 10ms!
    }
};
```
*Reference:* [`../interfaces/tickable.md`](../interfaces/tickable.md)

## Step 4: Saving User Settings (`IConfigurable`)

If your app needs API keys or preferences, implement `IConfigurable`.

```cpp
class WeatherStation : public IConfigurable {
public:
    void serializeConfig(JsonObject& section) const override {
        section["apiKey"] = m_apiKey;
    }
    void applyConfig(const JsonObject& section) override {
        m_apiKey = section["apiKey"] | "";
    }
};
```
*Reference:* [`../interfaces/configurable.md`](../interfaces/configurable.md)

## Step 5: Adding a Web UI (`IWebContributor`)

To let users view data or change settings on the portal, add a web tab.

```cpp
class WeatherStation : public IWebContributor {
public:
    void registerWebEndpoints(PsychicHttpServer* server) override {
        server->on("/api/weather", HTTP_GET, [this](PsychicRequest* req) {
            return req->reply(200, "application/json", "{\"temp\": 22}");
        });
    }
};
```
*Reference:* [`../interfaces/web-contributor.md`](../interfaces/web-contributor.md)

> [!TIP]
> Use the project's design system for all portal styling — tokens, components, and the module-tab scaffold template. See `../../framework-portal-design/readme.md`.

## Step 6: Background Fetching (`IDataSource`)

For slow network requests (like fetching a forecast), use `IDataSource` to offload work to a FreeRTOS background task.

```cpp
class WeatherStation : public IDataSource {
public:
    UpdateStatus performUpdate() override {
        // Runs in a background thread. Safe to block!
        return fetchForecast() ? UpdateStatus::SUCCESS : UpdateStatus::FAILED;
    }
};
```
*Reference:* [`../interfaces/data-source.md`](../interfaces/data-source.md) | *Thread Safety:* [`../embedded-safety/thread-safety.md`](../embedded-safety/thread-safety.md)

## Step 7: Showing Data on the Screen (`IU8G2GLScreen` + U8G2GL XML)

To show a slide on the monochrome display carousel, define a declarative U8G2GL XML screen (`schema="1.0"`) under `uidesign/<target>/u8g2gl/screens/` bound to subjects in `globals.xml`, regenerate via `scripts/u8g2gl_generate.py`, and implement a thin `IU8G2GLScreen` controller that updates those subjects without heap allocation in `tick()`.

```cpp
class WeatherScreenController : public IU8G2GLScreen {
public:
    u8g2gl_screen* screen() override { return &ui_screen_weather; }
    const u8g2gl_screen* screen() const override { return &ui_screen_weather; }
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return "Weather"; }
    void tick(uint32_t currentMillis) override {
        // Drain atomic dirty flags and call ui_set_weather_*() only on changes
    }
};
// Register via display.getCarousel().add(&weatherScreen);
```
*Reference:* [`../systems/display/u8g2gl-display.md`](../systems/display/u8g2gl-display.md) | *System Guide:* [`../systems/display/custom-boards.md`](../systems/display/custom-boards.md) | *Migration from `IDisplayBoard`:* [`../interfaces/display-board.md`](../interfaces/display-board.md)

## Step 8: Publishing System Events (`EventBus`)

Broadcast your data to other modules (like a screen saver or rules engine) via the EventBus.

```cpp
struct WeatherData { float temperature; };
WeatherData data{22.5f};
app.getEventBus().publish("weather.updated", &data);
```
*System Guide:* [`../systems/event-bus/custom-topics.md`](../systems/event-bus/custom-topics.md)

## Include Discipline

Your application modules should include exactly **one** framework header:

```cpp
#include "AppFoundation.h"
```

**DO NOT:**
- Include individual interface headers (`interfaces/ITickable.hpp`, `interfaces/IWebContributor.hpp`)
- Include internal module headers (`KeyManager.hpp`, `EventBus.hpp`, `ConfigManager.hpp`)
- Use relative paths to framework headers (`../../include/AppFoundation.h`)
- Include headers that `AppFoundation.h` already re-exports

The `AppFoundation.h` facade re-exports all public interfaces, type definitions, and
module access patterns. Direct includes create coupling to internal header paths that
will break if the framework reorganizes its directory structure.

**Kernel modules** (inside `modules/`) may need internal headers — this rule applies
to **application-layer** code (your `src/` directory and sample apps).

## What to Read Next

Once your prototype is working, review these deep dives before shipping:
- **[Performance & Optimization](../performance/overview.md)**: Ensure your app fits within the constrained ESP32 heap.
- **[Replacing the Display](../systems/display/replacing-the-display.md)**: Using TFTs or e-ink instead of OLED.
- **[Coding Patterns & Style Guide](../coding-patterns/overview.md)**: Ensure your app structure aligns with the framework's house style.
- **[Design System](../../framework-portal-design/readme.md)**: Colour tokens, typography, spacing, and pre-built portal components.
- **[Audit System](../references/audit-module-guide.md)**: Add structured event auditing via `AUDIT()` / `WITH_AUDIT` and configure flash-persisted audit trails.

## Want a Structured Design Spec?

If you'd like to document your application design before locking in your
implementation — covering component breakdown, interface rationale, data flow,
constraints, and open questions — say **"create a design spec"** or
**"help me design my app"**.

The skill will guide you through a structured design session and produce a
`docs/design-spec.md` artefact for your project, informed by the full depth
of the framework's reference library. This is especially useful before
implementing `IDataSource`, `IWebContributor`, or OTA support, where getting
the design right up front saves significant rework.
