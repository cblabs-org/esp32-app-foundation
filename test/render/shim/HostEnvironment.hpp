/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/HostEnvironment.hpp
 * Description: Process-wide fixed inputs consumed by the host render harness
 *              shims (Arduino.h, WiFi.h, WifiManager.hpp, esp_heap_caps.h).
 */

#pragma once

#include <cstddef>
#include <string>

struct HostEnvironment {
    unsigned long millis = 0;
    bool wifiConnected = false;
    std::string localIP;
    std::size_t freeHeapBytes = 0;
    std::string hostname;
    std::string ssid;
    bool apMode = false;
    std::string buildVersion;
};

HostEnvironment& hostEnvironment();
