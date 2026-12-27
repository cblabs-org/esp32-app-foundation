/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
 * Description: Verifies the tear-free 2 KB 1bpp tile snapshot buffer matches
 *              rendered U8g2 tile contents, updates on subject mutation, and
 *              that captureStoredPNG() validates snapshot availability (false
 *              before begin(), true after begin()).
 */

#include <gtest/gtest.h>

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

#include "U8G2GLDisplay.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

namespace {

uint32_t s_nowMs = 500;
uint32_t mockTick() { return s_nowMs; }

class NullPrint : public Print {
public:
    size_t write(uint8_t) override { return 1; }
    size_t write(const uint8_t*, size_t size) override { return size; }
};

class SnapshotTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 500;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();
    }
};

} // namespace

TEST_F(SnapshotTest, SnapshotMatchesRenderedTileBuffer2048Bytes) {
    BootBranding branding{};
    branding.appTitle = "Snapshot A";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.setTargetFps(30);
    display.begin();

    const size_t expectedBytes =
        static_cast<size_t>(display.getU8g2().getBufferTileWidth()) *
        static_cast<size_t>(display.getU8g2().getBufferTileHeight()) * 8U;
    ASSERT_EQ(expectedBytes, 2048U);
    ASSERT_EQ(display.getFrameSnapshotSize(), expectedBytes);

    std::vector<uint8_t> snapA(expectedBytes, 0);
    EXPECT_EQ(display.copyFrameSnapshot(snapA.data(), snapA.size()), expectedBytes);
    EXPECT_EQ(memcmp(snapA.data(), display.getU8g2().getBufferPtr(), expectedBytes), 0);

    // Partial copy and nullptr guard.
    std::vector<uint8_t> partial(64, 0);
    EXPECT_EQ(display.copyFrameSnapshot(partial.data(), partial.size()), 64U);
    EXPECT_EQ(memcmp(partial.data(), snapA.data(), 64), 0);
    EXPECT_EQ(display.copyFrameSnapshot(nullptr, expectedBytes), 0U);

    // Mutate visible subject and flush after frame interval.
    ui_set_sys_app_title("Snapshot BBBB");
    s_nowMs += 50;
    display.tick(s_nowMs);

    std::vector<uint8_t> snapB(expectedBytes, 0);
    EXPECT_EQ(display.copyFrameSnapshot(snapB.data(), snapB.size()), expectedBytes);
    EXPECT_EQ(memcmp(snapB.data(), display.getU8g2().getBufferPtr(), expectedBytes), 0);
    EXPECT_NE(memcmp(snapA.data(), snapB.data(), expectedBytes), 0);
}

TEST_F(SnapshotTest, CaptureStoredPngValidatesSnapshotAvailability) {
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    NullPrint sink;
    EXPECT_FALSE(display.captureStoredPNG(sink));

    display.begin();

    EXPECT_EQ(display.getFrameSnapshotSize(), 2048U);
    EXPECT_TRUE(display.captureStoredPNG(sink));
}

TEST_F(SnapshotTest, ConcurrentSnapshotCopyNeverTearsBetweenFrames) {
    BootBranding branding{};
    branding.appTitle = "FrameOne";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.getBootScreen().setSplashDurationMs(60000);
    display.setTargetFps(60);
    display.begin();

    constexpr size_t kBytes = 2048U;
    std::vector<uint8_t> frame1(kBytes);
    ASSERT_EQ(display.copyFrameSnapshot(frame1.data(), kBytes), kBytes);

    ui_set_sys_app_title("FrameTwo____");
    s_nowMs += 20;
    display.tick(s_nowMs);
    std::vector<uint8_t> frame2(kBytes);
    ASSERT_EQ(display.copyFrameSnapshot(frame2.data(), kBytes), kBytes);
    ASSERT_NE(frame1, frame2);

    std::atomic<bool> done{false};
    std::atomic<int> tornCount{0};
    std::atomic<int> readCount{0};

    std::thread reader([&]() {
        std::vector<uint8_t> buf(kBytes);
        while (!done.load(std::memory_order_relaxed)) {
            const size_t n = display.copyFrameSnapshot(buf.data(), kBytes);
            if (n != kBytes || (buf != frame1 && buf != frame2)) {
                tornCount.fetch_add(1, std::memory_order_relaxed);
            }
            readCount.fetch_add(1, std::memory_order_relaxed);
        }
    });

    for (int i = 0; i < 200; ++i) {
        ui_set_sys_app_title((i & 1) == 0 ? "FrameOne" : "FrameTwo____");
        s_nowMs += 20;
        display.tick(s_nowMs);
    }

    done.store(true, std::memory_order_relaxed);
    reader.join();

    EXPECT_GT(readCount.load(), 0);
    EXPECT_EQ(tornCount.load(), 0);
}
