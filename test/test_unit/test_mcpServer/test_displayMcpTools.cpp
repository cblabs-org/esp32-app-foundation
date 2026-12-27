/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_mcpServer/test_displayMcpTools.cpp
 * Description: GoogleTest unit-test suite for U8G2GLDisplayModule's MCP tool
 *              contributions. Validates that registerMCPTools() registers
 *              display_status (read-safe) and display_control (mutating) tools
 *              against the real U8G2GLDisplayModule (under UNIT_TEST, capture
 *              and DisplayServiceHelper common fields are excluded).
 */

#ifdef WITH_DISPLAY_U8G2GL
#include <gtest/gtest.h>
#include <ArduinoJson.h>
#include <functional>
#include <memory>

#include "MCPToolRegistry.hpp"
#include "U8G2GLDisplay.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

} // namespace

// =============================================================================
// Mock IU8G2GLScreen — minimal concrete screen for carousel state tests
// =============================================================================

/** @brief Minimal IU8G2GLScreen mock for verifying display_status carousel output. */
class DisplayMcpMockScreen : public IU8G2GLScreen {
public:
    const char* name = "MockScreen";

    u8g2gl_screen* screen() override { return nullptr; }
    const u8g2gl_screen* screen() const override { return nullptr; }
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return name; }
};

// =============================================================================
// Test Fixture: DisplayMcpToolsTest
// =============================================================================

/**
 * @brief Fixture creating a real U8G2GLDisplayModule (256x64 panel mode) +
 *        MCPToolRegistry and registering display MCP tools during SetUp().
 *
 * Because display_control enqueues mutations drained on tick() and
 * display_status reads the tick-synchronized _statusSnapshot, tests call
 * display->tick(s_nowMs) after control calls and direct carousel mutations.
 */
class DisplayMcpToolsTest : public ::testing::Test {
protected:
    std::unique_ptr<U8G2GLDisplayModule> display;
    MCPToolRegistry registry;

    void SetUp() override {
        s_nowMs = 1000;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();

        display = std::make_unique<U8G2GLDisplayModule>(nullptr, nullptr, &mockTick);
        display->begin();
        ASSERT_FALSE(display->isFaultMode());
        display->tick(s_nowMs);
        display->registerMCPTools(registry);
    }

    /**
     * @brief Invoke a registered tool by name with optional params setup.
     */
    JsonDocument callTool(const char* toolName,
                          std::function<void(JsonObject&)> paramSetup = nullptr) {
        const MCPToolEntry* tool = registry.findTool(toolName);
        JsonDocument resultDoc;
        if (!tool) return resultDoc;

        JsonDocument paramsDoc;
        JsonObject params = paramsDoc.to<JsonObject>();
        if (paramSetup) paramSetup(params);

        JsonObject result = resultDoc.to<JsonObject>();
        tool->handler(tool->context, params, result);
        return resultDoc;
    }
};

// =============================================================================
// Test Group: Tool Registration
// =============================================================================

/** Under UNIT_TEST, DisplayServiceHelper::registerCaptureTool is excluded (2 tools). */
TEST_F(DisplayMcpToolsTest, Registration_RegistersTwoToolsUnderUnitTest) {
    EXPECT_EQ(registry.size(), 2u);
}

/** display_status must be findable in the registry. */
TEST_F(DisplayMcpToolsTest, Registration_DisplayStatusExists) {
    EXPECT_NE(registry.findTool("display_status"), nullptr);
}

/** display_control must be findable in the registry. */
TEST_F(DisplayMcpToolsTest, Registration_DisplayControlExists) {
    EXPECT_NE(registry.findTool("display_control"), nullptr);
}

/** display_status must be tagged as non-mutating (read-safe). */
TEST_F(DisplayMcpToolsTest, Registration_DisplayStatusIsReadOnly) {
    const MCPToolEntry* tool = registry.findTool("display_status");
    ASSERT_NE(tool, nullptr);
    EXPECT_FALSE(tool->mutatesState);
}

/** display_control must be tagged as mutating. */
TEST_F(DisplayMcpToolsTest, Registration_DisplayControlMutates) {
    const MCPToolEntry* tool = registry.findTool("display_control");
    ASSERT_NE(tool, nullptr);
    EXPECT_TRUE(tool->mutatesState);
}

// =============================================================================
// Test Group: display_status — Response Structure
// =============================================================================

/** display_status must return a "flip" key. */
TEST_F(DisplayMcpToolsTest, Status_ContainsFlip) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["flip"].is<bool>());
}

/** display_status must return a "clockFontSize" key. */
TEST_F(DisplayMcpToolsTest, Status_ContainsClockFontSize) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["clockFontSize"].is<int>());
}

/** display_status must return a "targetFps" key. */
TEST_F(DisplayMcpToolsTest, Status_ContainsTargetFps) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["targetFps"].is<int>());
}

/** display_status must return an "activeBoard" key. */
TEST_F(DisplayMcpToolsTest, Status_ContainsActiveBoard) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["activeBoard"].is<const char*>());
}

/** display_status must return a "screensaver" sub-object. */
TEST_F(DisplayMcpToolsTest, Status_ContainsScreensaverObject) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["screensaver"].is<JsonObject>());
}

/** display_status screensaver must contain "enabled" boolean. */
TEST_F(DisplayMcpToolsTest, Status_ScreensaverContainsEnabled) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["enabled"].is<bool>());
}

/** display_status screensaver must contain a "state" string. */
TEST_F(DisplayMcpToolsTest, Status_ScreensaverContainsState) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["state"].is<const char*>());
}

/** display_status screensaver must contain "dimTimeout". */
TEST_F(DisplayMcpToolsTest, Status_ScreensaverContainsDimTimeout) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["dimTimeout"].is<unsigned long>());
}

/** display_status screensaver must contain "blankTimeout". */
TEST_F(DisplayMcpToolsTest, Status_ScreensaverContainsBlankTimeout) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["blankTimeout"].is<unsigned long>());
}

/** display_status must return a "carousel" sub-object. */
TEST_F(DisplayMcpToolsTest, Status_ContainsCarouselObject) {
    auto result = callTool("display_status");
    EXPECT_TRUE(result["carousel"].is<JsonObject>());
}

/** display_status carousel must contain "boardCount". */
TEST_F(DisplayMcpToolsTest, Status_CarouselContainsBoardCount) {
    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_TRUE(car["boardCount"].is<int>());
}

/** display_status carousel must contain "rotationInterval". */
TEST_F(DisplayMcpToolsTest, Status_CarouselContainsRotationInterval) {
    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_TRUE(car["rotationInterval"].is<unsigned long>());
}

/** display_status carousel must contain "suspended". */
TEST_F(DisplayMcpToolsTest, Status_CarouselContainsSuspended) {
    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_TRUE(car["suspended"].is<bool>());
}

// =============================================================================
// Test Group: display_status — Default Values
// =============================================================================

/** A fresh display module must report default brightness (255). */
TEST_F(DisplayMcpToolsTest, Status_DefaultBrightness_Is255) {
    EXPECT_EQ(display->getBrightness(), 255);
}

/** After begin(), activeBoard reports the boot screen (non-null). */
TEST_F(DisplayMcpToolsTest, Status_DefaultActiveBoard_IsBootOrNone) {
    auto result = callTool("display_status");
    const char* board = result["activeBoard"].as<const char*>();
    EXPECT_NE(board, nullptr);
    EXPECT_STREQ(board, "SYS: Boot");
}

/** A fresh display must report screensaver enabled by default. */
TEST_F(DisplayMcpToolsTest, Status_DefaultScreensaverEnabled) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["enabled"].as<bool>());
}

/** A fresh display must report screensaver state "active" (not dimmed/blanked). */
TEST_F(DisplayMcpToolsTest, Status_DefaultScreensaverState_IsActive) {
    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_STREQ(ss["state"].as<const char*>(), "active");
}

/** A fresh display must report zero carousel screens. */
TEST_F(DisplayMcpToolsTest, Status_DefaultCarouselBoardCount_IsZero) {
    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_EQ(car["boardCount"].as<int>(), 0);
}

/** A fresh display carousel must not be suspended. */
TEST_F(DisplayMcpToolsTest, Status_DefaultCarouselSuspended_IsFalse) {
    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_FALSE(car["suspended"].as<bool>());
}

// =============================================================================
// Test Group: display_status — Reflects Carousel State
// =============================================================================

/** display_status boardCount must reflect added carousel screens after tick(). */
TEST_F(DisplayMcpToolsTest, Status_CarouselBoardCount_ReflectsAddedBoards) {
    DisplayMcpMockScreen screenA;
    DisplayMcpMockScreen screenB;
    display->getCarousel().add(&screenA);
    display->getCarousel().add(&screenB);
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_EQ(car["boardCount"].as<int>(), 2);
}

/** display_status suspended must reflect carousel.suspend() after tick(). */
TEST_F(DisplayMcpToolsTest, Status_CarouselSuspended_ReflectsSuspend) {
    display->getCarousel().suspend();
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject car = result["carousel"];
    EXPECT_TRUE(car["suspended"].as<bool>());
}

// =============================================================================
// Test Group: display_control — Queued Mutations & Clamping
// =============================================================================

/** display_control with no params must return status "ok". */
TEST_F(DisplayMcpToolsTest, Control_EmptyParams_ReturnsOk) {
    auto result = callTool("display_control");
    EXPECT_STREQ(result["status"].as<const char*>(), "ok");
}

/** display_control screensaverEnabled=false must disable screensaver after tick(). */
TEST_F(DisplayMcpToolsTest, Control_DisableScreensaver_UpdatesStatus) {
    callTool("display_control", [](JsonObject& p) {
        p["screensaverEnabled"] = false;
    });
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_FALSE(ss["enabled"].as<bool>());
}

/** display_control screensaverEnabled=true must re-enable screensaver after tick(). */
TEST_F(DisplayMcpToolsTest, Control_EnableScreensaver_UpdatesStatus) {
    callTool("display_control", [](JsonObject& p) {
        p["screensaverEnabled"] = false;
    });
    display->tick(s_nowMs);
    callTool("display_control", [](JsonObject& p) {
        p["screensaverEnabled"] = true;
    });
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_TRUE(ss["enabled"].as<bool>());
}

/** display_control dimTimeout must update the screensaver dim timeout after tick(). */
TEST_F(DisplayMcpToolsTest, Control_SetDimTimeout_UpdatesStatus) {
    callTool("display_control", [](JsonObject& p) {
        p["dimTimeout"] = 60000UL;
    });
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_EQ(ss["dimTimeout"].as<unsigned long>(), 60000u);
}

/** display_control blankTimeout must update the screensaver blank timeout after tick(). */
TEST_F(DisplayMcpToolsTest, Control_SetBlankTimeout_UpdatesStatus) {
    callTool("display_control", [](JsonObject& p) {
        p["blankTimeout"] = 120000UL;
    });
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_EQ(ss["blankTimeout"].as<unsigned long>(), 120000u);
}

/** display_control must apply flip, clockFontSize, rotationInterval, and brightness clamping. */
TEST_F(DisplayMcpToolsTest, Control_FlipClockFontRotationAndBrightnessClamp) {
    callTool("display_control", [](JsonObject& p) {
        p["flip"] = true;
        p["clockFontSize"] = 0;
        p["rotationInterval"] = 15000UL;
        p["brightness"] = -10;
    });
    // Must remain unchanged until tick() drains the command queue.
    EXPECT_EQ(display->getBrightness(), 255);
    EXPECT_FALSE(display->getFlipScreen());

    display->tick(s_nowMs);

    EXPECT_EQ(display->getBrightness(), 0);
    auto lowResult = callTool("display_status");
    EXPECT_TRUE(lowResult["flip"].as<bool>());
    EXPECT_EQ(lowResult["clockFontSize"].as<int>(), 1);
    EXPECT_EQ(lowResult["carousel"]["rotationInterval"].as<unsigned long>(), 15000u);

    callTool("display_control", [](JsonObject& p) {
        p["flip"] = false;
        p["clockFontSize"] = 9;
        p["brightness"] = 999;
    });
    display->tick(s_nowMs);

    EXPECT_EQ(display->getBrightness(), 255);
    auto highResult = callTool("display_status");
    EXPECT_FALSE(highResult["flip"].as<bool>());
    EXPECT_EQ(highResult["clockFontSize"].as<int>(), 3);

    callTool("display_control", [](JsonObject& p) {
        p["brightness"] = 128;
        p["clockFontSize"] = 2;
    });
    display->tick(s_nowMs);

    EXPECT_EQ(display->getBrightness(), 128);
    auto midResult = callTool("display_status");
    EXPECT_EQ(midResult["clockFontSize"].as<int>(), 2);
}

/** display_control with multiple params must apply all at once after tick(). */
TEST_F(DisplayMcpToolsTest, Control_MultipleParams_AllApplied) {
    callTool("display_control", [](JsonObject& p) {
        p["screensaverEnabled"] = false;
        p["dimTimeout"] = 30000UL;
        p["blankTimeout"] = 90000UL;
    });
    display->tick(s_nowMs);

    auto result = callTool("display_status");
    JsonObject ss = result["screensaver"];
    EXPECT_FALSE(ss["enabled"].as<bool>());
    EXPECT_EQ(ss["dimTimeout"].as<unsigned long>(), 30000u);
    EXPECT_EQ(ss["blankTimeout"].as<unsigned long>(), 90000u);
}

/** display_control action=sleep then action=wake drives screensaver state via tick(). */
TEST_F(DisplayMcpToolsTest, Control_SleepAndWakeActions_TransitionScreensaverState) {
    auto sleepRes = callTool("display_control", [](JsonObject& p) {
        p["action"] = "sleep";
    });
    EXPECT_STREQ(sleepRes["status"].as<const char*>(), "ok");

    display->tick(s_nowMs);
    EXPECT_STREQ(callTool("display_status")["screensaver"]["state"].as<const char*>(), "dimmed");

    display->tick(s_nowMs);
    EXPECT_STREQ(callTool("display_status")["screensaver"]["state"].as<const char*>(), "blanked");

    auto wakeRes = callTool("display_control", [](JsonObject& p) {
        p["action"] = "wake";
    });
    EXPECT_STREQ(wakeRes["status"].as<const char*>(), "ok");

    display->tick(s_nowMs);
    EXPECT_STREQ(callTool("display_status")["screensaver"]["state"].as<const char*>(), "active");
}

/** display_status must expose default screensaverPolicy and screensaver.policy ("FullSleep"). */
TEST_F(DisplayMcpToolsTest, Status_DefaultScreensaverPolicy_IsFullSleep) {
    auto result = callTool("display_status");
    EXPECT_STREQ(result["screensaverPolicy"].as<const char*>(), "FullSleep");
    EXPECT_STREQ(result["screensaver"]["policy"].as<const char*>(), "FullSleep");
}

/** display_control screensaverPolicy updates status and ignores invalid policy strings safely. */
TEST_F(DisplayMcpToolsTest, Control_ScreensaverPolicy_UpdatesAndIgnoresInvalid) {
    auto resDim = callTool("display_control", [](JsonObject& p) {
        p["screensaverPolicy"] = "DimOnly";
    });
    EXPECT_STREQ(resDim["status"].as<const char*>(), "ok");
    display->tick(s_nowMs);

    auto statusDim = callTool("display_status");
    EXPECT_STREQ(statusDim["screensaverPolicy"].as<const char*>(), "DimOnly");
    EXPECT_STREQ(statusDim["screensaver"]["policy"].as<const char*>(), "DimOnly");
    EXPECT_EQ(display->getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::DimOnly);

    // Invalid policy string must be ignored safely without mutating current policy.
    auto resInvalid = callTool("display_control", [](JsonObject& p) {
        p["screensaverPolicy"] = "InvalidPolicy";
    });
    EXPECT_STREQ(resInvalid["status"].as<const char*>(), "ok");
    display->tick(s_nowMs);

    auto statusAfterInvalid = callTool("display_status");
    EXPECT_STREQ(statusAfterInvalid["screensaverPolicy"].as<const char*>(), "DimOnly");
    EXPECT_STREQ(statusAfterInvalid["screensaver"]["policy"].as<const char*>(), "DimOnly");
    EXPECT_EQ(display->getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::DimOnly);

    // Switching back to FullSleep updates both fields cleanly.
    auto resFull = callTool("display_control", [](JsonObject& p) {
        p["screensaverPolicy"] = "FullSleep";
    });
    EXPECT_STREQ(resFull["status"].as<const char*>(), "ok");
    display->tick(s_nowMs);

    auto statusFull = callTool("display_status");
    EXPECT_STREQ(statusFull["screensaverPolicy"].as<const char*>(), "FullSleep");
    EXPECT_STREQ(statusFull["screensaver"]["policy"].as<const char*>(), "FullSleep");
    EXPECT_EQ(display->getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::FullSleep);
}
#endif
