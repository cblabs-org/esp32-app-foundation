/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/WifiManager.hpp
 * Description: Host stand-in for modules/WifiManager/WifiManager.hpp exposing
 *              the thread-safe copyHostname(), copySSID(), and getAPMode() APIs.
 */

#pragma once

#include <Arduino.h>
#include <cstddef>
#include <cstdio>

#include "HostEnvironment.hpp"

class WifiManager {
public:
    void copyHostname(char* buf, size_t len) const {
        if (buf == nullptr || len == 0) {
            return;
        }
        snprintf(buf, len, "%s", hostEnvironment().hostname.c_str());
    }

    void copySSID(char* buf, size_t len) const {
        if (buf == nullptr || len == 0) {
            return;
        }
        snprintf(buf, len, "%s", hostEnvironment().ssid.c_str());
    }

    bool getAPMode() const {
        return hostEnvironment().apMode;
    }
};
