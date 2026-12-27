/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/DiagnosticsScreen.cpp
 * Description: Implementation of DiagnosticsScreen: reads platform state via
 *              thread-safe WifiManager copy accessors, formats rows using an
 *              ASCII pipe separator (" | "), and publishes to
 *              ui_subject_diag_* subjects.
 */

// Generated UI header first so u8g2gl_generated_config.h precedes defaults.
#include "ui.hpp"

#include "DiagnosticsScreen.hpp"
#include "../U8G2GLScreensaverController.hpp"

#include <cstdio>
#include <cstring>

#include <Arduino.h>
#include <WiFi.h>
#include "WifiManager.hpp"
#include "esp_heap_caps.h"

DiagnosticsInputs readDiagnosticsInputs(WifiManager* wifiManager) {
    DiagnosticsInputs inputs;

    inputs.wifiConnected = WiFi.isConnected();
    if (wifiManager != nullptr) {
        wifiManager->copyHostname(inputs.hostname, sizeof(inputs.hostname));
        if (inputs.wifiConnected) {
            wifiManager->copySSID(inputs.ssid, sizeof(inputs.ssid));
        } else {
            inputs.apMode = wifiManager->getAPMode();
        }
    }
    if (inputs.wifiConnected) {
        const IPAddress ip = WiFi.localIP();
        snprintf(inputs.ip, sizeof(inputs.ip), "%u.%u.%u.%u",
                 static_cast<unsigned>(ip[0]),
                 static_cast<unsigned>(ip[1]),
                 static_cast<unsigned>(ip[2]),
                 static_cast<unsigned>(ip[3]));
    }

    inputs.uptimeMs = static_cast<uint32_t>(millis());
    inputs.freeHeapBytes = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    return inputs;
}

void formatDiagnostics(const DiagnosticsInputs& inputs, DiagnosticsLines& lines) {
    if (inputs.wifiConnected) {
        snprintf(lines.wifi, sizeof(lines.wifi), "%s | %s", inputs.ssid, inputs.ip);
    } else if (inputs.apMode) {
        snprintf(lines.wifi, sizeof(lines.wifi), "AP: %s | 192.168.4.1", inputs.hostname);
    } else {
        snprintf(lines.wifi, sizeof(lines.wifi), "WiFi: Not connected");
    }

    const unsigned long totalSeconds = static_cast<unsigned long>(inputs.uptimeMs / 1000U);
    const unsigned long hours = totalSeconds / 3600UL;
    const unsigned long minutes = (totalSeconds % 3600UL) / 60UL;
    const unsigned long seconds = totalSeconds % 60UL;
    snprintf(lines.uptime, sizeof(lines.uptime), "Up: %luh %lum %lus", hours, minutes, seconds);

    const unsigned long freeHeapKB = static_cast<unsigned long>(inputs.freeHeapBytes / 1024U);
    snprintf(lines.heap, sizeof(lines.heap), "Heap: %luKB  v%s",
             freeHeapKB, BUILD_VERSION);
}

u8g2gl_screen* DiagnosticsScreen::screen() {
    return &ui_screen_diagnostics;
}

const u8g2gl_screen* DiagnosticsScreen::screen() const {
    return &ui_screen_diagnostics;
}

void DiagnosticsScreen::configure(WifiManager* wifiManager) {
    _wifiManager = wifiManager;
    _hasRefreshed = false;
    if (_wifiManager != nullptr) {
        char hostname[DIAGNOSTICS_NAME_CAPACITY] = {0};
        _wifiManager->copyHostname(hostname, sizeof(hostname));
        ui_set_diag_hostname(hostname);
    }
}

void DiagnosticsScreen::tick(uint32_t currentMillis) {
    if (_wifiManager == nullptr) {
        return;
    }

    if (!_hasRefreshed || u8g2glElapsedMs(currentMillis, _lastRefreshMs) >= REFRESH_INTERVAL_MS) {
        _hasRefreshed = true;
        _lastRefreshMs = currentMillis;

        const DiagnosticsInputs inputs = readDiagnosticsInputs(_wifiManager);
        DiagnosticsLines lines;
        formatDiagnostics(inputs, lines);
        if (inputs.hostname[0] != '\0') {
            ui_set_diag_hostname(inputs.hostname);
        }
        ui_set_diag_wifi(lines.wifi);
        ui_set_diag_uptime(lines.uptime);
        ui_set_diag_heap(lines.heap);
    }
}
