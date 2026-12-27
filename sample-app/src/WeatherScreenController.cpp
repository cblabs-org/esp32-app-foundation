/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: sample-app/src/WeatherScreenController.cpp
 * Description: Implementation of WeatherScreenController driving the generated
 *              ui_screen_weather screen via weather_temp, weather_condition,
 *              and weather_icon subjects using stack buffers in tick().
 */

// Generated UI header first so u8g2gl_generated_config.h precedes defaults.
#include "ui.hpp"

#include "WeatherScreenController.hpp"

#include <cstdio>
#include <cstring>

#include "EventBus.hpp"
#include "platform/LogShim.h"

WeatherScreenController::WeatherScreenController(IWeatherDataProvider* dataProvider)
    : _dataProvider(dataProvider) {
}

WeatherScreenController::~WeatherScreenController() {
    if (_eventBus != nullptr) {
        _eventBus->unsubscribe("weather.updated", onWeatherUpdated, this);
        _eventBus = nullptr;
    }
}

void WeatherScreenController::wireEventBus(EventBus& eventBus) {
    if (_eventBus != nullptr) {
        _eventBus->unsubscribe("weather.updated", onWeatherUpdated, this);
    }
    _eventBus = &eventBus;
    _eventBus->subscribe("weather.updated", onWeatherUpdated, this);
}

void WeatherScreenController::onWeatherUpdated(const char* topic, const void* data, void* ctx) {
    (void)topic;
    (void)data;
    auto* self = static_cast<WeatherScreenController*>(ctx);
    if (self != nullptr) {
        self->_needsRefresh.store(true, std::memory_order_release);
    }
    ESP_LOGD("WeatherScreen", "Received weather.updated event");
}

u8g2gl_screen* WeatherScreenController::screen() {
    return &ui_screen_weather;
}

const u8g2gl_screen* WeatherScreenController::screen() const {
    return &ui_screen_weather;
}

void WeatherScreenController::onActivate() {
    _needsRefresh.store(true, std::memory_order_release);
}

void WeatherScreenController::tick(uint32_t currentMillis) {
    const bool forced = _needsRefresh.exchange(false, std::memory_order_acq_rel);
    const uint32_t elapsed = currentMillis - _lastRefreshMs;
    if (!forced && _hasSynced &&
        (static_cast<int32_t>(elapsed) < 0 || elapsed < REFRESH_INTERVAL_MS)) {
        return;
    }
    _lastRefreshMs = currentMillis;

    char tempBuf[TEMP_BUFFER_SIZE] = {};
    char condBuf[CONDITION_BUFFER_SIZE] = {};
    ui_weather_icon_t icon = UI_WEATHER_ICON_CLEAR;

    if (_dataProvider == nullptr) {
        snprintf(tempBuf, sizeof(tempBuf), "-- \xC2\xB0" "C");
        snprintf(condBuf, sizeof(condBuf), "No Data");
    } else {
        char unitsBuf[16] = {};
        _dataProvider->copyUnits(unitsBuf, sizeof(unitsBuf));
        const char* unitSuffix =
            (std::strcmp(unitsBuf, "imperial") == 0) ? "\xC2\xB0" "F" : "\xC2\xB0" "C";

        if (!_dataProvider->hasData()) {
            snprintf(tempBuf, sizeof(tempBuf), "-- %s", unitSuffix);
            snprintf(condBuf, sizeof(condBuf), "No Data");
        } else {
            snprintf(tempBuf, sizeof(tempBuf), "%.1f %s",
                     static_cast<double>(_dataProvider->getTemperature()), unitSuffix);

            const size_t condLen = _dataProvider->copyCondition(condBuf, sizeof(condBuf));
            if (condLen == 0) {
                snprintf(condBuf, sizeof(condBuf), "No Data");
            }

            if (std::strcmp(condBuf, "Clouds") == 0 ||
                std::strcmp(condBuf, "Mist") == 0 ||
                std::strcmp(condBuf, "Fog") == 0 ||
                std::strcmp(condBuf, "Haze") == 0) {
                icon = UI_WEATHER_ICON_CLOUDS;
            } else if (std::strcmp(condBuf, "Rain") == 0 ||
                       std::strcmp(condBuf, "Drizzle") == 0) {
                icon = UI_WEATHER_ICON_RAIN;
            } else if (std::strcmp(condBuf, "Thunderstorm") == 0) {
                icon = UI_WEATHER_ICON_THUNDERSTORM;
            } else if (std::strcmp(condBuf, "Snow") == 0) {
                icon = UI_WEATHER_ICON_SNOW;
            }
        }
    }

    if (!_hasSynced || std::strcmp(tempBuf, _lastTemp) != 0) {
        std::memcpy(_lastTemp, tempBuf, sizeof(_lastTemp));
        ui_set_weather_temp(_lastTemp);
    }
    if (!_hasSynced || std::strcmp(condBuf, _lastCondition) != 0) {
        std::memcpy(_lastCondition, condBuf, sizeof(_lastCondition));
        ui_set_weather_condition(_lastCondition);
    }
    if (!_hasSynced || static_cast<int32_t>(icon) != _lastIcon) {
        _lastIcon = static_cast<int32_t>(icon);
        ui_set_weather_icon(icon);
    }
    _hasSynced = true;
}
