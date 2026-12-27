/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_diagnostics.cpp
 * Description: Unit tests for pure formatDiagnostics() covering connected
 *              ASCII pipe separator (" | "), AP mode, disconnected, uptime
 *              formatting, heap KB + BUILD_VERSION, and long SSID safety.
 */

#include <gtest/gtest.h>
#include <ArduinoJson.h>

#include "ui.hpp"
#include <Arduino.h>
#include <WiFi.h>
#include <cstdio>
#include <cstring>

#include "WifiManager.hpp"
#include "U8G2GLDisplay/screens/DiagnosticsScreen.hpp"

TEST(DiagnosticsTest, ConnectedUsesAsciiPipeSeparatorUptimeAndHeap) {
    DiagnosticsInputs inputs;
    inputs.wifiConnected = true;
    inputs.apMode = false;
    snprintf(inputs.ssid, sizeof(inputs.ssid), "MyNetwork");
    snprintf(inputs.ip, sizeof(inputs.ip), "192.168.1.42");
    inputs.uptimeMs = (2UL * 3600UL + 14UL * 60UL + 36UL) * 1000UL;
    inputs.freeHeapBytes = 278UL * 1024UL;

    DiagnosticsLines lines;
    formatDiagnostics(inputs, lines);

    EXPECT_STREQ(lines.wifi, "MyNetwork | 192.168.1.42");
    EXPECT_STREQ(lines.uptime, "Up: 2h 14m 36s");

    char expectedHeap[48];
    snprintf(expectedHeap, sizeof(expectedHeap), "Heap: 278KB  v%s", BUILD_VERSION);
    EXPECT_STREQ(lines.heap, expectedHeap);
}

TEST(DiagnosticsTest, ApModeUsesHostnameAndDefaultApIpWithAsciiPipe) {
    DiagnosticsInputs inputs;
    inputs.wifiConnected = false;
    inputs.apMode = true;
    snprintf(inputs.hostname, sizeof(inputs.hostname), "esp32-foundation");
    inputs.uptimeMs = 42UL * 1000UL;
    inputs.freeHeapBytes = 301UL * 1024UL;

    DiagnosticsLines lines;
    formatDiagnostics(inputs, lines);

    EXPECT_STREQ(lines.wifi, "AP: esp32-foundation | 192.168.4.1");
    EXPECT_STREQ(lines.uptime, "Up: 0h 0m 42s");

    char expectedHeap[48];
    snprintf(expectedHeap, sizeof(expectedHeap), "Heap: 301KB  v%s", BUILD_VERSION);
    EXPECT_STREQ(lines.heap, expectedHeap);
}

TEST(DiagnosticsTest, DisconnectedReportsNotConnected) {
    DiagnosticsInputs inputs;
    inputs.wifiConnected = false;
    inputs.apMode = false;
    inputs.uptimeMs = (3UL * 60UL + 5UL) * 1000UL;
    inputs.freeHeapBytes = 290UL * 1024UL;

    DiagnosticsLines lines;
    formatDiagnostics(inputs, lines);

    EXPECT_STREQ(lines.wifi, "WiFi: Not connected");
    EXPECT_STREQ(lines.uptime, "Up: 0h 3m 5s");
}

TEST(DiagnosticsTest, LongSsidTruncatesSafelyWithoutOverflow) {
    DiagnosticsInputs inputs;
    inputs.wifiConnected = true;
    memset(inputs.ssid, 'A', sizeof(inputs.ssid) - 1);
    inputs.ssid[sizeof(inputs.ssid) - 1] = '\0';
    snprintf(inputs.ip, sizeof(inputs.ip), "10.100.200.250");
    inputs.uptimeMs = (99UL * 3600UL + 59UL * 60UL + 59UL) * 1000UL;
    inputs.freeHeapBytes = 4UL * 1024UL;

    DiagnosticsLines lines;
    memset(lines.wifi, 0xCC, sizeof(lines.wifi));
    formatDiagnostics(inputs, lines);

    EXPECT_EQ(lines.wifi[sizeof(lines.wifi) - 1], '\0');
    EXPECT_EQ(strlen(lines.wifi), sizeof(lines.wifi) - 1);
    EXPECT_STREQ(lines.uptime, "Up: 99h 59m 59s");
}

TEST(DiagnosticsTest, ReadDiagnosticsInputsNullWifiManagerReturnsSafeDefaults) {
    WiFi.resetTestStubs();
    WiFi.stub_is_connected = false;
    setMockMillis(12345UL);

    const DiagnosticsInputs inputs = readDiagnosticsInputs(nullptr);

    EXPECT_FALSE(inputs.wifiConnected);
    EXPECT_FALSE(inputs.apMode);
    EXPECT_STREQ(inputs.ssid, "");
    EXPECT_STREQ(inputs.hostname, "");
    EXPECT_STREQ(inputs.ip, "");
    EXPECT_EQ(inputs.uptimeMs, 12345UL);
    EXPECT_GT(inputs.freeHeapBytes, 0U);

    WiFi.resetTestStubs();
    setMockMillis(0);
}

TEST(DiagnosticsTest, DiagnosticsScreenRefreshesImmediatelyBelowOneSecondAndUpdatesHostname) {
    ui_init();
    WiFi.resetTestStubs();
    WiFi.stub_is_connected = true;
    WiFi.stub_status = WL_CONNECTED;
    WiFi.stub_local_ip = IPAddress(10, 20, 30, 40);
    setMockMillis(100UL);

    WifiManager wifi;
    {
        JsonDocument cfgDoc;
        JsonObject cfg = cfgDoc.to<JsonObject>();
        cfg["ssid"] = "LabNet";
        cfg["hostname"] = "node-alpha";
        wifi.applyConfig(cfg);
    }

    DiagnosticsScreen diag;
    diag.configure(&wifi);
    EXPECT_STREQ(ui_subject_diag_hostname.get(), "node-alpha");

    // First tick at < 1000 ms must refresh immediately via _hasRefreshed and
    // format WiFi.localIP() octets directly.
    diag.tick(100U);
    EXPECT_STREQ(ui_subject_diag_hostname.get(), "node-alpha");
    EXPECT_STREQ(ui_subject_diag_wifi.get(), "LabNet | 10.20.30.40");
    EXPECT_STREQ(ui_subject_diag_uptime.get(), "Up: 0h 0m 0s");
    EXPECT_NE(strstr(ui_subject_diag_heap.get(), "Heap: "), nullptr);

    // Update hostname and verify subsequent tick (>= 1000 ms later) refreshes diag_hostname.
    {
        JsonDocument cfgDoc;
        JsonObject cfg = cfgDoc.to<JsonObject>();
        cfg["hostname"] = "node-beta";
        wifi.applyConfig(cfg);
    }

    // Before 1000 ms elapsed, still rate-limited.
    diag.tick(900U);
    EXPECT_STREQ(ui_subject_diag_hostname.get(), "node-alpha");

    setMockMillis(1100UL);
    diag.tick(1100U);
    EXPECT_STREQ(ui_subject_diag_hostname.get(), "node-beta");
    EXPECT_STREQ(ui_subject_diag_uptime.get(), "Up: 0h 0m 1s");

    WiFi.resetTestStubs();
    setMockMillis(0);
}
