/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/SystemScreens.cpp
 * Description: Subject-feeding controllers for the 7 system XML screens
 *              (boot, configuring, wifi_wizard, ota, error, gate_helper,
 *              screensaver). Zero custom drawing.
 */

// Generated UI header first so u8g2gl_generated_config.h precedes defaults.
#include "ui.hpp"

#include "SystemScreens.hpp"
#include "../U8G2GLScreensaverController.hpp"

#include <Arduino.h>
#include <cstdio>
#include <cstring>

static char causeToPrefix(const U8G2GLPreconditionSnapshot& item, uint8_t animFrame) {
    if (item.cause == Cause::Met) {
        return '*';
    }
    if (item.cause == Cause::Connecting) {
        return ((animFrame % 20) < 10) ? '~' : '>';
    }
    if (item.severity == Severity::NeedsUser) {
        return '!';
    }
    if (item.cause == Cause::DependencyUnmet) {
        return '-';
    }
    if (item.cause == Cause::Indeterminate) {
        return '?';
    }
    return '>';
}

// =============================================================================
// BootScreenController
// =============================================================================

BootScreenController::BootScreenController(const char* appTitle, uint32_t splashDurationMs)
    : _appTitle(appTitle), _splashDurationMs(splashDurationMs) {}

u8g2gl_screen* BootScreenController::screen() {
    return &ui_screen_sys_boot;
}

const u8g2gl_screen* BootScreenController::screen() const {
    return &ui_screen_sys_boot;
}

uint32_t BootScreenController::_nowMs() const {
    return (_tickCb != nullptr) ? _tickCb() : static_cast<uint32_t>(millis());
}

void BootScreenController::setAppTitle(const char* title) {
    _appTitle = title;
}

void BootScreenController::activate(const char* version, const char* appTitle) {
    if (appTitle != nullptr) {
        _appTitle = appTitle;
    }
    _activated = true;
    _loading = false;
    _complete = false;
    _messageDurationMs = 0U;
    _progress = -1.0f;
    _splashStartMs = _nowMs();

    if (_appTitle != nullptr) {
        ui_set_sys_app_title(_appTitle);
    }

    char versionBuf[32];
    if (version != nullptr && version[0] != '\0') {
        snprintf(versionBuf, sizeof(versionBuf), "v%s", version);
    } else {
        snprintf(versionBuf, sizeof(versionBuf), "v0.0.0");
    }
    ui_set_sys_boot_version(versionBuf);
    ui_set_sys_boot_progress(0);
    ui_set_sys_boot_loading(false);
}

void BootScreenController::setStatus(const char* msg, float progress) {
    _complete = false;
    _messageDurationMs = 0U;
    _progress = progress;
    if (msg != nullptr) {
        ui_set_sys_boot_status(msg);
    }

    if (progress >= 0.0f) {
        float clamped = progress;
        if (clamped > 1.0f) {
            clamped = 1.0f;
        }
        ui_set_sys_boot_progress(static_cast<int32_t>(clamped * 100.0f));
    }

    if (!_loading && _activated && u8g2glElapsedMs(_nowMs(), _splashStartMs) >= _splashDurationMs) {
        _loading = true;
        ui_set_sys_boot_loading(true);
    }
}

void BootScreenController::showMessage(const char* message) {
    _complete = false;
    _loading = true;
    _messageDurationMs = 0U;
    ui_set_sys_boot_loading(true);
    ui_set_sys_boot_status(message != nullptr ? message : "");
    ui_set_sys_boot_progress(0);
}

void BootScreenController::showMessage(const char* message, uint32_t durationMs, uint32_t currentMs) {
    showMessage(message);
    if (durationMs > 0U) {
        _messageDurationMs = durationMs;
        _messageStartMs = currentMs;
    }
}

void BootScreenController::setComplete() {
    _complete = true;
    _messageDurationMs = 0U;
}

void BootScreenController::tick(uint32_t currentMillis) {
    if (_activated && !_loading &&
        u8g2glElapsedMs(currentMillis, _splashStartMs) >= _splashDurationMs) {
        _loading = true;
        ui_set_sys_boot_loading(true);
    }
    if (_messageDurationMs > 0U && !_complete &&
        u8g2glElapsedMs(currentMillis, _messageStartMs) >= _messageDurationMs) {
        _complete = true;
        _messageDurationMs = 0U;
    }
}

// =============================================================================
// ConfiguringScreenController
// =============================================================================

u8g2gl_screen* ConfiguringScreenController::screen() {
    return &ui_screen_sys_configuring;
}

const u8g2gl_screen* ConfiguringScreenController::screen() const {
    return &ui_screen_sys_configuring;
}

void ConfiguringScreenController::setConnectionInfo(const char* network, const char* url) {
    if (network != nullptr) {
        strncpy(_networkName, network, sizeof(_networkName) - 1);
        _networkName[sizeof(_networkName) - 1] = '\0';
    } else {
        _networkName[0] = '\0';
    }

    if (url != nullptr) {
        strncpy(_deviceUrl, url, sizeof(_deviceUrl) - 1);
        _deviceUrl[sizeof(_deviceUrl) - 1] = '\0';
    } else {
        _deviceUrl[0] = '\0';
    }

    _recomputeAndPublish();
}

void ConfiguringScreenController::updatePrecondition(const PreconditionHealthPayload& payload) {
    updatePrecondition(payload.name, payload.cause, payload.severity, payload.everMet, payload.role);
}

void ConfiguringScreenController::updatePrecondition(const char* name,
                                                     Cause cause,
                                                     Severity severity,
                                                     bool everMet,
                                                     PreconditionRole role) {
    if (name == nullptr) {
        return;
    }

    _dismissed = false;

    for (size_t i = 0; i < _snapshotCount; ++i) {
        if (strcmp(_snapshots[i].name, name) == 0) {
            _snapshots[i].cause = cause;
            _snapshots[i].severity = severity;
            _snapshots[i].everMet = everMet;
            _snapshots[i].met = (cause == Cause::Met);
            _snapshots[i].role = role;
            _recomputeAndPublish();
            return;
        }
    }

    if (_snapshotCount < MAX_PRECONDITIONS) {
        U8G2GLPreconditionSnapshot& slot = _snapshots[_snapshotCount++];
        strncpy(slot.name, name, sizeof(slot.name) - 1);
        slot.name[sizeof(slot.name) - 1] = '\0';
        slot.role = role;
        slot.cause = cause;
        slot.severity = severity;
        slot.everMet = everMet;
        slot.met = (cause == Cause::Met);
        _recomputeAndPublish();
    }
}

void ConfiguringScreenController::clear() {
    _snapshotCount = 0;
    _startupCount = 0;
    _startupMetCount = 0;
    _animFrame = 0;
    _networkName[0] = '\0';
    _deviceUrl[0] = '\0';
    _dismissed = false;
    _recomputeAndPublish();
}

void ConfiguringScreenController::dismiss() {
    _dismissed = true;
}

bool ConfiguringScreenController::_hasConnecting() const {
    for (size_t i = 0; i < _snapshotCount; ++i) {
        if (_snapshots[i].cause == Cause::Connecting) {
            return true;
        }
    }
    return false;
}

void ConfiguringScreenController::tick(uint32_t currentMillis) {
    if (_snapshotCount == 0 || !_hasConnecting()) {
        return;
    }

    if (u8g2glElapsedMs(currentMillis, _lastAnimMs) >= 50U) {
        _lastAnimMs = currentMillis;
        ++_animFrame;
        _recomputeAndPublish();
    }
}

void ConfiguringScreenController::_recomputeAndPublish() {
    _startupCount = 0;
    _startupMetCount = 0;

    uint8_t startupIndices[MAX_PRECONDITIONS];
    uint8_t opIndices[MAX_PRECONDITIONS];
    uint8_t startupNum = 0;
    uint8_t opNum = 0;

    for (size_t i = 0; i < _snapshotCount; ++i) {
        const auto& item = _snapshots[i];
        if (item.role == PreconditionRole::Startup || item.role == PreconditionRole::Both) {
            startupIndices[startupNum++] = static_cast<uint8_t>(i);
            ++_startupCount;
            if (item.met || item.cause == Cause::Met) {
                ++_startupMetCount;
            }
        } else {
            opIndices[opNum++] = static_cast<uint8_t>(i);
        }
    }

    uint8_t displayOrder[MAX_PRECONDITIONS];
    size_t displayCount = 0;
    for (uint8_t i = 0; i < startupNum; ++i) {
        displayOrder[displayCount++] = startupIndices[i];
    }
    for (uint8_t i = 0; i < opNum; ++i) {
        if (!_snapshots[opIndices[i]].met) {
            displayOrder[displayCount++] = opIndices[i];
        }
    }
    for (uint8_t i = 0; i < opNum; ++i) {
        if (_snapshots[opIndices[i]].met) {
            displayOrder[displayCount++] = opIndices[i];
        }
    }

    char rows[3][64] = {{0}, {0}, {0}};
    if (displayCount == 0) {
        snprintf(rows[0], sizeof(rows[0]), "Waiting...");
    } else if (displayCount <= 3) {
        for (size_t r = 0; r < displayCount; ++r) {
            const auto& item = _snapshots[displayOrder[r]];
            snprintf(rows[r], sizeof(rows[r]), "%c %s",
                     causeToPrefix(item, _animFrame), item.name);
        }
    } else {
        for (size_t r = 0; r < 2; ++r) {
            const auto& item = _snapshots[displayOrder[r]];
            snprintf(rows[r], sizeof(rows[r]), "%c %s",
                     causeToPrefix(item, _animFrame), item.name);
        }
        const unsigned overflow = static_cast<unsigned>(displayCount - 2);
        snprintf(rows[2], sizeof(rows[2]), "+%u more", overflow);
    }

    ui_set_sys_cfg_title("Configuring...");
    ui_set_sys_cfg_row_0(rows[0]);
    ui_set_sys_cfg_row_1(rows[1]);
    ui_set_sys_cfg_row_2(rows[2]);

    int32_t pct = 0;
    if (_startupCount > 0) {
        pct = static_cast<int32_t>(
            (static_cast<uint32_t>(_startupMetCount) * 100U) /
            static_cast<uint32_t>(_startupCount));
    }
    ui_set_sys_cfg_progress(pct);

    if (_deviceUrl[0] != '\0') {
        ui_set_sys_cfg_footer(_deviceUrl);
    } else if (_networkName[0] != '\0') {
        ui_set_sys_cfg_footer(_networkName);
    } else {
        ui_set_sys_cfg_footer("");
    }
}

// =============================================================================
// WiFiWizardScreenController
// =============================================================================

u8g2gl_screen* WiFiWizardScreenController::screen() {
    return &ui_screen_sys_wifi_wizard;
}

const u8g2gl_screen* WiFiWizardScreenController::screen() const {
    return &ui_screen_sys_wifi_wizard;
}

void WiFiWizardScreenController::configure(const char* ssid, const char* ip) {
    _dismissed = false;
    const char* safeSsid = (ssid != nullptr) ? ssid : "";
    const char* safeIp = (ip != nullptr && ip[0] != '\0') ? ip : "192.168.4.1";

    char ssidLine[48];
    snprintf(ssidLine, sizeof(ssidLine), "SSID: %s", safeSsid);

    char urlLine[48];
    snprintf(urlLine, sizeof(urlLine), "visit: http://%s", safeIp);

    ui_set_sys_wifi_title("Connect to WiFi:");
    ui_set_sys_wifi_ssid(ssidLine);
    ui_set_sys_wifi_url(urlLine);
}

// =============================================================================
// OtaProgressScreenController
// =============================================================================

u8g2gl_screen* OtaProgressScreenController::screen() {
    return &ui_screen_sys_ota;
}

const u8g2gl_screen* OtaProgressScreenController::screen() const {
    return &ui_screen_sys_ota;
}

uint32_t OtaProgressScreenController::_nowMs() const {
    return (_tickCb != nullptr) ? _tickCb() : static_cast<uint32_t>(millis());
}

void OtaProgressScreenController::setProgress(float progress, const char* status) {
    _complete = false;
    _failed = false;

    float clamped = progress;
    if (clamped < 0.0f) {
        clamped = 0.0f;
    }
    if (clamped > 1.0f) {
        clamped = 1.0f;
    }

    ui_set_sys_ota_title("Firmware Update");
    ui_set_sys_ota_progress(static_cast<int32_t>(clamped * 100.0f));
    if (status != nullptr) {
        ui_set_sys_ota_status(status);
    }
}

void OtaProgressScreenController::setComplete(bool success, const char* status) {
    _complete = true;
    _failed = !success;
    if (_failed) {
        _failedAtMs = _nowMs();
        ui_set_sys_ota_status((status != nullptr && status[0] != '\0') ? status : "FAILED");
    }
}

void OtaProgressScreenController::reset() {
    _complete = false;
    _failed = false;
    _failedAtMs = 0U;
    ui_set_sys_ota_title("Firmware Update");
    ui_set_sys_ota_progress(0);
    ui_set_sys_ota_status("Checking for updates...");
}

bool OtaProgressScreenController::isExpired() const {
    if (!_complete) {
        return false;
    }
    if (!_failed) {
        return true;
    }
    return u8g2glElapsedMs(_nowMs(), _failedAtMs) >= kFailureTimeoutMs;
}

// =============================================================================
// ErrorScreenController
// =============================================================================

u8g2gl_screen* ErrorScreenController::screen() {
    return &ui_screen_sys_error;
}

const u8g2gl_screen* ErrorScreenController::screen() const {
    return &ui_screen_sys_error;
}

void ErrorScreenController::showError(const char* title,
                                      const char* message,
                                      const char* code,
                                      bool fatal) {
    _fatal = fatal;
    _dismissed = false;

    ui_set_sys_error_title((title != nullptr && title[0] != '\0') ? title : "ERROR");
    ui_set_sys_error_message(message != nullptr ? message : "");

    if (code != nullptr && code[0] != '\0') {
        ui_set_sys_error_code(code);
    } else if (fatal) {
        ui_set_sys_error_code("System halted");
    } else {
        ui_set_sys_error_code("");
    }
}

// =============================================================================
// GateHelperScreenController
// =============================================================================

u8g2gl_screen* GateHelperScreenController::screen() {
    return &ui_screen_sys_gate_helper;
}

const u8g2gl_screen* GateHelperScreenController::screen() const {
    return &ui_screen_sys_gate_helper;
}

void GateHelperScreenController::configure(const char* gateName,
                                           const char* helpText,
                                           const char* deviceIP) {
    _dismissed = false;

    ui_set_sys_gate_title((gateName != nullptr && gateName[0] != '\0') ? gateName : "Configuration");
    ui_set_sys_gate_help(helpText != nullptr ? helpText : "");

    if (deviceIP != nullptr && deviceIP[0] != '\0') {
        char urlLine[48];
        snprintf(urlLine, sizeof(urlLine), "http://%s", deviceIP);
        ui_set_sys_gate_url(urlLine);
    } else {
        ui_set_sys_gate_url("");
    }
}

// =============================================================================
// ScreensaverScreenController
// =============================================================================

u8g2gl_screen* ScreensaverScreenController::screen() {
    return &ui_screen_sys_screensaver;
}

const u8g2gl_screen* ScreensaverScreenController::screen() const {
    return &ui_screen_sys_screensaver;
}
