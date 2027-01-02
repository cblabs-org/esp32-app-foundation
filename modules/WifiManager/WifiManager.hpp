/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/WifiManager/WifiManager.hpp
 * Description: Wi-Fi credentials management and connection state machine.
 *              Handles AP captive portal, connection recovery, and mesh roaming.
 *
 *              Connection policy (issue #236):
 *              - No credentials (first boot): setup AP in WIFI_AP mode with the
 *                portal auth bypass (isSetupMode()). After 1 h of portal
 *                inactivity Wi-Fi is switched off (unchanged behaviour).
 *              - Credentials stored: STA-first. A failed/timed-out attempt (15 s)
 *                never switches to AP-only mode; STA is retried indefinitely with
 *                backoff delays of 5 s, 10 s, 30 s, then every 60 s.
 *              - Credentials stored and STA down continuously for > 3 min: a
 *                fallback captive AP is started in WIFI_AP_STA mode so STA keeps
 *                retrying. Portal auth stays ENFORCED. The AP is torn down as soon
 *                as STA reconnects; after 1 h of AP inactivity only the fallback
 *                AP is dropped — Wi-Fi is never switched off.
 *
 *              Mesh Roaming and AP Selection:
 *              - Uses all-channel scan (WIFI_ALL_CHANNEL_SCAN) sorted by signal
 *                strength (WIFI_CONNECT_AP_BY_SIGNAL) during connection so the
 *                device always associates with the strongest AP at boot/reconnect.
 *              - 802.11k/v roaming (BTM, RRM) is enabled via CONFIG_ESP_WIFI_11KV_SUPPORT
 *                in sdkconfig.defaults. WifiManager advertises rm_enabled/btm_enabled
 *                (keeping 802.11r ft_enabled off), monitors WIFI_EVENT_STA_BSS_RSSI_LOW,
 *                and triggers RRM neighbor report + BTM query from tick() with stepped
 *                hysteresis and cooldown suppression (pure 11k/v — no fallback scan).
 *
 *              Implements IConfigurable via ConfigManager gateway pattern:
 *              - Namespace: "wifi" (config stored at /mod/wifi.json)
 *              - Schema version: 1
 *              - Hostname is stored in the wifi config section
 *
 *              RESTful API endpoints (PR-04a/WO1):
 *              - GET  /api/wifi/status  — connection status + diagnostics
 *              - GET  /api/wifi/scan    — async WiFi scan with dedup
 *              - POST /api/wifi/test    — test credentials without saving
 *              - POST /api/wifi/connect — save credentials + deferred restart
 *              - POST /api/wifi/forget  — erase credentials + restart to AP
 *
 * Exported Functions/Classes:
 * - WifiManager: Standard ESP32 WiFi lifecycle manager.
 *
 *   Lifecycle:
 *   - begin():              Connects to station or initializes AP recovery mode.
 *   - tick():               State machine for connection monitoring.  [ITickable]
 *
 *   Custom Methods:
 *   - updateWiFi():         Persists new credentials and restarts the WiFi state machine.
 *   - testConnection():     Validation probe for new credentials.
 *   - setConfigManager():   Wire the ConfigManager pointer for save operations.
 *   - setKeyManager():      Wire the KeyManager pointer for encrypted password storage.
 *   - setDefaultHostname(): App-supplied factory default hostname (used by resetConfig()).
 *   - getHostname():        Current effective hostname (single source of truth for the framework).
 *
 *   IConfigurable (namespace: "wifi", schema v1):
 *   - getConfigNamespace(): Return "wifi"
 *   - getSchemaVersion():   Return 1
 *   - applyConfig():        Apply WiFi config from JSON section
 *   - serializeConfig():    Serialize WiFi config to JSON section
 *   - resetConfig():        Clear credentials.
 *
 *   IWebContributor (tab: "WiFi", order: 10):
 *   - registerRoutes():     Register 5 RESTful WiFi API endpoints
 */

#pragma once

#include <Arduino.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <cstring>
#include "interfaces/ITickable.hpp"
#include "interfaces/IConfigurable.hpp"
#include "interfaces/IWebContributor.hpp"
#include "interfaces/IMCPContributor.hpp"
#include "interfaces/IOtaMaintenanceModule.hpp"
#include "platform/FreeRTOSMutex.hpp"
#include "utils/Periodic.hpp"

class DNSServer;
class PsychicRequest;
class PsychicResponse;
class PsychicHttpServer;

// Forward declarations — avoids circular include with ConfigManager.hpp / KeyManager.hpp
class ConfigManager;
class KeyManager;
class EventBus;

/**
 * @brief Well-known EventBus topic constants for WiFi state changes.
 *
 * Published by WifiManager when STA connectivity changes. Subscribers
 * (e.g. HomeAssistantModule) can react to real-time WiFi events.
 */
namespace WifiEvents {
    static constexpr const char* WIFI_CONNECTED    = "wifi.connected"; ///< Wifi Connected
    static constexpr const char* WIFI_DISCONNECTED = "wifi.disconnected"; ///< Wifi Disconnected
    static constexpr const char* WIFI_LINK_LOSS    = "wifi.link_loss"; ///< Silent STA link loss detected by gateway ping (#238)
    static constexpr const char* WIFI_AP_STARTED   = "wifi.ap_started"; ///< Wifi Ap Started
}


/**
 * @brief Class managing WiFi connectivity and configuration.
 *        Implements ITickable for state machine, IConfigurable for persistent config
 *        (via ConfigManager gateway), IWebContributor for REST API endpoints,
 *        and IMCPContributor for MCP tools.
 */
class WifiManager : public ITickable, public IConfigurable, public IWebContributor, public IMCPContributor, public IOtaMaintenanceModule {
private:
    /**
     * @brief High-level states for the WiFi connection state machine.
     */
    enum class WiFiState : uint8_t {
        Init,             // System just started, need to decide next step
        StaConnecting,    // One STA connect attempt in flight (15 s timeout)
        StaBackoff,       // Credentials stored, STA attempt failed: waiting the
                          // backoff delay (5/10/30/60 s) before the next attempt.
                          // The fallback AP (AP+STA) is raised from here after
                          // > 3 min of continuous STA downtime (#236).
        ApStarting,       // No credentials: starting the first-boot setup AP
        Ready,            // STA connected, or setup AP active
        Shutdown          // Setup AP idle for 1 h: Wi-Fi off (no credentials only)
    };

    // --- Connection policy timings (#236) ---
    static constexpr uint32_t STA_ATTEMPT_TIMEOUT_MS     = 30000;    ///< Per-attempt STA connect timeout (30 s; 15 s was too short with BLE coex — dev.81)
    static constexpr uint32_t STA_LINK_LOSS_GRACE_MS     = 10000;    ///< Grace after link loss before the first reconnect attempt
    static constexpr uint32_t FALLBACK_AP_DELAY_MS       = 180000;   ///< Continuous STA downtime before the fallback AP starts (matches isWifiPersistentError())
    static constexpr uint32_t AP_INACTIVITY_TIMEOUT_MS   = 3600000;  ///< Portal inactivity before the AP is dropped

    mutable FreeRTOSMutex _credMutex;        ///< Leaf mutex protecting credential & hostname buffers across Core 0 (httpd/MCP) and Core 1 (tick)
    FreeRTOSMutex _persistOpMutex;           ///< Serialises multi-step credential persistence/HTTP provisioning operations
    char _wifiSsid[33];
    char _wifiPass[65];
    char _pendingSsid[33];                   ///< Staged SSID persisted via serializeConfig() before committing _wifiSsid
    bool _hasPendingSsid = false;            ///< True while serializeConfig() should emit _pendingSsid
    char _currentHostname[33];
    char _defaultHostname[33];               ///< App-supplied factory default hostname (set via setDefaultHostname)
    std::atomic<bool> _isAPMode{false};
    std::atomic<WiFiState> _currentState{WiFiState::Init};
    Periodic _stateTimer;
    int _connectionRetries = 0;               ///< Consecutive failed STA attempts (drives the backoff schedule)
    bool _fallbackApSuppressed = false;       ///< Fallback AP dropped after 1 h idle; not re-raised until STA reconnects
    Periodic _wifiDisconnectTimer; ///< Continuous downtime tracker (ms)
    char _myUrl[24];                        ///< Formatted string URL for local IP
    std::atomic<uint32_t> _lastApiRequestTime{0};  ///< Last time an API request was received (cross-thread)

    std::atomic<bool> _reconnectRequested{false};     ///< Deferred reconnect flag (set by updateWiFi/Ready, acted on by tick)
    std::atomic<bool> _restartRequested{false};       ///< Deferred restart flag (set by connect/forget, acted on by tick)
    std::atomic<bool> _restarting{false};             ///< Latched while tick() flushes HTTP response before esp_restart()
    std::atomic<bool> _provisioningInProgress{false}; ///< True while credential persistence & HTTP response are in flight
    std::atomic<bool> _otaMaintenanceMode{false};     ///< True during BootMode::OtaMaintenance (disables gateway ping)

    // --- Silent link-loss gateway ping state (#238) ---
    enum class PingOutcome : uint8_t {
        Pending = 0,
        Success = 1,
        Timeout = 2
    };
    struct PingCallbackCtx {
        std::atomic<bool>    active{false};
        std::atomic<uint8_t> outcome{0};
    };
    PingCallbackCtx _pingCtx;                         ///< Lock-free callback state (zero heap alloc)
    void*    _pingHandle = nullptr;                   ///< Opaque esp_ping_handle_t (allocated in Ready STA only)
    uint32_t _pingTargetIp = 0;                       ///< Gateway IPv4 bound to _pingHandle
    bool     _pingInFlight = false;                   ///< True while a single-shot esp_ping probe is running
    bool     _pingIgnoreResult = false;               ///< True if probe was cancelled by scan/test mid-flight
    uint32_t _pingStartedMs = 0;                      ///< millis() when current probe started
    uint32_t _nextPingDueMs = 0;                      ///< millis() when next probe may start
    bool     _gatewaySupportsIcmp = false;            ///< Latched true once gateway answers at least one ICMP probe
    bool     _pingDisabledForSession = false;         ///< Disabled for current association if gateway blocks ICMP
    uint8_t  _pingConsecutiveFailures = 0;            ///< Consecutive probe timeouts
    uint32_t _disconnectSettleUntil = 0;              ///< Settle deadline after non-blocking disconnect
    bool     _awaitingDisconnectClear = false;        ///< True until WL_CONNECTED drops after async disconnect

    // --- WiFi/BLE coexistence state (#345) ---
    std::atomic<bool>    _staCoexActive{false};       ///< Bounded StaConnecting window active
    std::atomic<bool>    _asyncScanInProgress{false}; ///< Async /api/wifi/scan in flight (self-healed in tick)
    std::atomic<uint8_t> _syncRadioOps{0};            ///< Active synchronous radio ops (testConnection, MCP scan)

    // --- 802.11k/v roaming state (#200) ---
    std::atomic<bool>     _roamEnabled{true};
    std::atomic<int8_t>   _rssiThreshold{-75};
    std::atomic<int8_t>   _activeRssiThreshold{-75};
    uint32_t              _roamCooldownMs = 60000;
    std::atomic<bool>     _pendingRssiLow{false};
    std::atomic<bool>     _pendingThresholdRearm{false};
    std::atomic<bool>     _rrmSupported{false};
    std::atomic<bool>     _btmSupported{false};
    std::atomic<uint32_t> _roamCount{0};
    bool                  _roamCooldownActive = false;
    uint32_t              _lastRoamAttemptMs = 0;
    bool                  _hasLastAssoc = false;       ///< Protected by _credMutex
    uint8_t               _lastAssocBssid[6] = {};     ///< Protected by _credMutex
    uint8_t               _lastAssocSsid[32] = {};     ///< Protected by _credMutex
    uint8_t               _lastAssocSsidLen = 0;       ///< Protected by _credMutex
    void*                 _wifiEventConnectedInstance = nullptr; ///< Opaque esp_event_handler_instance_t
    void*                 _wifiEventRssiLowInstance = nullptr;   ///< Opaque esp_event_handler_instance_t

    ConfigManager* _configManager = nullptr; ///< Pointer to ConfigManager for save operations
    KeyManager* _keyManager = nullptr;       ///< Pointer to KeyManager for encrypted password storage
    EventBus* _eventBus = nullptr;           ///< Pointer to EventBus for publishing wifi state events

    std::unique_ptr<DNSServer> _dnsServer;

    struct ProvisioningGuard;
    friend struct ProvisioningGuard;
    struct SyncRadioOpGuard;
    friend struct SyncRadioOpGuard;

    bool stageAndPersistCredentials(const char* ssid, const char* pass);
    void commitStagedCredentials(const char* pass);
    bool stageAndPersistErasure();
    void commitStagedErasure();
    void clearPendingSsid();
    bool isRestartPending() const {
        return _restartRequested.load() || _restarting.load();
    }
    bool isProvisioningOrRestarting() const {
        // Read _provisioningInProgress before _restartRequested/_restarting so the
        // release-acquire chain guarantees Core 1 observes _restartRequested == true.
        return _provisioningInProgress.load() || _restartRequested.load() || _restarting.load();
    }

    void transitionTo(WiFiState newState, uint32_t now);
    void processDNS();
    void connectStation(const char* ssid, const char* pass);

    /** @brief Apply the Wi-Fi power-save mode (modem sleep when BT is enabled, #236). */
    void applyPowerSave();
    /** @brief Start one STA connect attempt (AP+STA if the fallback AP is up) and enter StaConnecting. */
    void startStaAttempt(uint32_t now);
    /** @brief STA association succeeded: tear down any fallback AP, reset retry state, publish WIFI_CONNECTED. */
    void onStaConnected(uint32_t now);
    /** @brief Start the captive AP (WIFI_AP in setup mode, WIFI_AP_STA when credentials exist) and publish WIFI_AP_STARTED. */
    void startAccessPoint(uint32_t now);
    /** @brief Stop the captive AP and DNS hijacker if running; clears _isAPMode. */
    void stopAccessPoint();
    /** @brief Start the continuous STA-downtime tracker if it is not already running. */
    void markStaDown(uint32_t now);
    /** @brief Milliseconds of continuous STA downtime (0 when not tracking). */
    uint32_t staDownMs(uint32_t now) const;

    /** @brief Ensure single-shot esp_ping session exists for gateway IP. */
    bool ensurePingSession_(uint32_t gwIp);
    /** @brief Stop and delete active esp_ping session (frees socket and task). */
    void stopGatewayPing_();
    /** @brief Drive non-blocking gateway ICMP health probe while in Ready STA. */
    void tickGatewayPing_(uint32_t now);
    /** @brief Transition Ready -> StaBackoff cleanly on confirmed silent link loss. */
    void triggerSilentLinkLoss_(uint32_t now);
    /** @brief Update bounded WiFi/BLE coexistence window flag. */
    void updateRadioCoexState_(uint32_t now);
    /** @brief Static ESP-IDF WIFI_EVENT trampoline (no std::function). */
    static void wifiEventTrampoline_(void* ctx, const char* eventBase, int32_t eventId, void* eventData);
    /** @brief Register WIFI_EVENT_STA_CONNECTED / WIFI_EVENT_STA_BSS_RSSI_LOW handlers (idempotent). */
    void registerWifiEventHandlers_();
    /** @brief Unregister WIFI_EVENT handlers if active. */
    void unregisterWifiEventHandlers_();
    /** @brief Handle WIFI_EVENT_STA_CONNECTED: record RRM/BTM caps, track roams, arm threshold. */
    void onWifiStaConnected_(const uint8_t* ssid, uint8_t ssidLen, const uint8_t* bssid, uint8_t channel);
    /** @brief Handle WIFI_EVENT_STA_BSS_RSSI_LOW: set atomic flag only. */
    void onWifiRssiLow_();
    /** @brief Arm ESP-IDF RSSI low threshold driver hook. */
    void armRssiThreshold_(int8_t thresholdDbm);
    /** @brief Service deferred 802.11k/v roaming queries and stepped threshold hysteresis in tick(). */
    void tickRoaming_(uint32_t now);

    // --- RESTful API Handlers (PR-04a/WO1) ---

    /**
     * @brief Handle GET /api/wifi/status — connection diagnostics
     * @param request The incoming HTTP request.
     */
    esp_err_t handleStatus(PsychicRequest* request, PsychicResponse* response);

    /**
     * @brief Handle GET /api/wifi/scan — triggers async WiFi scan and returns results.
     *        Returns 202 while scan is running; final result is RSSI-sorted, deduplicated,
     *        capped at 15 networks.
     * @param request The incoming HTTP request.
     */
    esp_err_t handleScan(PsychicRequest* request, PsychicResponse* response);

    /**
     * @brief Handle POST /api/wifi/test — test credentials without saving.
     *        Accepts {ssid, pass}. Returns {status:"ok", ip:"..."} or {status:"failed"}.
     *        Body limit: 1 KB.
     * @param request The incoming HTTP request.
     */
    esp_err_t handleTest(PsychicRequest* request, PsychicResponse* response);

    /**
     * @brief Handle POST /api/wifi/connect — save credentials and schedule restart.
     *        Accepts {ssid, pass}. Saves via KeyManager, returns 200, schedules restart.
     *        Body limit: 1 KB.
     * @param request The incoming HTTP request.
     */
    esp_err_t handleConnect(PsychicRequest* request, PsychicResponse* response);

    /**
     * @brief Handle POST /api/wifi/forget — erase credentials and restart to AP mode.
     *        Clears KeyManager + config, returns 200, schedules restart.
     *        Body limit: 256 bytes.
     * @param request The incoming HTTP request.
     */
    esp_err_t handleForget(PsychicRequest* request, PsychicResponse* response);

    /**
     * @brief Schedule a deferred ESP restart (500ms delay).
     *        Safe to call from HTTP handlers — actual restart happens in tick().
     */
    void scheduleRestart();

public:
    // --- Silent link-loss gateway ping timings (#238) ---
    static constexpr uint32_t LINK_PROBE_INITIAL_DELAY_MS = 2000;    ///< Delay after STA connect before initial gateway probe
    static constexpr uint32_t LINK_PROBE_INTERVAL_MS      = 60000;   ///< Steady-state gateway ICMP ping cadence in Ready STA
    static constexpr uint32_t LINK_PROBE_TIMEOUT_MS       = 3000;    ///< Per-probe ICMP echo reply timeout
    static constexpr uint32_t LINK_PROBE_RETRY_DELAY_MS   = 5000;    ///< Fast re-probe interval after a missed ping
    static constexpr uint8_t  LINK_PROBE_MAX_FAILURES     = 3;       ///< Consecutive ping timeouts before declaring silent link loss
    static constexpr uint32_t DISCONNECT_SETTLE_MS        = 1000;    ///< Non-blocking settle window after async disconnect before accepting WL_CONNECTED

    // --- WiFi/BLE coexistence scan-inhibit windows (#345) ---
    static constexpr uint32_t STA_COEX_INHIBIT_FIRST_MS   = 15000;   ///< Max BLE scan-inhibit window on initial STA attempt
    static constexpr uint32_t STA_COEX_INHIBIT_RETRY_MS   = 10000;   ///< Max BLE scan-inhibit window on STA backoff retries

    // --- 802.11k/v roaming defaults & bounds (#200) ---
    static constexpr bool     ROAM_ENABLED_DEFAULT    = true;
    static constexpr int8_t   RSSI_THRESHOLD_DEFAULT  = -75;
    static constexpr int8_t   RSSI_THRESHOLD_MIN      = -95;
    static constexpr int8_t   RSSI_THRESHOLD_MAX      = -50;
    static constexpr int8_t   RSSI_HYSTERESIS_STEP_DB = 5;
    static constexpr uint32_t ROAM_COOLDOWN_MS        = 60000;

    /** @brief Clamp roaming RSSI threshold into [RSSI_THRESHOLD_MIN, RSSI_THRESHOLD_MAX]. */
    static int8_t clampRssiThreshold(int value) {
        if (value < RSSI_THRESHOLD_MIN) return RSSI_THRESHOLD_MIN;
        if (value > RSSI_THRESHOLD_MAX) return RSSI_THRESHOLD_MAX;
        return static_cast<int8_t>(value);
    }

    /** @brief Construct a WifiManager instance. */
    WifiManager();
    ~WifiManager() override;

    /**
     * @brief Initialize WiFi. Sets up initial state.
     *
     * Relies on the hostname already being populated — either by a persisted
     * value applied via applyConfig(), or by the factory default set in
     * resetConfig() (seeded from setDefaultHostname()).
     */
    void begin();

    // --- IConfigurable Interface (ConfigManager Gateway) ---

    /**
     * @brief Return the config namespace for WiFi settings.
     * @return "wifi"
     */
    const char* getConfigNamespace() const override { return "wifi"; }

    /**
     * @brief Return the current schema version for WiFi config.
     * @return 1
     */
    int getSchemaVersion() const override { return 1; }

    /**
     * @brief Apply WiFi configuration from a parsed JSON section.
     *
     * Reads "ssid" and "hostname" from the section. Password is retrieved
     * from KeyManager (AES-256 encrypted) rather than from config files.
     *
     * @param section Read-only JSON object containing config keys.
     */
    void applyConfig(const JsonObject& section) override;

    /**
     * @brief Serialize current WiFi configuration into a JSON section.
     *
     * Writes "ssid" and "hostname" to the section. Password is NOT serialised.
     *
     * @param section Mutable JSON object to write config into.
     */
    void serializeConfig(JsonObject& section) const override;

    /**
     * @brief Reset WiFi configuration to factory defaults.
     */
    void resetConfig() override;

    // --- ITickable Interface ---

    /**
     * @brief Periodic maintenance tick for the WiFi state machine.
     */
    void tick(uint32_t currentMillis) override;

    /**
     * @brief Diagnostic name for tick budget logging.
     *
     * Note: stress3_pr358.json recorded a one-time 224 ms tick during initial
     * WiFi startup on 160 MHz esp32dev; the AP/STA state machine is intentionally
     * unchanged here per PR-362 scope.
     */
    const char* getTickName() const override { return "WifiManager"; }

    // --- IWebContributor Interface ---

    /**
     * @brief Register all REST API route handlers with the web server.
     * @param server Reference to the PsychicHttpServer instance.
     */
    void registerRoutes(PsychicHttpServer& server) override;

    /**
     * @brief Register the WiFi tab as a top-level navigation tab.
     * @param registry  The ITabRegistry to register tabs with.
     */
    void registerTabs(ITabRegistry& registry) override {
        registry.addTab("WiFi", nullptr, 10);
    }

    /**
     * @brief Return the API path prefix for body-size middleware matching.
     * @return "/api/wifi"
     */
    const char* getApiPrefix() const override { return "/api/wifi"; }

    /**
     * @brief Maximum POST body size for WiFi routes (1 KiB — credentials are small).
     * @return 1024
     */
    size_t getMaxPostBody() const override { return 1024; }

    // --- IMCPContributor Interface ---

    /**
     * @brief Register MCP tools for WiFi management
     * @param registry Reference to the tool registry
     */
    void registerMCPTools(MCPToolRegistry& registry) override;

    // --- Custom Methods ---

    /**
     * @brief Wire the ConfigManager pointer for save operations.
     * @param cm Pointer to the ConfigManager instance.
     */
    void setConfigManager(ConfigManager* cm) { _configManager = cm; }

    /**
     * @brief Wire the KeyManager pointer for encrypted password storage.
     * @param km Pointer to the KeyManager instance.
     */
    void setKeyManager(KeyManager* km) { _keyManager = km; }

    /**
     * @brief Wire the EventBus pointer for publishing wifi state events.
     * @param eb Pointer to the EventBus instance.
     */
    void setEventBus(EventBus* eb) { _eventBus = eb; }

    /**
     * @brief Framework fallback default hostname when no app-supplied default exists.
     */
    static constexpr const char* DEFAULT_HOSTNAME = "esp32-device";

    /**
     * @brief Framework fallback SoftAP SSID when no hostname is available.
     */
    static constexpr const char* DEFAULT_AP_SSID = "ESP32-Setup";

    /**
     * @brief Set the app-supplied factory default hostname.
     *
     * Called by the downstream app (via Application::getWifiManager()) before
     * Application::begin() runs, so resetConfig() has an app-specific default
     * to fall back to instead of the framework's generic "esp32-device".
     *
     * @param hostname Default hostname to seed resetConfig() with (truncated to 32 chars).
     */
    void setDefaultHostname(const char* hostname);

    /**
     * @brief Copy the app-supplied factory default hostname under _credMutex.
     * @param buf Destination buffer.
     * @param len Size of destination buffer in bytes.
     */
    void copyDefaultHostname(char* buf, size_t len) const;

    /**
     * @brief Copy the effective hostname (persisted or factory default) under _credMutex.
     * @param buf Destination buffer.
     * @param len Size of destination buffer in bytes.
     */
    void copyHostname(char* buf, size_t len) const;

    /**
     * @brief Returns the app-supplied factory default hostname.
     * @note Single-threaded boot / unit-test convenience accessor returning an
     *       internal buffer pointer without locking; cross-core callers must use
     *       copyDefaultHostname().
     * @return Default hostname string.
     */
    const char* getDefaultHostname() const { return _defaultHostname; }

    /**
     * @brief Returns the current effective hostname (persisted value or factory default).
     * @note Single-threaded boot / unit-test convenience accessor returning an
     *       internal buffer pointer without locking; cross-core callers must use
     *       copyHostname().
     * @return Current hostname string.
     */
    const char* getHostname() const {
        if (strlen(_currentHostname) > 0) {
            return _currentHostname;
        }
        return (strlen(_defaultHostname) > 0) ? _defaultHostname : DEFAULT_HOSTNAME;
    }

    /**
     * @brief Record that an API request was received to keep AP mode alive.
     */
    void notifyApiActivity();

    /**
     * @brief Save new WiFi credentials and request a deferred reconnect.
     *
     * Persists SSID via ConfigManager and password via KeyManager (AES-256).
     * Sets a deferred reconnect flag that is acted on by tick() on the main
     * loop. This avoids tearing down the WiFi stack from within an HTTP
     * handler (which would crash the AsyncWebServer running on that stack).
     *
     * @param ssid SSID to save.
     * @param pass Password to save (Masked as dots in UI).
     */
    void updateWiFi(const char* ssid, const char* pass);

    /**
     * @brief Returns true if the captive soft-AP is currently running — either
     *        the first-boot setup AP or the fallback AP raised during a long STA
     *        outage (see isSetupMode() to tell them apart).
     * @return true if AP mode is active
     */
    bool getAPMode() const { return _isAPMode.load(); }

    /**
     * @brief Returns true only for first-boot setup: AP active AND no stored credentials.
     *
     * Security rationale (#236): the AuthManager portal-auth bypass must follow
     * this, NOT getAPMode(). A device that already has Wi-Fi credentials may raise
     * a fallback AP during a long STA outage; that outage can be forced by anyone
     * in radio range (e.g. spoofed deauthentication frames), so the portal behind
     * the fallback AP (config, credentials, OTA, MCP) must keep requiring login.
     * The bypass is only acceptable when there is nothing configured yet.
     *
     * @return true if in first-boot setup mode
     */
    bool isSetupMode() const { return _isAPMode.load() && !hasCredentials(); }

    /**
     * @brief Returns true if WiFi is ready (either STA connected or AP active).
     *        The fallback AP counts as ready so the portal is served on it even
     *        while the state machine is cycling STA retries.
     * @return true if ready
     */
    bool isReady() const { return _currentState.load() == WiFiState::Ready || _isAPMode.load(); }

    // --- Reconnect policy (pure functions; unit-tested, #236) ---

    /**
     * @brief Backoff delay before the next STA attempt.
     * @param failedAttempts Consecutive failed attempts so far (>= 1).
     * @return 5 s, 10 s, 30 s, then 60 s for every later attempt.
     */
    static uint32_t staRetryDelayMs(int failedAttempts) {
        if (failedAttempts <= 1) return 5000;
        if (failedAttempts == 2) return 10000;
        if (failedAttempts == 3) return 30000;
        return 60000;
    }

    /**
     * @brief Decide whether the fallback AP (AP+STA, auth enforced) should start.
     * @param hasCreds       Stored credentials exist.
     * @param apActive       An AP is already running.
     * @param suppressed     Fallback AP was dropped after 1 h idle during this outage.
     * @param staDownForMs   Continuous STA downtime in ms.
     * @return true if the fallback AP should be started now.
     */
    static bool shouldStartFallbackAp(bool hasCreds, bool apActive, bool suppressed, uint32_t staDownForMs) {
        return hasCreds && !apActive && !suppressed && staDownForMs > FALLBACK_AP_DELAY_MS;
    }

    /**
     * @brief Copy the current stored SSID into a caller-owned buffer under _credMutex.
     * @param buf Destination buffer.
     * @param len Size of destination buffer in bytes.
     */
    void copySSID(char* buf, size_t len) const;

    /**
     * @brief Returns the current stored SSID.
     * @note Single-threaded boot / unit-test convenience accessor returning an
     *       internal buffer pointer without locking; cross-core callers must use
     *       copySSID().
     * @return current SSID
     */
    const char* getSSID() const { return _wifiSsid; }

    /**
     * @brief Returns true if WiFi credentials (SSID) are configured.
     * @return true if SSID is non-empty
     */
    bool hasCredentials() const {
        std::lock_guard<FreeRTOSMutex> guard(_credMutex);
        return _wifiSsid[0] != '\0';
    }

    /**
     * @brief Copy the captive portal SoftAP SSID into a caller-owned buffer under _credMutex.
     * @param buf Destination buffer.
     * @param len Size of destination buffer in bytes.
     */
    void copyAPSSID(char* buf, size_t len) const;

    /**
     * @brief Returns the SSID of the AP mode captive portal network.
     * @note Single-threaded boot / unit-test convenience accessor returning an
     *       internal buffer pointer without locking; cross-core callers must use
     *       copyAPSSID().
     * @return AP SSID (effective hostname or "ESP32-Setup")
     */
    const char* getAPSSID() const {
        const char* host = getHostname();
        if (strlen(host) > 0 && strcmp(host, DEFAULT_HOSTNAME) != 0) {
            return host;
        }
        return DEFAULT_AP_SSID;
    }

    /**
     * @brief Returns true if a password is set.
     * @return true if a password exists
     */
    bool hasPassword() const {
        std::lock_guard<FreeRTOSMutex> guard(_credMutex);
        return _wifiPass[0] != '\0';
    }

    /**
     * @brief Test a WiFi connection without permanently changing stored credentials.
     * @param ssid SSID to test
     * @param pass Password to test (can be empty to use current)
     * @param ipOut std::string to store IP on success
     * @return true on success
     */
    bool testConnection(const char* ssid, const char* pass, std::string& ipOut);

    /**
     * @brief Update the internal URL string for the Web GUI based on current IP.
     */
    void updateMyUrl();

    /**
     * @brief Returns the internal URL string for the Web GUI.
     * @return Formatted URL
     */
    const char* getMyUrl() const { return _myUrl; }

    /** @brief Returns true if WiFi has been disconnected for a prolonged period
     * (e.g. 3 mins).
     * @return true if in persistent error state
     */
    bool isWifiPersistentError() const;

    /**
     * @brief Notify WifiManager whether device is running in Dedicated OTA Maintenance Boot.
     *        Disables the esp_ping gateway watchdog and 802.11k/v roaming queries.
     */
    void setOtaMaintenanceMode(bool enabled) {
        _otaMaintenanceMode.store(enabled, std::memory_order_release);
        if (enabled) {
            stopGatewayPing_();
            _pendingRssiLow.store(false, std::memory_order_release);
        }
    }

    /** @brief Returns true if active 802.11k/v roaming is enabled. */
    bool isRoamEnabled() const { return _roamEnabled.load(std::memory_order_acquire); }
    /** @brief Returns the configured 802.11k/v roaming RSSI threshold (dBm). */
    int8_t getRssiThreshold() const { return _rssiThreshold.load(std::memory_order_acquire); }
    /** @brief Returns true if the currently associated AP advertised 802.11k RRM support. */
    bool isRrmSupported() const { return _rrmSupported.load(std::memory_order_acquire); }
    /** @brief Returns true if the currently associated AP advertised 802.11v BTM support. */
    bool isBtmSupported() const { return _btmSupported.load(std::memory_order_acquire); }
    /** @brief Returns count of same-SSID BSSID transitions observed since boot/reset. */
    uint32_t getRoamCount() const { return _roamCount.load(std::memory_order_acquire); }

    /**
     * @brief Level-triggered indicator that WiFi radio operations contending with
     *        BLE central scanning are currently active (bounded STA association window,
     *        async portal scan, synchronous MCP scan, or credential test).
     */
    bool isRadioContending() const {
        return _staCoexActive.load(std::memory_order_acquire) ||
               _asyncScanInProgress.load(std::memory_order_acquire) ||
               _syncRadioOps.load(std::memory_order_acquire) > 0;
    }

    /**
     * @brief Compute bounded BLE scan-inhibit window for a StaConnecting attempt.
     * @param failedAttempts Prior failed attempts (0 = initial attempt -> 15 s, >= 1 -> 10 s).
     */
    static uint32_t staCoexInhibitWindowMs(int failedAttempts) {
        return (failedAttempts <= 0) ? STA_COEX_INHIBIT_FIRST_MS : STA_COEX_INHIBIT_RETRY_MS;
    }

#ifdef UNIT_TEST
    void simulatePingSuccessForTesting();
    void simulatePingTimeoutForTesting();
    bool isGatewayPingSessionActiveForTesting() const { return _pingCtx.active.load(std::memory_order_acquire); }
    bool isPingInFlightForTesting() const { return _pingInFlight; }
    bool isGatewayIcmpSupportedForTesting() const { return _gatewaySupportsIcmp; }
    bool isPingDisabledForSessionForTesting() const { return _pingDisabledForSession; }
    uint8_t getPingConsecutiveFailuresForTesting() const { return _pingConsecutiveFailures; }
    bool isPendingRssiLowForTesting() const { return _pendingRssiLow.load(std::memory_order_acquire); }
    int8_t getActiveRssiThresholdForTesting() const { return _activeRssiThreshold.load(std::memory_order_acquire); }
    bool isRoamCooldownActiveForTesting() const { return _roamCooldownActive; }
#endif
};
