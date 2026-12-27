/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/esp_heap_caps.h
 * Description: Host stand-in for ESP-IDF esp_heap_caps.h answering from HostEnvironment.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "HostEnvironment.hpp"

#define MALLOC_CAP_8BIT (1u << 2)

inline size_t heap_caps_get_free_size(uint32_t caps) {
    (void)caps;
    return hostEnvironment().freeHeapBytes;
}
