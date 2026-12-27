/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/WiFi.h
 * Description: Host stand-in for Arduino WiFi singleton answering from HostEnvironment.
 */

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>

#include "HostEnvironment.hpp"

class String {
public:
    explicit String(std::string text) : _text(std::move(text)) {}
    const char* c_str() const { return _text.c_str(); }

private:
    std::string _text;
};

class IPAddress {
public:
    explicit IPAddress(std::string text) : _text(std::move(text)) {}
    String toString() const { return String(_text); }
    uint8_t operator[](int index) const {
        if (index < 0 || index > 3 || _text.empty() || _text[0] < '0' || _text[0] > '9') {
            return 0;
        }
        unsigned int octets[4] = {0, 0, 0, 0};
        char extra = '\0';
        if (std::sscanf(_text.c_str(), "%u.%u.%u.%u%c",
                        &octets[0], &octets[1], &octets[2], &octets[3], &extra) != 4) {
            return 0;
        }
        for (unsigned int v : octets) {
            if (v > 255U) {
                return 0;
            }
        }
        return static_cast<uint8_t>(octets[index]);
    }

private:
    std::string _text;
};

class WiFiClass {
public:
    bool isConnected() const { return hostEnvironment().wifiConnected; }
    IPAddress localIP() const { return IPAddress(hostEnvironment().localIP); }
};

inline WiFiClass WiFi;
