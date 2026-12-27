/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLScreensaverController.hpp
 * Description: Standalone 3-state inactivity manager (Active -> Dimmed -> Blanked)
 *              driving bouncing clock coordinates and timezone-corrected local
 *              seconds-since-midnight on ui_screen_sys_screensaver subjects.
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <ctime>

class U8G2;
class ScreensaverScreenController;

using u8g2gl_tick_cb_t = uint32_t (*)();

/**
 * @brief Wrap-safe and backward-clock-skew-safe elapsed time in milliseconds.
 *
 * Returns 0 if nowMs lags behind sinceMs (within 2^31 ms) due to clock skew,
 * while preserving modular 32-bit millis() rollover arithmetic (e.g.
 * 0xFFFFFF00 -> 0x00000100 yields 512 ms).
 */
inline uint32_t u8g2glElapsedMs(uint32_t nowMs, uint32_t sinceMs) {
    const uint32_t diff = nowMs - sinceMs;
    return (static_cast<int32_t>(diff) < 0) ? 0U : diff;
}

/**
 * @brief Inactivity power-saving policy.
 */
enum class U8G2GLScreensaverPolicy : uint8_t {
    DimOnly,
    FullSleep
};

/**
 * @brief Controls display dimming, blanking, wake, and bouncing clock subjects.
 */
class U8G2GLScreensaverController {
public:
    static constexpr uint32_t DEFAULT_DIM_TIMEOUT_MS = 150000U;
    static constexpr uint32_t DEFAULT_BLANK_TIMEOUT_MS = 300000U;
    static constexpr uint8_t DEFAULT_DIM_LEVEL = 1;
    static constexpr uint8_t DEFAULT_CLOCK_FONT_SIZE = 2;
    static constexpr uint32_t BOUNCE_INTERVAL_MS = 100U;

    /**
     * @brief Bounding box dimensions matching screen_sys_screensaver.xml.
     */
    static void getClockDimensions(uint8_t size, int16_t& width, int16_t& height);

    /**
     * @brief Convert epoch seconds to local seconds-since-midnight using localtime_r().
     *
     * u8g2gl_clock computes epoch_seconds_ % 86400 with no TZ/DST conversion, so
     * this helper derives local day-seconds explicitly. Returns U8G2GL_TIME_UNKNOWN
     * when epoch < 100000 or localtime_r() fails.
     */
    static uint32_t computeLocalDaySeconds(time_t nowEpoch);

    void setEnabled(bool enabled);
    bool isEnabled() const { return _enabled; }

    void setDimTimeout(uint32_t ms);
    uint32_t getDimTimeout() const { return _dimTimeoutMs; }

    void setBlankTimeout(uint32_t ms);
    uint32_t getBlankTimeout() const { return _blankTimeoutMs; }

    void setDimLevel(uint8_t level);
    uint8_t getDimLevel() const { return _dimLevel; }

    void setPolicy(U8G2GLScreensaverPolicy policy);
    U8G2GLScreensaverPolicy getPolicy() const { return _policy; }

    void setClockFontSize(uint8_t size);
    uint8_t getClockFontSize() const { return _clockFontSize; }

    void setTickSource(u8g2gl_tick_cb_t cb) { _tickCb = cb; }
    void setScreen(ScreensaverScreenController* screen) { _screen = screen; }
    ScreensaverScreenController* getScreen() const { return _screen; }

    /**
     * @brief Lock-free, thread-safe activity reset latched on next tick(currentMs).
     */
    void resetActivity();

    /**
     * @brief Lock-free, thread-safe request to force screensaver transition on next tick.
     */
    void forceTimeout();

    bool isActive() const { return _dimmed || _blanked; }
    bool isDimmed() const { return _dimmed; }
    bool isBlanked() const { return _blanked; }

    uint32_t revision() const { return _revision; }

    int16_t getClockX() const { return _clockX; }
    int16_t getClockY() const { return _clockY; }

    /**
     * @brief Drive the Active -> Dimmed -> Blanked state machine and bouncing clock.
     */
    void tick(uint32_t currentMs,
              U8G2& display,
              uint8_t activeBrightness,
              uint16_t displayWidth = 0,
              uint16_t displayHeight = 0);

private:
    void _dim(U8G2& display, uint32_t currentMs, uint16_t displayW, uint16_t displayH);
    void _blank(U8G2& display);
    void _wake(U8G2& display, uint8_t activeBrightness);
    void _updateClockTime();
    void _stepBounce(uint16_t displayW, uint16_t displayH);
    void _publishPositionIfChanged();

    bool _enabled = true;
    uint32_t _dimTimeoutMs = DEFAULT_DIM_TIMEOUT_MS;
    uint32_t _blankTimeoutMs = DEFAULT_BLANK_TIMEOUT_MS;
    uint8_t _dimLevel = DEFAULT_DIM_LEVEL;
    uint8_t _clockFontSize = DEFAULT_CLOCK_FONT_SIZE;
    U8G2GLScreensaverPolicy _policy = U8G2GLScreensaverPolicy::FullSleep;

    uint32_t _lastActivityMs = 0U;
    uint32_t _lastBounceMs = 0U;
    bool _dimmed = false;
    bool _blanked = false;
    bool _forcedTimeout = false;
    std::atomic<bool> _activityResetPending{true};
    std::atomic<bool> _forceTimeoutPending{false};
    std::atomic<bool> _wakeRequested{false};
    uint32_t _revision = 0U;

    int16_t _clockX = 0;
    int16_t _clockY = 0;
    int8_t _clockDx = 1;
    int8_t _clockDy = 1;
    int16_t _lastPublishedX = -1;
    int16_t _lastPublishedY = -1;
    uint32_t _lastPublishedTime = 0U;
    bool _hasPublishedTime = false;

    u8g2gl_tick_cb_t _tickCb = nullptr;
    ScreensaverScreenController* _screen = nullptr;
};
