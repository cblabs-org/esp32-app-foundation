/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp
 * Description: System telemetry carousel screen driven by U8G2GL subjects
 *              (ui_screen_diagnostics). Separates platform reads from pure
 *              formatting so host tests can verify row text deterministically.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "../IU8G2GLScreen.hpp"

class WifiManager;

constexpr size_t DIAGNOSTICS_NAME_CAPACITY = 64;
constexpr size_t DIAGNOSTICS_IP_CAPACITY = 16;

/**
 * @brief Platform inputs captured during one diagnostics refresh.
 */
struct DiagnosticsInputs {
    bool wifiConnected = false;
    bool apMode = false;
    char hostname[DIAGNOSTICS_NAME_CAPACITY] = {0};
    char ssid[DIAGNOSTICS_NAME_CAPACITY] = {0};
    char ip[DIAGNOSTICS_IP_CAPACITY] = {0};
    uint32_t uptimeMs = 0U;
    size_t freeHeapBytes = 0;
};

/**
 * @brief Formatted telemetry rows matching the XML subject lengths.
 */
struct DiagnosticsLines {
    char wifi[64] = {0};
    char uptime[32] = {0};
    char heap[48] = {0};
};

/**
 * @brief Read WiFi state, uptime, and heap into a DiagnosticsInputs snapshot.
 *
 * Uses thread-safe WifiManager copy accessors (copySSID / copyHostname).
 */
DiagnosticsInputs readDiagnosticsInputs(WifiManager* wifiManager);

/**
 * @brief Format diagnostics telemetry rows purely from DiagnosticsInputs.
 */
void formatDiagnostics(const DiagnosticsInputs& inputs, DiagnosticsLines& lines);

/**
 * @brief U8G2GL screen controller for ui_screen_diagnostics.
 */
class DiagnosticsScreen : public IU8G2GLScreen {
public:
    DiagnosticsScreen() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return "APP: Diagnostics"; }

    /**
     * @brief Inject WifiManager and publish the initial hostname subject.
     */
    void configure(WifiManager* wifiManager);

    /**
     * @brief Refresh telemetry subjects immediately on first tick and every 1 second thereafter.
     */
    void tick(uint32_t currentMillis) override;

private:
    WifiManager* _wifiManager = nullptr;
    uint32_t _lastRefreshMs = 0U;
    bool _hasRefreshed = false;
    static constexpr uint32_t REFRESH_INTERVAL_MS = 1000U;
};
