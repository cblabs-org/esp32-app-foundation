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
 *              (Display/Settings/Screenshot, NO Carousel in PR-380), and MCP
 *              tool registration.
 */

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <vector>

#include "U8G2GLDisplay/U8G2GLDisplay.hpp"
#include "MCPServer/MCPToolRegistry.hpp"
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

TEST_F(LifecycleTest, RegisterTabsExcludesCarouselInPR380) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    RecordingTabRegistry registry;
    display.registerTabs(registry);

    EXPECT_TRUE(registry.hasTab("Display"));
    EXPECT_TRUE(registry.hasTab("Settings"));
    EXPECT_TRUE(registry.hasTab("Screenshot"));
    EXPECT_FALSE(registry.hasTab("Carousel"));
    EXPECT_EQ(registry.entries.size(), 3U);
}

TEST_F(LifecycleTest, RegisterMCPToolsPublishesStatusAndControl) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    EXPECT_NE(registry.findTool("display_status"), nullptr);
    EXPECT_NE(registry.findTool("display_control"), nullptr);
}
