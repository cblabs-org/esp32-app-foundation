/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/Arduino.h
 * Description: Minimal host Arduino shim for U8g2lib.h and U8G2GLDisplay
 *              screen controllers.
 */

#pragma once

#ifndef U8X8_NO_HW_SPI
#define U8X8_NO_HW_SPI
#endif
#ifndef U8X8_NO_HW_I2C
#define U8X8_NO_HW_I2C
#endif

#include <cstddef>
#include <cstdint>
#include <cstring>

#ifndef INPUT
#define INPUT 0x0
#endif
#ifndef OUTPUT
#define OUTPUT 0x1
#endif
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 0x2
#endif
#ifndef LOW
#define LOW 0x0
#endif
#ifndef HIGH
#define HIGH 0x1
#endif

unsigned long millis();
const char* harnessBuildVersion();
inline void yield() {}
inline void delay(uint32_t) {}
inline void delayMicroseconds(uint32_t) {}
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t) { return LOW; }
