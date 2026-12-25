/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/screens/SystemScreens.hpp
 * Description: Thin subject-feeding IU8G2GLScreen controllers (zero custom
 *              drawing) for the 7 contracted system XML screens.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "../IU8G2GLScreen.hpp"
#include "interfaces/IPrecondition.hpp"
#include "events/PreconditionHealthPayload.hpp"

using u8g2gl_tick_cb_t = uint32_t (*)();

/**
 * @brief Snapshot of a precondition entry displayed on sys_configuring.
 */
struct U8G2GLPreconditionSnapshot {
    char name[32] = "";
    PreconditionRole role = PreconditionRole::Operational;
    Cause cause = Cause::NotConfigured;
    Severity severity = Severity::NeedsUser;
    bool met = false;
    bool everMet = false;
};

/**
 * @brief Controller for ui_screen_sys_boot ("SYS: Boot").
 */
class BootScreenController : public IU8G2GLScreen {
public:
    static constexpr unsigned long DEFAULT_SPLASH_DURATION_MS = 3000;

    explicit BootScreenController(const char* appTitle = nullptr,
                                  unsigned long splashDurationMs = DEFAULT_SPLASH_DURATION_MS);

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return _complete; }
    const char* getScreenName() const override { return "SYS: Boot"; }
    void tick(uint32_t currentMillis) override;

    void activate(const char* version, const char* appTitle = nullptr);
    void setStatus(const char* msg, float progress = -1.0f);
    void showMessage(const char* message);
    void setComplete();

    void setAppTitle(const char* title);
    const char* getAppTitle() const { return _appTitle; }
    void setSplashDurationMs(unsigned long ms) { _splashDurationMs = ms; }
    unsigned long getSplashDurationMs() const { return _splashDurationMs; }
    void setTickSource(u8g2gl_tick_cb_t cb) { _tickCb = cb; }
    bool isLoading() const { return _loading; }

private:
    unsigned long _nowMs() const;

    const char* _appTitle = nullptr;
    unsigned long _splashDurationMs = DEFAULT_SPLASH_DURATION_MS;
    unsigned long _splashStartMs = 0;
    float _progress = -1.0f;
    bool _activated = false;
    bool _loading = false;
    bool _complete = false;
    u8g2gl_tick_cb_t _tickCb = nullptr;
};

/**
 * @brief Controller for ui_screen_sys_configuring ("SYS: Configuring").
 */
class ConfiguringScreenController : public IU8G2GLScreen {
public:
    static constexpr size_t MAX_PRECONDITIONS = 12;

    ConfiguringScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return _dismissed; }
    const char* getScreenName() const override { return "SYS: Configuring"; }
    void tick(uint32_t currentMillis) override;

    void setActionableGateName(const char* gateName);
    const char* getActionableGateName() const { return _actionableGateName; }

    void setConnectionInfo(const char* network, const char* url);
    void updatePrecondition(const PreconditionHealthPayload& payload);
    void updatePrecondition(const char* name,
                            Cause cause,
                            Severity severity,
                            bool everMet = false,
                            PreconditionRole role = PreconditionRole::Startup);
    void clear();
    void dismiss();

    uint8_t getStartupCount() const { return _startupCount; }
    uint8_t getStartupMetCount() const { return _startupMetCount; }
    int getTotalPreconditions() const { return static_cast<int>(_snapshotCount); }

private:
    void _recomputeAndPublish();
    bool _hasConnecting() const;

    U8G2GLPreconditionSnapshot _snapshots[MAX_PRECONDITIONS];
    size_t _snapshotCount = 0;
    uint8_t _startupCount = 0;
    uint8_t _startupMetCount = 0;
    uint8_t _animFrame = 0;
    unsigned long _lastAnimMs = 0;
    const char* _actionableGateName = nullptr;
    char _networkName[33] = "";
    char _deviceUrl[48] = "";
    bool _dismissed = false;
};

/**
 * @brief Controller for ui_screen_sys_wifi_wizard ("SYS: WiFi Wizard").
 */
class WiFiWizardScreenController : public IU8G2GLScreen {
public:
    WiFiWizardScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return _dismissed; }
    const char* getScreenName() const override { return "SYS: WiFi Wizard"; }

    void configure(const char* ssid, const char* ip = "192.168.4.1");
    void dismiss() { _dismissed = true; }

private:
    bool _dismissed = false;
};

/**
 * @brief Controller for ui_screen_sys_ota ("SYS: OTA Progress").
 */
class OtaProgressScreenController : public IU8G2GLScreen {
public:
    static constexpr unsigned long kFailureTimeoutMs = 10000;

    OtaProgressScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override;
    const char* getScreenName() const override { return "SYS: OTA Progress"; }

    void setProgress(float progress, const char* status);
    void setComplete(bool success);
    void reset();
    void setTickSource(u8g2gl_tick_cb_t cb) { _tickCb = cb; }

private:
    unsigned long _nowMs() const;

    bool _complete = false;
    bool _failed = false;
    unsigned long _failedAtMs = 0;
    u8g2gl_tick_cb_t _tickCb = nullptr;
};

/**
 * @brief Controller for ui_screen_sys_error ("SYS: Error").
 */
class ErrorScreenController : public IU8G2GLScreen {
public:
    ErrorScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return _dismissed && !_fatal; }
    const char* getScreenName() const override { return "SYS: Error"; }

    void showError(const char* title, const char* message, const char* code = "", bool fatal = false);
    void dismiss() { _dismissed = true; }
    bool isFatal() const { return _fatal; }

private:
    bool _fatal = false;
    bool _dismissed = false;
};

/**
 * @brief Controller for ui_screen_sys_gate_helper ("SYS: Gate Helper").
 */
class GateHelperScreenController : public IU8G2GLScreen {
public:
    GateHelperScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return _dismissed; }
    const char* getScreenName() const override { return "SYS: Gate Helper"; }

    void configure(const char* gateName, const char* helpText, const char* deviceIP);
    void dismiss() { _dismissed = true; }

private:
    bool _dismissed = false;
};

/**
 * @brief Controller for ui_screen_sys_screensaver ("SYS: Screensaver").
 */
class ScreensaverScreenController : public IU8G2GLScreen {
public:
    ScreensaverScreenController() = default;

    u8g2gl_screen* screen() override;
    const u8g2gl_screen* screen() const override;
    bool isExpired() const override { return !_active; }
    const char* getScreenName() const override { return "SYS: Screensaver"; }

    void activate() { _active = true; }
    void deactivate() { _active = false; }
    bool isActive() const { return _active; }

private:
    bool _active = false;
};
