/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/IU8G2GLScreen.hpp
 * Description: Pure abstract screen contract for the standalone U8G2GL display
 *              module and lightweight adapter wrapping a generated u8g2gl_screen.
 */

#pragma once

#include <cstdint>

struct u8g2gl_screen;

/**
 * @brief Interface implemented by all U8G2GL screen controllers and adapters.
 */
class IU8G2GLScreen {
public:
    virtual ~IU8G2GLScreen() = default;

    /** @brief Return the underlying U8G2GL screen handle. */
    virtual u8g2gl_screen* screen() = 0;

    /** @brief Return the underlying U8G2GL screen handle (const). */
    virtual const u8g2gl_screen* screen() const = 0;

    /** @brief Return true when this screen should be dismissed/evicted. */
    virtual bool isExpired() const = 0;

    /** @brief Return false to defer automatic carousel rotation while active. */
    virtual bool canAdvance() const { return true; }

    /** @brief Return human-readable screen identifier (static lifetime). */
    virtual const char* getScreenName() const = 0;

    /** @brief Called when the screen becomes the active/visible screen. */
    virtual void onActivate() {}

    /** @brief Called when the screen ceases to be the active/visible screen. */
    virtual void onDeactivate() {}

    /** @brief Periodic hook called while the screen is visible. */
    virtual void tick(uint32_t currentMillis) { (void)currentMillis; }
};

/**
 * @brief Lightweight IU8G2GLScreen wrapper around a generated u8g2gl_screen*.
 */
class U8G2GLScreenAdapter : public IU8G2GLScreen {
public:
    U8G2GLScreenAdapter(u8g2gl_screen* scr, const char* name)
        : _screen(scr), _name(name ? name : "") {}

    u8g2gl_screen* screen() override { return _screen; }
    const u8g2gl_screen* screen() const override { return _screen; }
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return _name; }

private:
    u8g2gl_screen* _screen = nullptr;
    const char* _name = "";
};
