/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: sample-app/src/WeatherScreenController.hpp
 * Description: U8G2GL screen controller for the declarative weather screen
 *              (ui_screen_weather). Reads thread-safe weather data via
 *              IWeatherDataProvider, subscribes to weather.updated on EventBus
 *              with a captureless static callback, and updates weather_*
 *              subjects without heap allocation in tick().
 *
 * Exported Classes:
 * - WeatherScreenController: IU8G2GLScreen driving ui_screen_weather
 *
 *   Lifecycle:
 *   - WeatherScreenController(): Stores IWeatherDataProvider pointer; defers EventBus wiring
 *   - ~WeatherScreenController(): Unsubscribes from EventBus (RAII cleanup)
 *   - wireEventBus():            Deferred EventBus subscription (post-Application init)
 *
 *   IU8G2GLScreen:
 *   - screen():                  Returns &ui_screen_weather
 *   - isExpired():               Returns false — permanent (non-expiring) screen
 *   - getScreenName():           Returns "Weather" — carousel screen identifier
 *   - onActivate():              Flags immediate refresh on activation
 *   - tick():                    Refreshes weather_* subjects when dirty or every 1 s
 */

#pragma once

#include <atomic>
#include <cstdint>

#include "AppFoundation.h"
#include "U8G2GLDisplay/IU8G2GLScreen.hpp"
#include "IWeatherDataProvider.hpp"

class EventBus;

/**
 * @brief U8G2GL screen controller for the sample-app weather screen.
 */
class WeatherScreenController : public IU8G2GLScreen {
private:
    static constexpr uint32_t REFRESH_INTERVAL_MS = 1000;
    static constexpr size_t TEMP_BUFFER_SIZE = 25;      ///< max_len=24 + null terminator
    static constexpr size_t CONDITION_BUFFER_SIZE = 33; ///< max_len=32 + null terminator

    IWeatherDataProvider* _dataProvider = nullptr;
    EventBus* _eventBus = nullptr;
    std::atomic<bool> _needsRefresh{true};
    uint32_t _lastRefreshMs = 0;
    bool _hasSynced = false;
    char _lastTemp[TEMP_BUFFER_SIZE] = {};
    char _lastCondition[CONDITION_BUFFER_SIZE] = {};
    int32_t _lastIcon = -1;

    /**
     * @brief Static callback for EventBus subscription.
     *
     * EventBus requires a captureless static function pointer — not std::function —
     * per framework convention. Sets an atomic flag drained in tick().
     *
     * @param topic  Event topic string (expected: "weather.updated").
     * @param data   Event payload pointer (unused — data read via provider getters).
     * @param ctx    Opaque context pointer cast back to WeatherScreenController*.
     */
    static void onWeatherUpdated(const char* topic, const void* data, void* ctx);

public:
    /**
     * @brief Construct the controller with a pointer to the weather data source.
     * @param dataProvider  Pointer to IWeatherDataProvider (may be nullptr).
     */
    explicit WeatherScreenController(IWeatherDataProvider* dataProvider);

    /**
     * @brief Destroy the controller, unsubscribing from EventBus if wired.
     */
    ~WeatherScreenController() override;

    /**
     * @brief Wire the EventBus subscription for weather.updated events.
     *
     * Must be called from setup() after Application is fully constructed to avoid
     * the C++ static initialization order fiasco.
     *
     * @param eventBus  Reference to Application's EventBus instance.
     */
    void wireEventBus(EventBus& eventBus);

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return "Weather"; }
    void onActivate() override;
    void tick(uint32_t currentMillis) override;
};
