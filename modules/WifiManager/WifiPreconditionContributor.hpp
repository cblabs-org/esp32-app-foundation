/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/WifiManager/WifiPreconditionContributor.hpp
 * Description: Built-in IPreconditionContributor implementation that registers
 *              the WiFi Station precondition (Startup role).
 *
 * Exported Classes:
 * - WifiPreconditionContributor: Contributes WiFi Station precondition
 *   - registerPreconditions(): Registers WiFi Station Startup precondition
 */

#pragma once

#include "interfaces/IPreconditionContributor.hpp"
#include "interfaces/IPreconditionRegistry.hpp"
#include "WifiManager.hpp"
#include <cstdio>

/**
 * @brief Contributes the WiFi Station prerequisite to IPreconditionRegistry.
 *
 * WiFi Station remains Startup role — without network connectivity, there is no
 * portal or remote configuration available, so other services cannot be resolved.
 *
 * Evaluates:
 * - Ready && !APMode => Met
 * - APMode => FallbackEngaged (Degraded)
 * - hasCredentials() => Connecting (Transient)
 * - Otherwise => NotConfigured (NeedsUser)
 */
class WifiPreconditionContributor : public IPreconditionContributor {
public:
    /**
     * @brief Construct with a reference to the WifiManager to query.
     * @param wifi Reference to the Application's WifiManager instance.
     */
    explicit WifiPreconditionContributor(const WifiManager& wifi) : _wifi(wifi) {}

    /** @brief Configure lifecycle role for WIFI_STATION (default PreconditionRole::Both). */
    void setRole(PreconditionRole role) { _role = role; }

    /** @brief Configure whether WiFi is disabled by application configuration. */
    void setDisabled(bool disabled) { _disabled = disabled; }

    /**
     * @brief Register the WiFi Station precondition with the registry.
     * @param reg Target IPreconditionRegistry instance.
     */
    void registerPreconditions(IPreconditionRegistry& reg) override {
        const PreconditionRole effectiveRole = _disabled ? PreconditionRole::Operational : _role;
        reg.add(PreconditionNames::WIFI_STATION, effectiveRole,
            [](void* ctx) -> PreconditionStatus {
                auto* self = static_cast<WifiPreconditionContributor*>(ctx);
                if (self->_disabled)
                    return {false, Cause::Unavailable};
                if (self->_wifi.isReady() && !self->_wifi.getAPMode())
                    return {true, Cause::Met};
                if (self->_wifi.getAPMode())
                    return {false, Cause::FallbackEngaged};
                if (self->_wifi.hasCredentials())
                    return {false, Cause::Connecting};
                return {false, Cause::NotConfigured};
            },
            [](Cause c, char* buf, size_t len, void* ctx) {
                auto* self = static_cast<WifiPreconditionContributor*>(ctx);
                switch (c) {
                    case Cause::Unavailable:
                        snprintf(buf, len, "WiFi disabled by configuration");
                        break;
                    case Cause::NotConfigured:
                        snprintf(buf, len, "Connect to the device WiFi to configure");
                        break;
                    case Cause::Connecting: {
                        char ssid[33];
                        self->_wifi.copySSID(ssid, sizeof(ssid));
                        snprintf(buf, len, "Connecting to %s...", ssid);
                        break;
                    }
                    case Cause::FallbackEngaged: {
                        char apSsid[33];
                        self->_wifi.copyAPSSID(apSsid, sizeof(apSsid));
                        snprintf(buf, len, "Can't reach your network. Connect to %s",
                                 apSsid);
                        break;
                    }
                    case Cause::Rejected:
                        snprintf(buf, len, "WiFi password was refused");
                        break;
                    default:
                        snprintf(buf, len, "WiFi unavailable");
                        break;
                }
            },
            this);
    }

private:
    const WifiManager& _wifi; ///< Reference to WifiManager
    PreconditionRole _role = PreconditionRole::Both;
    bool _disabled = false;
};
