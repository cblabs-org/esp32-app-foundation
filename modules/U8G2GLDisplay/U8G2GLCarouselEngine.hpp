/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLCarouselEngine.hpp
 * Description: Standalone runtime-mutable carousel engine rotating over
 *              IU8G2GLScreen pointers with expiration eviction and bounded
 *              canAdvance() hold semantics.
 */

#pragma once

#include <cstdint>
#include <vector>
#include "IU8G2GLScreen.hpp"

/**
 * @brief Manages a rotating pool of IU8G2GLScreen pointers.
 */
class U8G2GLCarouselEngine {
public:
    static constexpr uint32_t DEFAULT_INTERVAL_MS = 8000U;
    static constexpr uint32_t DEFAULT_MAX_HOLD_MS = 30000U;

    /** @brief Add a screen to the pool. Null pointers and duplicates are ignored. */
    void add(IU8G2GLScreen* screen);

    /** @brief Remove a specific screen from the pool. Returns true if removed. */
    bool remove(IU8G2GLScreen* screen);

    /** @brief Remove all screens from the pool and reset rotation state. */
    void clear();

    /** @brief Check whether a screen is already registered in the pool. */
    bool contains(IU8G2GLScreen* screen) const;

    /** @brief Return the number of screens currently in the pool. */
    int screenCount() const;

    /** @brief Return a specific screen by index, or nullptr if out of bounds. */
    IU8G2GLScreen* getScreen(int index) const;

    /** @brief Return pointer to the active screen, or nullptr if pool is empty. */
    IU8G2GLScreen* currentScreen() const;

    /** @brief Return the index of the currently active screen, or -1 if pool is empty. */
    int activeIndex() const;

    /** @brief Force-show a specific pool screen and reset the rotation timer. */
    void show(IU8G2GLScreen* screen, uint32_t currentMs);

    /** @brief Advance immediately to the next screen (bypasses canAdvance()). */
    void nextScreen(uint32_t currentMs);

    /** @brief Move immediately to the previous screen (bypasses canAdvance()). */
    void previousScreen(uint32_t currentMs);

    /** @brief Pause automatic rotation. */
    void suspend();

    /** @brief Resume automatic rotation, latching a fresh interval on the next tick. */
    void resume();

    /** @brief Resume automatic rotation starting a fresh interval at currentMs. */
    void resume(uint32_t currentMs);

    /** @brief Return true if automatic rotation is suspended. */
    bool isSuspended() const { return _suspended; }

    /** @brief Set the rotation interval in milliseconds. */
    void setInterval(uint32_t ms);

    /** @brief Get the rotation interval in milliseconds. */
    uint32_t getInterval() const;

    /** @brief Set bounded max-hold ceiling beyond interval for canAdvance() defers. */
    void setMaxHoldMs(uint32_t ms);

    /** @brief Get bounded max-hold ceiling beyond interval for canAdvance() defers. */
    uint32_t getMaxHoldMs() const;

    /** @brief Monotonic change revision incremented on pool/index/suspension/interval mutations. */
    uint32_t revision() const { return _revision; }

    /**
     * @brief Evict expired screens every tick and rotate when interval elapses.
     * @param currentMs Current monotonic timestamp in milliseconds.
     */
    void tick(uint32_t currentMs);

private:
    bool _evictExpired();
    void _advance();

    std::vector<IU8G2GLScreen*> _pool;
    int _activeIndex = 0;
    uint32_t _lastRotationMs = 0U;
    uint32_t _intervalMs = DEFAULT_INTERVAL_MS;
    uint32_t _maxHoldMs = DEFAULT_MAX_HOLD_MS;
    bool _suspended = false;
    bool _resetRotationOnResume = false;
    uint32_t _revision = 0U;
};
