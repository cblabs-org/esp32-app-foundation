/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/shim/HostEnvironment.cpp
 * Description: Storage for HostEnvironment plus millis() and harnessBuildVersion().
 */

#include "HostEnvironment.hpp"
#include "Arduino.h"

HostEnvironment& hostEnvironment() {
    static HostEnvironment environment;
    return environment;
}

unsigned long millis() {
    return hostEnvironment().millis;
}

const char* harnessBuildVersion() {
    return hostEnvironment().buildVersion.c_str();
}
