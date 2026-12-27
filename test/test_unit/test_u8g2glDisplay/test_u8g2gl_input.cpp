/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp
 * Description: Unit tests for opt-in WITH_U8G2GL_INPUT deferred EventBus
 *              dispatch into u8g2gl_dispatch(), covering both disabled no-op
 *              behavior (#ifndef) and enabled mapping, deferral, inactivity
 *              reset, wake-and-swallow, fault discard, and queue bounding
 *              (#ifdef).
 */

#include <gtest/gtest.h>

#include <climits>
#include <cstdint>
#include <vector>

#include "U8G2GLDisplay.hpp"
#include "EventBus.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

#ifdef WITH_U8G2GL_INPUT
#include "ButtonModule/ButtonConfig.h"
#include "EncoderModule/EncoderConfig.h"
#endif

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

class U8G2GLInputTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 0;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();
        ui_init();
    }
};

#ifdef WITH_U8G2GL_INPUT

struct EventHit {
    u8g2gl_obj* target;
    u8g2gl_trigger_t trigger;
};

std::vector<EventHit> s_hits;

void recordInputEvent(u8g2gl_obj& target, u8g2gl_trigger_t trigger) {
    s_hits.push_back({&target, trigger});
}

struct TestFocusableScreen {
    u8g2gl_obj item0;
    u8g2gl_obj item1;
    u8g2gl_obj* objs[2] = {&item0, &item1};
    uint8_t parents[2] = {U8G2GL_NO_PARENT, U8G2GL_NO_PARENT};
    u8g2gl_focus_stop ring[2] = {
        {nullptr, 0},
        {nullptr, 1},
    };
    u8g2gl_obj_event events[4] = {
        {nullptr, &recordInputEvent, 0, U8G2GL_TRIGGER_PRESS, U8G2GL_ACTION_CALLBACK},
        {nullptr, &recordInputEvent, 0, U8G2GL_TRIGGER_LONG_PRESS, U8G2GL_ACTION_CALLBACK},
        {nullptr, &recordInputEvent, 1, U8G2GL_TRIGGER_PRESS, U8G2GL_ACTION_CALLBACK},
        {nullptr, &recordInputEvent, 1, U8G2GL_TRIGGER_LONG_PRESS, U8G2GL_ACTION_CALLBACK},
    };
    u8g2gl_screen_input input{ring, 2, true, events, 4};
    u8g2gl_screen_desc desc{};
    u8g2gl_screen scr;
    U8G2GLScreenAdapter wrapper;

    TestFocusableScreen() : scr(desc), wrapper(&scr, "Test: Input") {
        item0.set_coords(0, 0, 32, 16);
        item1.set_coords(40, 0, 32, 16);
        desc.objs = objs;
        desc.parents = parents;
        desc.obj_count = 2;
        desc.input = &input;
    }

    ~TestFocusableScreen() {
        if (u8g2gl_get_active_screen() == &scr) {
            u8g2gl_set_active_screen(nullptr);
        }
    }
};

#endif // WITH_U8G2GL_INPUT

} // namespace

#ifndef WITH_U8G2GL_INPUT

TEST_F(U8G2GLInputTest, DisabledInputIsStrictNoOp) {
    s_nowMs = 1000;
    EventBus bus;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(true);
    display.getScreensaver().setDimTimeout(500);
    display.getScreensaver().setBlankTimeout(1000);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());
    display.clearStatus();
    // Latch _lastActivityMs = 1000 on first tick before advancing past timeouts.
    display.tick(1000);
    ASSERT_FALSE(display.isDimmed());
    ASSERT_FALSE(display.isSleeping());

    // Advance through dimmed -> blanked.
    s_nowMs = 1500;
    display.tick(s_nowMs);
    ASSERT_TRUE(display.isDimmed());
    ASSERT_FALSE(display.isSleeping());

    s_nowMs = 2000;
    display.tick(s_nowMs);
    ASSERT_TRUE(display.isSleeping());

    // Without WITH_U8G2GL_INPUT, input topics have zero subscribers and leave
    // screensaver state untouched.
    EXPECT_EQ(bus.publish("button.click", nullptr), 0);
    EXPECT_EQ(bus.publish("button.long_press", nullptr), 0);
    EXPECT_EQ(bus.publish("encoder.rotate", nullptr), 0);

    s_nowMs = 2050;
    display.tick(s_nowMs);
    EXPECT_TRUE(display.isDimmed());
    EXPECT_TRUE(display.isSleeping());
}

#else // WITH_U8G2GL_INPUT

TEST_F(U8G2GLInputTest, MapButtonAndEncoderEventsCoverAllBranches) {
    // button.click navigation and encoder ids
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "next"), U8G2GL_EVENT_BUTTON_NEXT);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "down"), U8G2GL_EVENT_BUTTON_NEXT);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "right"), U8G2GL_EVENT_BUTTON_NEXT);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "prev"), U8G2GL_EVENT_BUTTON_PREV);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "previous"), U8G2GL_EVENT_BUTTON_PREV);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "up"), U8G2GL_EVENT_BUTTON_PREV);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "left"), U8G2GL_EVENT_BUTTON_PREV);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "encoder"), U8G2GL_EVENT_ENCODER_CLICK);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "enc"), U8G2GL_EVENT_ENCODER_CLICK);

    // button.click fallback ids (including nullptr)
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "ok"), U8G2GL_EVENT_BUTTON_PRESS);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "select"), U8G2GL_EVENT_BUTTON_PRESS);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", "main"), U8G2GL_EVENT_BUTTON_PRESS);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.click", nullptr), U8G2GL_EVENT_BUTTON_PRESS);

    // button.long_press
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.long_press", "encoder"), U8G2GL_EVENT_ENCODER_LONG_CLICK);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.long_press", "enc"), U8G2GL_EVENT_ENCODER_LONG_CLICK);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.long_press", "ok"), U8G2GL_EVENT_BUTTON_LONG_PRESS);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.long_press", nullptr), U8G2GL_EVENT_BUTTON_LONG_PRESS);

    // Unsupported or null topics
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("button.double_click", "ok"), U8G2GL_EVENT_NONE);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent("unknown.topic", "next"), U8G2GL_EVENT_NONE);
    EXPECT_EQ(U8G2GLDisplayModule::mapButtonInputEvent(nullptr, "ok"), U8G2GL_EVENT_NONE);

    // Encoder deltas
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(1), U8G2GL_EVENT_ENCODER_CW);
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(100), U8G2GL_EVENT_ENCODER_CW);
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(-1), U8G2GL_EVENT_ENCODER_CCW);
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(-100), U8G2GL_EVENT_ENCODER_CCW);
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(INT32_MIN), U8G2GL_EVENT_ENCODER_CCW);
    EXPECT_EQ(U8G2GLDisplayModule::mapEncoderInputEvent(0), U8G2GL_EVENT_NONE);
}

TEST_F(U8G2GLInputTest, DeferredDispatchMovesFocusAndFiresCallbacksOnTick) {
    s_hits.clear();
    s_nowMs = 1000;
    EventBus bus;
    TestFocusableScreen testScr;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    display.showModal(&testScr.wrapper);
    display.tick(s_nowMs);
    ASSERT_EQ(u8g2gl_get_active_screen(), &testScr.scr);
    ASSERT_EQ(u8g2gl_get_focused(), &testScr.item0);

    // Publishing input must NOT dispatch synchronously.
    EncoderEvent rot{"main", 1, 50};
    ButtonEvent click{"ok", ButtonGesture::CLICK};
    ButtonEvent longPress{"ok", ButtonGesture::LONG_PRESS};
    EXPECT_EQ(bus.publish("encoder.rotate", &rot), 1);
    EXPECT_EQ(bus.publish("button.click", &click), 1);
    EXPECT_EQ(bus.publish("button.long_press", &longPress), 1);
    EXPECT_EQ(u8g2gl_get_focused(), &testScr.item0);
    EXPECT_TRUE(s_hits.empty());

    // Dispatch runs strictly inside tick().
    s_nowMs = 1050;
    display.tick(s_nowMs);
    EXPECT_EQ(u8g2gl_get_focused(), &testScr.item1);
    ASSERT_EQ(s_hits.size(), 2U);
    EXPECT_EQ(s_hits[0].target, &testScr.item1);
    EXPECT_EQ(s_hits[0].trigger, U8G2GL_TRIGGER_PRESS);
    EXPECT_EQ(s_hits[1].target, &testScr.item1);
    EXPECT_EQ(s_hits[1].trigger, U8G2GL_TRIGGER_LONG_PRESS);
}

TEST_F(U8G2GLInputTest, ActiveStateInputResetsScreensaverInactivityTimer) {
    s_hits.clear();
    s_nowMs = 0;
    EventBus bus;
    TestFocusableScreen testScr;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(true);
    display.getScreensaver().setDimTimeout(1000);
    display.getScreensaver().setBlankTimeout(2000);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    display.showModal(&testScr.wrapper);
    display.tick(s_nowMs);
    ASSERT_FALSE(display.isDimmed());
    ASSERT_EQ(u8g2gl_get_focused(), &testScr.item0);

    // At t=900 (just before dimTimeout=1000), input dispatches AND resets timer.
    s_nowMs = 900;
    ButtonEvent click{"ok", ButtonGesture::CLICK};
    bus.publish("button.click", &click);
    display.tick(s_nowMs);
    ASSERT_EQ(s_hits.size(), 1U);
    EXPECT_EQ(s_hits[0].target, &testScr.item0);
    EXPECT_EQ(s_hits[0].trigger, U8G2GL_TRIGGER_PRESS);
    EXPECT_FALSE(display.isDimmed());

    // At t=1200 (past original 1000ms deadline, 300ms since input), still awake.
    s_nowMs = 1200;
    display.tick(s_nowMs);
    EXPECT_FALSE(display.isDimmed());
    EXPECT_FALSE(display.isSleeping());

    // At t=1900 (1000ms after input at t=900), now dims as expected.
    s_nowMs = 1900;
    display.tick(s_nowMs);
    EXPECT_TRUE(display.isDimmed());
}

TEST_F(U8G2GLInputTest, ScreensaverWakeSwallowsWakingEventThenDispatchesNext) {
    s_hits.clear();
    s_nowMs = 1000;
    EventBus bus;
    TestFocusableScreen testScr;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(true);
    display.getScreensaver().setDimTimeout(1000);
    display.getScreensaver().setBlankTimeout(2000);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    // Attach focusable screen BEFORE forceTimeout() (showModal calls resetActivity).
    display.showModal(&testScr.wrapper);
    display.tick(s_nowMs);
    ASSERT_EQ(u8g2gl_get_active_screen(), &testScr.scr);
    ASSERT_EQ(u8g2gl_get_focused(), &testScr.item0);

    // Advance dimmed -> blanked.
    display.getScreensaver().forceTimeout();
    display.tick(s_nowMs);
    ASSERT_TRUE(display.isDimmed());
    ASSERT_FALSE(display.isSleeping());
    display.tick(s_nowMs);
    ASSERT_TRUE(display.isSleeping());

    // First click wakes display and is swallowed.
    ButtonEvent click{"ok", ButtonGesture::CLICK};
    bus.publish("button.click", &click);
    s_nowMs = 1050;
    display.tick(s_nowMs);
    EXPECT_FALSE(display.isSleeping());
    EXPECT_FALSE(display.isDimmed());
    EXPECT_TRUE(s_hits.empty());
    ASSERT_EQ(u8g2gl_get_active_screen(), &testScr.scr);

    // Second click dispatches normally.
    bus.publish("button.click", &click);
    s_nowMs = 1100;
    display.tick(s_nowMs);
    ASSERT_EQ(s_hits.size(), 1U);
    EXPECT_EQ(s_hits[0].target, &testScr.item0);
    EXPECT_EQ(s_hits[0].trigger, U8G2GL_TRIGGER_PRESS);
}

TEST_F(U8G2GLInputTest, QueueIsBoundedAndHandlesInt32MinEncoderDelta) {
    s_hits.clear();
    s_nowMs = 1000;
    EventBus bus;
    TestFocusableScreen testScr;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    display.showModal(&testScr.wrapper);
    display.tick(s_nowMs);
    ASSERT_EQ(u8g2gl_get_focused(), &testScr.item0);

    // INT32_MIN clamps safely to MAX_ENCODER_STEPS_PER_EVENT (16) without UB/overflow.
    EncoderEvent hugeNeg{"main", INT32_MIN, 10};
    ButtonEvent click{"ok", ButtonGesture::CLICK};
    bus.publish("encoder.rotate", &hugeNeg);
    for (int i = 0; i < 30; ++i) {
        bus.publish("button.click", &click);
    }

    s_nowMs = 1050;
    display.tick(s_nowMs);
    // All 16 slots were filled by clamped CCW steps (wrapping 16x on 2 items -> item0);
    // subsequent clicks were dropped cleanly.
    EXPECT_EQ(u8g2gl_get_focused(), &testScr.item0);
    EXPECT_TRUE(s_hits.empty());

    // Spam 30 button clicks: at most MAX_PENDING_INPUT_EVENTS (16) are dispatched.
    for (int i = 0; i < 30; ++i) {
        bus.publish("button.click", &click);
    }
    s_nowMs = 1100;
    display.tick(s_nowMs);
    EXPECT_EQ(s_hits.size(), U8G2GLDisplayModule::MAX_PENDING_INPUT_EVENTS);

    // Mixed encoder + click burst: 10 CW steps leave 6 slots for clicks.
    s_hits.clear();
    EncoderEvent tenCw{"main", 10, 10};
    bus.publish("encoder.rotate", &tenCw);
    for (int i = 0; i < 10; ++i) {
        bus.publish("button.click", &click);
    }
    s_nowMs = 1150;
    display.tick(s_nowMs);
    EXPECT_EQ(s_hits.size(), U8G2GLDisplayModule::MAX_PENDING_INPUT_EVENTS - 10U);
}

TEST_F(U8G2GLInputTest, FaultModeDiscardsQueuedInputWithoutDispatch) {
    s_hits.clear();
    s_nowMs = 1000;
    g_native_u8g2_use_256x64 = 0;

    EventBus bus;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin(&bus);
    ASSERT_TRUE(display.isFaultMode());

    ButtonEvent click{"ok", ButtonGesture::CLICK};
    ButtonEvent longPress{"ok", ButtonGesture::LONG_PRESS};
    EncoderEvent rot{"main", 3, 50};
    EXPECT_EQ(bus.publish("button.click", &click), 1);
    EXPECT_EQ(bus.publish("button.long_press", &longPress), 1);
    EXPECT_EQ(bus.publish("encoder.rotate", &rot), 1);

    // tick() in fault mode must drain and discard queued input with zero dispatches.
    s_nowMs = 1050;
    display.tick(s_nowMs);
    EXPECT_TRUE(s_hits.empty());
    EXPECT_TRUE(display.isFaultMode());

    // A follow-up tick remains clean with no stale events lingering.
    s_nowMs = 1100;
    display.tick(s_nowMs);
    EXPECT_TRUE(s_hits.empty());
}

TEST_F(U8G2GLInputTest, ActiveScreenSyncedBeforeInputDrainOnSameTick) {
    s_hits.clear();
    s_nowMs = 1000;
    EventBus bus;
    TestFocusableScreen testScr;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    // Switch modal to testScr and immediately publish input BEFORE any tick().
    display.showModal(&testScr.wrapper);
    ASSERT_NE(u8g2gl_get_active_screen(), &testScr.scr);

    ButtonEvent click{"ok", ButtonGesture::CLICK};
    EXPECT_EQ(bus.publish("button.click", &click), 1);
    EXPECT_TRUE(s_hits.empty());

    // A single tick() must sync u8g2gl_set_active_screen(&testScr.scr) BEFORE
    // draining pending input so the click hits testScr.item0 on that same tick.
    display.tick(s_nowMs);
    EXPECT_EQ(u8g2gl_get_active_screen(), &testScr.scr);
    ASSERT_EQ(s_hits.size(), 1U);
    EXPECT_EQ(s_hits[0].target, &testScr.item0);
    EXPECT_EQ(s_hits[0].trigger, U8G2GL_TRIGGER_PRESS);
}

#endif // WITH_U8G2GL_INPUT
