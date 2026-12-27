/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_render_gating.cpp
 * Description: Verifies dirty-gated ui_handler() rendering skips redundant
 *              sendBuffer() calls on clean screens and honors the targetFps
 *              minimum frame interval when subjects mutate.
 */

#include <gtest/gtest.h>

#include "U8G2GLDisplay.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

namespace {

uint32_t s_nowMs = 1000;
uint32_t mockTick() { return s_nowMs; }

class RenderGatingTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 1000;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();
    }
};

} // namespace

TEST_F(RenderGatingTest, CleanScreenSkipsRedundantSendBufferCalls) {
    BootBranding branding{};
    branding.appTitle = "Clean Gate";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.getBootScreen().setSplashDurationMs(60000);
    display.setTargetFps(30);
    display.begin();

    // First flush occurred during begin(). Labels with long_mode="dots" in
    // real u8g2gl request one follow-up frame after initial text measurement
    // (u8g2gl_label.cpp:measure()). Let that single follow-up settle.
    ASSERT_GT(g_u8g2_send_buffer_count, 0U);
    s_nowMs += 50;
    display.tick(s_nowMs);
    ASSERT_FALSE(ui_screen_sys_boot.dirty);

    const uint32_t settled = g_u8g2_send_buffer_count;

    // Repeated ticks on a clean screen must not flush again.
    for (int i = 1; i <= 10; ++i) {
        s_nowMs += 50;
        display.tick(s_nowMs);
    }

    EXPECT_EQ(g_u8g2_send_buffer_count, settled);
}

TEST_F(RenderGatingTest, SubjectMutationRespectsTargetFpsInterval) {
    BootBranding branding{};
    branding.appTitle = "FPS Gate";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.getBootScreen().setSplashDurationMs(60000);
    display.setTargetFps(20); // 50 ms frame interval
    display.begin();

    ASSERT_FALSE(display.isFaultMode());
    ASSERT_EQ(display.getTargetFrameIntervalMs(), 50UL);

    // Let the initial post-measure follow-up frame from long_mode="dots" settle.
    s_nowMs += 50;
    display.tick(s_nowMs);
    ASSERT_FALSE(ui_screen_sys_boot.dirty);

    const uint32_t baselineSends = g_u8g2_send_buffer_count;
    ASSERT_GT(baselineSends, 0U);

    // Mutate a visible subject on the active boot screen.
    ui_set_sys_app_title("FPS Gate Updated");
    EXPECT_TRUE(ui_screen_sys_boot.dirty);

    // Before 50 ms elapses, render must remain gated.
    s_nowMs += 49;
    display.tick(s_nowMs);
    EXPECT_EQ(g_u8g2_send_buffer_count, baselineSends);
    EXPECT_TRUE(ui_screen_sys_boot.dirty);

    // At 50 ms, dirty frame flushes once.
    s_nowMs += 1;
    display.tick(s_nowMs);
    EXPECT_EQ(g_u8g2_send_buffer_count, baselineSends + 1U);

    // long_mode="dots" schedules one follow-up frame after re-measuring the new text.
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_FALSE(ui_screen_sys_boot.dirty);
    const uint32_t settledAfterMutation = g_u8g2_send_buffer_count;
    EXPECT_EQ(settledAfterMutation, baselineSends + 2U);

    // Subsequent clean ticks produce no extra flushes.
    for (int i = 0; i < 5; ++i) {
        s_nowMs += 50;
        display.tick(s_nowMs);
    }
    EXPECT_EQ(g_u8g2_send_buffer_count, settledAfterMutation);
}
