/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_config.cpp
 * Description: IConfigurable unit tests for U8G2GLDisplayModule ("display"
 *              namespace, schema v3, 8-key round-trip, legacy sleepTimeout
 *              migration, targetFps and clockFontSize handling, resetConfig).
 */

#include <gtest/gtest.h>
#include <ArduinoJson.h>

#include "U8G2GLDisplay.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

class ConfigTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 0;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();
    }
};

} // namespace

TEST_F(ConfigTest, NamespaceAndSchemaVersion) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    EXPECT_STREQ(display.getConfigNamespace(), "display");
    EXPECT_EQ(display.getSchemaVersion(), 3);
}

TEST_F(ConfigTest, FullEightKeyRoundTrip) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument inDoc;
    JsonObject inObj = inDoc.to<JsonObject>();
    inObj["brightness"] = 180;
    inObj["flip"] = true;
    inObj["screensaverEnabled"] = false;
    inObj["dimTimeout"] = 45000UL;
    inObj["blankTimeout"] = 120000UL;
    inObj["rotationInterval"] = 12000UL;
    inObj["targetFps"] = 60;
    inObj["clockFontSize"] = 3;

    display.applyConfig(inObj);

    JsonDocument outDoc;
    JsonObject outObj = outDoc.to<JsonObject>();
    display.serializeConfig(outObj);

    EXPECT_EQ(outObj["brightness"].as<int>(), 180);
    EXPECT_TRUE(outObj["flip"].as<bool>());
    EXPECT_FALSE(outObj["screensaverEnabled"].as<bool>());
    EXPECT_EQ(outObj["dimTimeout"].as<unsigned long>(), 45000UL);
    EXPECT_EQ(outObj["blankTimeout"].as<unsigned long>(), 120000UL);
    EXPECT_EQ(outObj["rotationInterval"].as<unsigned long>(), 12000UL);
    EXPECT_EQ(outObj["targetFps"].as<int>(), 60);
    EXPECT_EQ(outObj["clockFontSize"].as<int>(), 3);
    EXPECT_EQ(display.getTargetFrameIntervalMs(), 1000UL / 60UL);
    EXPECT_EQ(g_u8g2_last_contrast, 180);
    EXPECT_EQ(g_u8g2_last_flip_mode, 1);
}

TEST_F(ConfigTest, LegacySleepTimeoutMigration) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();
    obj["sleepTimeout"] = 60000UL;

    display.applyConfig(obj);

    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 30000UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 60000UL);
}

TEST_F(ConfigTest, DimTimeoutTakesPrecedenceOverSleepTimeout) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();
    obj["dimTimeout"] = 20000UL;
    obj["blankTimeout"] = 90000UL;
    obj["sleepTimeout"] = 60000UL;

    display.applyConfig(obj);

    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 20000UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 90000UL);
}

TEST_F(ConfigTest, BlankTimeoutOnlyOverridePreserved) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();
    obj["blankTimeout"] = 90000UL;

    display.applyConfig(obj);

    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 90000UL);
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 150000UL);
}

TEST_F(ConfigTest, TargetFpsZeroMapsTo30AndSixtyRoundTrips) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();
    obj["targetFps"] = 0;
    display.applyConfig(obj);
    EXPECT_EQ(display.getTargetFps(), 30);
    EXPECT_EQ(display.getTargetFrameIntervalMs(), 1000UL / 30UL);

    obj["targetFps"] = 60;
    display.applyConfig(obj);
    EXPECT_EQ(display.getTargetFps(), 60);
    EXPECT_EQ(display.getTargetFrameIntervalMs(), 1000UL / 60UL);

    obj["targetFps"] = 120;
    display.applyConfig(obj);
    EXPECT_EQ(display.getTargetFps(), 60);
}

TEST_F(ConfigTest, ClockFontSizeClampedToOneThroughThree) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();

    obj["clockFontSize"] = 0;
    display.applyConfig(obj);
    EXPECT_EQ(display.getClockFontSize(), 1);

    obj["clockFontSize"] = 5;
    display.applyConfig(obj);
    EXPECT_EQ(display.getClockFontSize(), 3);

    display.setClockFontSize(2);
    EXPECT_EQ(display.getClockFontSize(), 2);
}

TEST_F(ConfigTest, ResetConfigRestoresFactoryDefaults) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();
    obj["brightness"] = 42;
    obj["flip"] = true;
    obj["screensaverEnabled"] = false;
    obj["dimTimeout"] = 1000UL;
    obj["blankTimeout"] = 2000UL;
    obj["rotationInterval"] = 3000UL;
    obj["targetFps"] = 10;
    obj["clockFontSize"] = 3;
    display.applyConfig(obj);

    display.resetConfig();

    EXPECT_EQ(display.getBrightness(), 255);
    EXPECT_FALSE(display.getFlipScreen());
    EXPECT_TRUE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 150000UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 300000UL);
    EXPECT_EQ(display.getCarousel().getInterval(), 8000UL);
    EXPECT_EQ(display.getTargetFps(), 30);
    EXPECT_EQ(display.getClockFontSize(), 2);
}

TEST_F(ConfigTest, ScreensaverPolicyConfigRoundTripAndDefaultFallback) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);

    // Missing screensaverPolicy key defaults to "FullSleep" (schema v3 backward compat).
    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["brightness"] = 128;
        display.applyConfig(inObj);
        EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::FullSleep);

        JsonDocument outDoc;
        JsonObject outObj = outDoc.to<JsonObject>();
        display.serializeConfig(outObj);
        EXPECT_STREQ(outObj["screensaverPolicy"].as<const char*>(), "FullSleep");
    }

    // "DimOnly" round-trips cleanly.
    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["screensaverPolicy"] = "DimOnly";
        display.applyConfig(inObj);
        EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::DimOnly);

        JsonDocument outDoc;
        JsonObject outObj = outDoc.to<JsonObject>();
        display.serializeConfig(outObj);
        EXPECT_STREQ(outObj["screensaverPolicy"].as<const char*>(), "DimOnly");
    }

    // "FullSleep" round-trips cleanly.
    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["screensaverPolicy"] = "FullSleep";
        display.applyConfig(inObj);
        EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::FullSleep);

        JsonDocument outDoc;
        JsonObject outObj = outDoc.to<JsonObject>();
        display.serializeConfig(outObj);
        EXPECT_STREQ(outObj["screensaverPolicy"].as<const char*>(), "FullSleep");
    }

    // resetConfig() restores "FullSleep".
    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["screensaverPolicy"] = "DimOnly";
        display.applyConfig(inObj);
        ASSERT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::DimOnly);

        display.resetConfig();
        EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::FullSleep);
    }

    // setSleepTimeout(60000) sets both dimTimeout == 30000 and blankTimeout == 60000.
    display.setSleepTimeout(60000);
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 30000U);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 60000U);
}
