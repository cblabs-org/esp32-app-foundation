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

private:
    std::string _text;
};

class WiFiClass {
public:
    bool isConnected() const { return hostEnvironment().wifiConnected; }
    IPAddress localIP() const { return IPAddress(hostEnvironment().localIP); }
};

inline WiFiClass WiFi;
