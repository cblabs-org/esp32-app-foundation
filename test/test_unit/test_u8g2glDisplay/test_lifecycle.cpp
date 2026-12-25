/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
 * Description: Interface conformance static_asserts, ui_display_matches() fault
 *              fallback vs matched 256x64 boot flow, web tab registration
 *              (Display/Settings/Screenshot/Carousel), and MCP tool
 *              registration and tick-drained control clamping.
 */

#include <gtest/gtest.h>
#include <ArduinoJson.h>

#include <functional>
#include <string>
#include <type_traits>
#include <vector>

#include "U8G2GLDisplay.hpp"
#include "MCPToolRegistry.hpp"
#include "test_native_u8g2_hooks.h"

static_assert(std::is_base_of_v<ITickable, U8G2GLDisplayModule>, "must implement ITickable");
static_assert(std::is_base_of_v<IConfigurable, U8G2GLDisplayModule>, "must implement IConfigurable");
static_assert(std::is_base_of_v<IWebContributor, U8G2GLDisplayModule>, "must implement IWebContributor");
static_assert(std::is_base_of_v<IMCPContributor, U8G2GLDisplayModule>, "must implement IMCPContributor");
static_assert(std::is_base_of_v<IDisplayModule, U8G2GLDisplayModule>, "must implement IDisplayModule");
static_assert(std::is_base_of_v<IOtaMaintenanceModule, U8G2GLDisplayModule>, "must implement IOtaMaintenanceModule");

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

class RecordingTabRegistry : public ITabRegistry {
public:
    struct Entry {
        std::string name;
        std::string parent;
        int order = 0;
        std::string script;
    };

    void addTab(const char* name,
                const char* parent = nullptr,
                int order = 100,
                const char* icon = nullptr,
                const char* script = nullptr) override {
        (void)icon;
        entries.push_back(Entry{
            name ? name : "",
            parent ? parent : "",
            order,
            script ? script : ""
        });
    }

    bool hasTab(const std::string& name) const {
        for (const auto& e : entries) {
            if (e.name == name) {
                return true;
            }
        }
        return false;
    }

    const Entry* findTab(const std::string& name) const {
        for (const auto& e : entries) {
            if (e.name == name) {
                return &e;
            }
        }
        return nullptr;
    }

    std::vector<Entry> entries;
};

class LifecycleTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 100;
        native_u8g2_reset_counters();
    }
    void TearDown() override {
        g_native_u8g2_use_256x64 = 1;
    }
};

} // namespace

TEST_F(LifecycleTest, MismatchedPanel128x64TriggersFaultScreen) {
    g_native_u8g2_use_256x64 = 0;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();

    EXPECT_TRUE(display.isFaultMode());
    EXPECT_TRUE(display.getFaultScreen().isActive());
    EXPECT_EQ(display.getDisplayWidth(), 128);
    EXPECT_EQ(display.getDisplayHeight(), 64);
    EXPECT_STREQ(display.getFaultScreen().getTitle(), "DISPLAY MISMATCH");
    EXPECT_GT(g_u8g2_send_buffer_count, 0U);
    EXPECT_EQ(display.getFrameSnapshotSize(), 16U * 8U * 8U);
}

TEST_F(LifecycleTest, MatchedPanel256x64RunsNormalBootFlowWithoutFault) {
    g_native_u8g2_use_256x64 = 1;

    BootBranding branding{};
    branding.appTitle = "UnitTest App";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.begin();

    EXPECT_FALSE(display.isFaultMode());
    EXPECT_FALSE(display.getFaultScreen().isActive());
    EXPECT_TRUE(display.isUiInitialized());
    EXPECT_EQ(display.getDisplayWidth(), 256);
    EXPECT_EQ(display.getDisplayHeight(), 64);
    EXPECT_EQ(display.visibleScreen(), &display.getBootScreen());
    EXPECT_TRUE(ui_display_matches(display.getU8g2()));
    EXPECT_EQ(display.getFrameSnapshotSize(), 32U * 8U * 8U);
}

TEST_F(LifecycleTest, RegisterTabsIncludesCarousel) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    RecordingTabRegistry registry;
    display.registerTabs(registry);

    EXPECT_TRUE(registry.hasTab("Display"));
    EXPECT_TRUE(registry.hasTab("Settings"));
    EXPECT_TRUE(registry.hasTab("Screenshot"));
    EXPECT_TRUE(registry.hasTab("Carousel"));
    EXPECT_EQ(registry.entries.size(), 4U);

    const auto* carouselTab = registry.findTab("Carousel");
    ASSERT_NE(carouselTab, nullptr);
    EXPECT_EQ(carouselTab->parent, "Display");
    EXPECT_EQ(carouselTab->order, 30);
    EXPECT_EQ(carouselTab->script, "/carousel.js");
}

TEST_F(LifecycleTest, RegisterMCPToolsPublishesStatusAndControl) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    EXPECT_NE(registry.findTool("display_status"), nullptr);
    EXPECT_NE(registry.findTool("display_control"), nullptr);
}

TEST_F(LifecycleTest, RegisterMCPToolsControlClampsAndDrainsOnTick) {
    g_native_u8g2_use_256x64 = 1;
    s_nowMs = 1000;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    auto invoke = [&](const char* name, std::function<void(JsonObject&)> setup = nullptr) {
        const MCPToolEntry* tool = registry.findTool(name);
        JsonDocument resultDoc;
        EXPECT_NE(tool, nullptr);
        if (!tool) {
            return resultDoc;
        }
        JsonDocument paramsDoc;
        JsonObject params = paramsDoc.to<JsonObject>();
        if (setup) {
            setup(params);
        }
        JsonObject result = resultDoc.to<JsonObject>();
        tool->handler(tool->context, params, result);
        return resultDoc;
    };

    // Low-side clamping and all configurable fields must enqueue, not mutate before tick().
    auto res1 = invoke("display_control", [](JsonObject& p) {
        p["brightness"] = -20;
        p["clockFontSize"] = 0;
        p["flip"] = true;
        p["rotationInterval"] = 12345UL;
        p["screensaverEnabled"] = false;
        p["dimTimeout"] = 55555UL;
        p["blankTimeout"] = 99999UL;
    });
    EXPECT_STREQ(res1["status"].as<const char*>(), "ok");
    EXPECT_EQ(display.getBrightness(), 255);
    EXPECT_FALSE(display.getFlipScreen());
    EXPECT_EQ(display.getClockFontSize(), 2);

    display.tick(s_nowMs);

    EXPECT_EQ(display.getBrightness(), 0);
    EXPECT_EQ(display.getClockFontSize(), 1);
    EXPECT_TRUE(display.getFlipScreen());
    EXPECT_EQ(display.getCarousel().getInterval(), 12345UL);
    EXPECT_FALSE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 55555UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 99999UL);

    auto status1 = invoke("display_status");
    EXPECT_TRUE(status1["flip"].as<bool>());
    EXPECT_EQ(status1["clockFontSize"].as<int>(), 1);
    EXPECT_EQ(status1["carousel"]["rotationInterval"].as<unsigned long>(), 12345UL);
    EXPECT_FALSE(status1["screensaver"]["enabled"].as<bool>());
    EXPECT_EQ(status1["screensaver"]["dimTimeout"].as<unsigned long>(), 55555UL);
    EXPECT_EQ(status1["screensaver"]["blankTimeout"].as<unsigned long>(), 99999UL);

    // High-side clamping + sleep action.
    auto res2 = invoke("display_control", [](JsonObject& p) {
        p["brightness"] = 999;
        p["clockFontSize"] = 9;
        p["screensaverEnabled"] = true;
        p["dimTimeout"] = 1000UL;
        p["blankTimeout"] = 2000UL;
        p["action"] = "sleep";
    });
    EXPECT_STREQ(res2["status"].as<const char*>(), "ok");

    // First tick drains forceTimeout() and enters dimmed; second tick enters blanked.
    display.tick(s_nowMs);
    EXPECT_EQ(display.getBrightness(), 255);
    EXPECT_EQ(display.getClockFontSize(), 3);
    EXPECT_TRUE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 1000UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 2000UL);
    EXPECT_TRUE(display.isDimmed());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "dimmed");

    display.tick(s_nowMs);
    EXPECT_TRUE(display.isSleeping());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "blanked");

    // Wake action resets inactivity on the next tick.
    auto res3 = invoke("display_control", [](JsonObject& p) {
        p["action"] = "wake";
    });
    EXPECT_STREQ(res3["status"].as<const char*>(), "ok");
    display.tick(s_nowMs);
    EXPECT_FALSE(display.isDimmed());
    EXPECT_FALSE(display.isSleeping());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "active");
}
