/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/Print.h
 * Description: Minimal Print base class required by U8g2lib.h when ARDUINO is defined.
 */

#pragma once

#include <cstddef>
#include <cstdint>

class Print {
public:
    virtual ~Print() = default;
    virtual size_t write(uint8_t value) = 0;

    virtual size_t write(const uint8_t* buffer, size_t size) {
        size_t written = 0;
        while (size > 0) {
            written += write(*buffer++);
            --size;
        }
        return written;
    }

    size_t print(const char* text) {
        size_t length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        return write(reinterpret_cast<const uint8_t*>(text), length);
    }

    size_t println(const char* text) {
        size_t written = print(text);
        written += write('\n');
        return written;
    }

    size_t println() {
        return write('\n');
    }
};
