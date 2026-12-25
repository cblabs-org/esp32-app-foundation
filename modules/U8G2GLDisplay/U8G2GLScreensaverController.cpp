/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLScreensaverController.cpp
 * Description: Implementation of U8G2GLScreensaverController.
 */

// Generated UI header first so u8g2gl_generated_config.h precedes defaults.
#include "ui.hpp"

#include "U8G2GLScreensaverController.hpp"
#include "screens/SystemScreens.hpp"
#include "platform/LogShim.h"

#include <Arduino.h>
#include <U8g2lib.h>

[[maybe_unused]] static constexpr const char* TAG = "U8G2GLScreensaver";

void U8G2GLScreensaverController::getClockDimensions(uint8_t size, int16_t& width, int16_t& height) {
    // Matches uidesign/ssd1322-256x64/u8g2gl/screens/screen_sys_screensaver.xml.
    switch (size) {
        case 1:
            width = 36;
            height = 12;
            break;
        case 3:
            width = 56;
            height = 16;
            break;
        case 2:
        default:
            width = 48;
            height = 14;
            break;
    }
}

uint32_t U8G2GLScreensaverController::computeLocalDaySeconds(time_t nowEpoch) {
    if (nowEpoch < 100000) {
        return U8G2GL_TIME_UNKNOWN;
    }
    struct tm ti{};
    if (localtime_r(&nowEpoch, &ti) == nullptr) {
        return U8G2GL_TIME_UNKNOWN;
    }
    return static_cast<uint32_t>(
        ti.tm_hour * 3600 + ti.tm_min * 60 + ti.tm_sec
    );
}

unsigned long U8G2GLScreensaverController::_nowMs() const {
    return (_tickCb != nullptr) ? static_cast<unsigned long>(_tickCb()) : millis();
}

void U8G2GLScreensaverController::setEnabled(bool enabled) {
    _enabled = enabled;
    if (!_enabled && (_dimmed || _blanked)) {
        _wakeRequested = true;
    }
}

void U8G2GLScreensaverController::setDimTimeout(unsigned long ms) {
    _dimTimeoutMs = ms;
}

void U8G2GLScreensaverController::setBlankTimeout(unsigned long ms) {
    _blankTimeoutMs = ms;
}

void U8G2GLScreensaverController::setDimLevel(uint8_t level) {
    _dimLevel = level;
}

void U8G2GLScreensaverController::setPolicy(U8G2GLScreensaverPolicy policy) {
    _policy = policy;
}

void U8G2GLScreensaverController::setClockFontSize(uint8_t size) {
    if (size < 1) {
        size = 1;
    }
    if (size > 3) {
        size = 3;
    }
    _clockFontSize = size;
    ui_set_sys_clock_size(static_cast<int32_t>(_clockFontSize));
}

void U8G2GLScreensaverController::resetActivity() {
    _lastActivityMs = _nowMs();
    if (_dimmed || _blanked) {
        _wakeRequested = true;
    }
}

void U8G2GLScreensaverController::forceTimeout() {
    const unsigned long maxTimeout = (_blankTimeoutMs > _dimTimeoutMs)
        ? _blankTimeoutMs
        : _dimTimeoutMs;
    _lastActivityMs = _nowMs() - (maxTimeout + 1UL);
}

void U8G2GLScreensaverController::tick(uint32_t currentMs,
                                       U8G2& display,
                                       uint8_t activeBrightness,
                                       uint16_t displayWidth,
                                       uint16_t displayHeight) {
    if (displayWidth == 0) {
        displayWidth = display.getDisplayWidth();
    }
    if (displayHeight == 0) {
        displayHeight = display.getDisplayHeight();
    }

    if (_wakeRequested) {
        _wake(display, activeBrightness);
        _wakeRequested = false;
        return;
    }

    if (_dimTimeoutMs == 0 || !_enabled) {
        return;
    }

    const unsigned long elapsed = static_cast<unsigned long>(currentMs) - _lastActivityMs;

    if (!_dimmed && elapsed >= _dimTimeoutMs) {
        _dim(display, currentMs, displayWidth, displayHeight);
        return;
    }

    if (_dimmed && !_blanked &&
        _policy == U8G2GLScreensaverPolicy::FullSleep &&
        elapsed >= _blankTimeoutMs) {
        _blank(display);
        return;
    }

    if (_dimmed && !_blanked) {
        if (static_cast<unsigned long>(currentMs) - _lastBounceMs >= BOUNCE_INTERVAL_MS) {
            _lastBounceMs = static_cast<unsigned long>(currentMs);
            _updateClockTime();
            _stepBounce(displayWidth, displayHeight);
        }
    }
}

void U8G2GLScreensaverController::_dim(U8G2& display,
                                       uint32_t currentMs,
                                       uint16_t displayW,
                                       uint16_t displayH) {
    ESP_LOGI(TAG, "Display dimmed (inactivity)");
    display.setContrast(_dimLevel);
    _dimmed = true;
    _lastBounceMs = static_cast<unsigned long>(currentMs);

    int16_t clockW = 0;
    int16_t clockH = 0;
    getClockDimensions(_clockFontSize, clockW, clockH);

    _clockX = (static_cast<int32_t>(displayW) > clockW)
        ? static_cast<int16_t>((static_cast<int32_t>(displayW) - clockW) / 2)
        : 0;
    _clockY = (static_cast<int32_t>(displayH) > clockH)
        ? static_cast<int16_t>((static_cast<int32_t>(displayH) - clockH) / 2)
        : 0;
    _clockDx = 1;
    _clockDy = 1;
    _lastPublishedX = -1;
    _lastPublishedY = -1;
    _hasPublishedTime = false;

    ui_set_sys_clock_size(static_cast<int32_t>(_clockFontSize));
    _publishPositionIfChanged();
    _updateClockTime();

    if (_screen != nullptr) {
        _screen->activate();
    }
}

void U8G2GLScreensaverController::_blank(U8G2& display) {
    ESP_LOGI(TAG, "Display blanked (entering power save)");
    display.setPowerSave(1);
    _blanked = true;
}

void U8G2GLScreensaverController::_wake(U8G2& display, uint8_t activeBrightness) {
    ESP_LOGI(TAG, "Display waking from sleep");
    display.setPowerSave(0);
    display.setContrast(activeBrightness);
    _dimmed = false;
    _blanked = false;
    _hasPublishedTime = false;

    if (_screen != nullptr) {
        _screen->deactivate();
    }
}

void U8G2GLScreensaverController::_updateClockTime() {
    const uint32_t daySecs = computeLocalDaySeconds(time(nullptr));
    if (!_hasPublishedTime || daySecs != _lastPublishedTime) {
        ui_set_sys_clock_time(daySecs);
        _lastPublishedTime = daySecs;
        _hasPublishedTime = true;
    }
}

void U8G2GLScreensaverController::_stepBounce(uint16_t displayW, uint16_t displayH) {
    int16_t clockW = 0;
    int16_t clockH = 0;
    getClockDimensions(_clockFontSize, clockW, clockH);

    const int16_t maxX = (static_cast<int32_t>(displayW) > clockW)
        ? static_cast<int16_t>(static_cast<int32_t>(displayW) - clockW)
        : 0;
    const int16_t maxY = (static_cast<int32_t>(displayH) > clockH)
        ? static_cast<int16_t>(static_cast<int32_t>(displayH) - clockH)
        : 0;

    if (maxX == 0) {
        _clockX = 0;
    } else {
        int32_t nextX = static_cast<int32_t>(_clockX) + _clockDx;
        if (nextX <= 0) {
            _clockX = 0;
            _clockDx = 1;
        } else if (nextX >= maxX) {
            _clockX = maxX;
            _clockDx = -1;
        } else {
            _clockX = static_cast<int16_t>(nextX);
        }
    }

    if (maxY == 0) {
        _clockY = 0;
    } else {
        int32_t nextY = static_cast<int32_t>(_clockY) + _clockDy;
        if (nextY <= 0) {
            _clockY = 0;
            _clockDy = 1;
        } else if (nextY >= maxY) {
            _clockY = maxY;
            _clockDy = -1;
        } else {
            _clockY = static_cast<int16_t>(nextY);
        }
    }

    _publishPositionIfChanged();
}

void U8G2GLScreensaverController::_publishPositionIfChanged() {
    if (_clockX != _lastPublishedX) {
        ui_set_sys_clock_x(static_cast<int32_t>(_clockX));
        _lastPublishedX = _clockX;
    }
    if (_clockY != _lastPublishedY) {
        ui_set_sys_clock_y(static_cast<int32_t>(_clockY));
        _lastPublishedY = _clockY;
    }
}
