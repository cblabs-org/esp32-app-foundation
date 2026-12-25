/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.hpp
 * Description: Minimal direct-U8G2 fallback screen shown ONLY when the
 *              constructed panel does not match the generated UI display
 *              contract (!ui_display_matches(_u8g2)).
 */

#pragma once

#include <cstdint>

class U8G2;

/**
 * @brief Built-in direct-U8G2 fault screen (the sole code-drawn fallback).
 */
class U8G2GLFaultScreen {
public:
    U8G2GLFaultScreen() = default;

    /**
     * @brief Activate the fault screen with a title and diagnostic detail line.
     */
    void setFault(const char* title, const char* detail);

    /** @brief Deactivate the fault state. */
    void clear();

    /** @brief Return true when a fault is currently active. */
    bool isActive() const { return _active; }

    /** @brief Return current fault title. */
    const char* getTitle() const { return _title; }

    /** @brief Return current fault detail string. */
    const char* getDetail() const { return _detail; }

    /** @brief Draw the centered fault title and detail directly onto U8G2. */
    void render(U8G2& display) const;

private:
    bool _active = false;
    char _title[48] = "DISPLAY FAULT";
    char _detail[128] = "Display contract mismatch";
};
