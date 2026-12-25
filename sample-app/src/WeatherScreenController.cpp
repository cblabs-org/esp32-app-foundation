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

#include "platform/LogShim.h"

WeatherScreenController::WeatherScreenController(IWeatherDataProvider* dataProvider)
    : _dataProvider(dataProvider) {
}

void WeatherScreenController::wireEventBus(EventBus& eventBus) {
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
    if (!forced && _hasSynced &&
        static_cast<uint32_t>(currentMillis - _lastRefreshMs) < REFRESH_INTERVAL_MS) {
        return;
    }
    _lastRefreshMs = currentMillis;

    char tempBuf[TEMP_BUFFER_SIZE] = {};
    char condBuf[CONDITION_BUFFER_SIZE] = {};
    ui_weather_icon_t icon = UI_WEATHER_ICON_CLEAR;

    if (_dataProvider == nullptr) {
        snprintf(tempBuf, sizeof(tempBuf), "-- \xC2\xB0C");
        snprintf(condBuf, sizeof(condBuf), "No Data");
    } else {
        const std::string units = _dataProvider->getUnits();
        const char* unitSuffix = (units == "imperial") ? "\xC2\xB0F" : "\xC2\xB0C";

        if (!_dataProvider->hasData()) {
            snprintf(tempBuf, sizeof(tempBuf), "-- %s", unitSuffix);
            snprintf(condBuf, sizeof(condBuf), "No Data");
        } else {
            snprintf(tempBuf, sizeof(tempBuf), "%.1f %s",
                     static_cast<double>(_dataProvider->getTemperature()), unitSuffix);

            const std::string cond = _dataProvider->getCondition();
            if (cond.empty()) {
                snprintf(condBuf, sizeof(condBuf), "No Data");
            } else {
                snprintf(condBuf, sizeof(condBuf), "%s", cond.c_str());
            }

            if (cond == "Clouds") {
                icon = UI_WEATHER_ICON_CLOUDS;
            } else if (cond == "Rain" || cond == "Drizzle") {
                icon = UI_WEATHER_ICON_RAIN;
            } else if (cond == "Thunderstorm") {
                icon = UI_WEATHER_ICON_THUNDERSTORM;
            } else if (cond == "Snow") {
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
