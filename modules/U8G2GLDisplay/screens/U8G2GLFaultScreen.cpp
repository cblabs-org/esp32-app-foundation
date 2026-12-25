/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/U8G2GLFaultScreen.cpp
 * Description: Direct-U8G2 fallback fault screen implementation.
 */

#include "U8G2GLFaultScreen.hpp"

#include <U8g2lib.h>
#include <cstring>

void U8G2GLFaultScreen::setFault(const char* title, const char* detail) {
    _active = true;
    if (title != nullptr) {
        strncpy(_title, title, sizeof(_title) - 1);
        _title[sizeof(_title) - 1] = '\0';
    } else {
        _title[0] = '\0';
    }

    if (detail != nullptr) {
        strncpy(_detail, detail, sizeof(_detail) - 1);
        _detail[sizeof(_detail) - 1] = '\0';
    } else {
        _detail[0] = '\0';
    }
}

void U8G2GLFaultScreen::clear() {
    _active = false;
}

void U8G2GLFaultScreen::render(U8G2& display) const {
    display.clearBuffer();
    display.setDrawColor(1);
    display.setFontMode(1);
    display.setFontPosTop();

    const int width = display.getDisplayWidth();
    const int height = display.getDisplayHeight();

    const uint8_t* titleFont = u8g2_font_helvB10_tr;
    if (titleFont != nullptr) {
        display.setFont(titleFont);
    }
    const int titleW = display.getStrWidth(_title);
    int titleX = (width - titleW) / 2;
    if (titleX < 0) {
        titleX = 0;
    }
    const int titleY = (height >= 48) ? 14 : 4;
    display.drawStr(titleX, titleY, _title);

    const uint8_t* detailFont = u8g2_font_helvR08_tf;
    if (detailFont != nullptr) {
        display.setFont(detailFont);
    }
    const int detailW = display.getStrWidth(_detail);
    int detailX = (width - detailW) / 2;
    if (detailX < 0) {
        detailX = 0;
    }
    const int detailY = (height >= 48) ? 36 : 24;
    display.drawStr(detailX, detailY, _detail);

    display.sendBuffer();
}
