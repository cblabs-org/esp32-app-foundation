/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/WebServer/WebServer.hpp
 * Description: Manages the ESPAsyncWebServer instance and coordinates the
 *              registration of REST routes via the IWebContributor interface.
 *              Initializes basic routing for static files, caps POST body sizes
 *              via per-route guards, and provides a heap-guard semaphore to
 *              protect high-memory responses from concurrent exhaustion.
 *
 *              WO4 (PR-24): Adds dual-server TLS mode. When auth is enabled and a
 *              cert is present (and not in AP mode), an AsyncWebServerSecure serves
 *              HTTPS on port 443 while the HTTP server on port 80 redirects all
 *              requests to HTTPS. In HTTP-open mode (AP, no cert, or auth disabled),
 *              all routes are served on port 80 as before.
 *
 * Exported Functions/Classes:
 * - WebServerManager: Manages the internal AsyncWebServer(s).
 *   - begin():     Starts the web server(s) and registers all contributor routes.
 *   - getServer(): Returns a reference to the active server (HTTPS or HTTP).
 *
 * Heap Guard:
 *   A static atomic counter limits concurrent high-memory requests (portal HTML,
 *   large JSON responses). When activeHighMemRequests >= MAX_CONCURRENT_HIGH_MEM
 *   or largest free block < HEAP_GUARD_MIN_BLOCK_BYTES, new requests receive
 *   HTTP 503 "Low memory — retry".
 *
 * POST Body Size Guard (shared pattern for WO1/WO3/WO5):
 *   Per-route body limits are enforced in the chunked body handler at index==0.
 *   Each POST route specifies its own limit from the table below. Payloads
 *   exceeding the limit receive HTTP 413 "Payload too large".
 *
 *   | Route                        | Max Body | Rationale                      |
 *   |------------------------------|----------|--------------------------------|
 *   | WiFi test/connect/forget     | 1 KB     | Tiny JSON payloads             |
 *   | System restart/factory-reset | 256 B    | Action-only, minimal body      |
 *   | Config restore               | 8 KB     | Generous for multi-module JSON |
 *   | Key add                      | 1 KB     | Key name + value               |
 *   | MCP config save              | 1 KB     | Small config object            |
 *   | OTA action dispatch          | 1 KB     | Action string only             |
 */

#pragma once
#include <vector>
#include <string>
#include <atomic>

#ifndef APP_TITLE
#define APP_TITLE "ESP32 App Foundation"                    ///< App Title
#endif

// NOTE: PsychicHttpRequestCallback, PsychicMiddlewareNext, and
// PsychicMiddlewareCallback are std::function typedefs defined by the
// PsychicHttp library. These are an external constraint and cannot be
// replaced without forking the library. (Audit ref: H-01 / GRAVE-05)
#include <PsychicHttp.h>
#include <PsychicHttpsServer.h>


#include "board.h"

#ifndef BOARD_HTTP_STACK_SIZE
#define BOARD_HTTP_STACK_SIZE 8192          // safe for all non-screenshot routes (compression is offloaded, WO2) ///< 8 KB — sufficient for JSON APIs without screenshot PNG encoding
#endif
#ifndef BOARD_HTTP_MAX_OPEN_SOCKETS
#define BOARD_HTTP_MAX_OPEN_SOCKETS 4       // browser (2-3) + MCP (1); boards with more DRAM can override upward ///< Maximum board http open sockets
#endif
#ifndef BOARD_HTTPS_MAX_OPEN_SOCKETS
#define BOARD_HTTPS_MAX_OPEN_SOCKETS 2      // conservative TLS default for no-PSRAM boards; PSRAM boards override upward ///< Maximum board https open sockets
#endif
#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif
#ifndef BOARD_HTTP_TASK_CORE
#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
#define BOARD_HTTP_TASK_CORE (-1)           // single-core sentinel: mapped to tskNO_AFFINITY in WebServer.cpp ///< Core affinity sentinel mapped to tskNO_AFFINITY on unicore targets
#else
#define BOARD_HTTP_TASK_CORE 0              // pin httpd to CPU 0 so loopTask (CPU 1) and IDLE1 stay unstarved ///< Core affinity for httpd task (pinned to CPU 0 on dual-core targets)
#endif
#endif
#ifndef BOARD_HTTP_TASK_PRIORITY
#define BOARD_HTTP_TASK_PRIORITY 2          // tskIDLE_PRIORITY + 2 (below ESP-IDF default 5 and worker tasks at 5) ///< FreeRTOS priority for httpd task (tskIDLE_PRIORITY + 2)
#endif

#include "interfaces/IWebContributor.hpp"
#include "interfaces/ITickable.hpp"
#include "interfaces/IOtaMaintenanceModule.hpp"

// Forward declaration — avoids pulling AuthManager.hpp into every translation unit
class AuthManager;
class WifiManager;

/**
 * @brief Manages the web server lifecycle and IWebContributor dispatch.
 *
 * Provides the heap guard and POST body size guard patterns that all
 * route handlers across the portal use for memory safety.
 *
 * WO4 adds dual-server TLS mode:
 * - HTTP-open mode: all routes on port 80 via _httpServer (pre-PR-24 behavior)
 * - TLS mode: all routes on port 443 via _httpsServer + redirect on port 80
 */
class WebServerManager : public ITickable, public IWebContributor, public IOtaMaintenanceModule {
public:
    /**
     * @brief Construct the WebServerManager with HTTP server on port 80.
     */
    WebServerManager();

    /**
     * @brief Clean up heap-allocated HTTPS server if present.
     */
    ~WebServerManager();

    /**
     * @brief Configure the HTTP server task stack size and socket count.
     *
     * MUST be called before begin(). Overrides the default board stack size
     * (BOARD_HTTP_STACK_SIZE) and socket limit (BOARD_HTTP_MAX_OPEN_SOCKETS).
     *
     * @note Flash-safety invariant: The httpd task stack MUST remain in internal
     * DRAM (MALLOC_CAP_INTERNAL). Do NOT set task_caps to PSRAM. The httpd task
     * executes direct OTA updates (Update.write) and LittleFS config-save, both
     * of which write flash with the SPI cache disabled; a PSRAM stack would cause
     * a fatal cache fault.
     *
     * @param stackSize      Task stack size in bytes (default: BOARD_HTTP_STACK_SIZE / 8192).
     * @param maxOpenSockets Maximum concurrent open sockets (default: BOARD_HTTP_MAX_OPEN_SOCKETS / 4).
     */
    void setHttpConfig(size_t stackSize, int maxOpenSockets);

    /**
     * @brief Configure the maximum concurrent open sockets for HTTPS (port 443).
     *
     * MUST be called before begin(). Overrides the board default
     * (BOARD_HTTPS_MAX_OPEN_SOCKETS). Clamped at runtime during begin() if
     * running in OTA maintenance mode, without PSRAM, or if CONFIG_LWIP_MAX_SOCKETS
     * has insufficient headroom.
     *
     * @param maxOpenSockets Maximum concurrent HTTPS sockets (default: BOARD_HTTPS_MAX_OPEN_SOCKETS).
     */
    void setHttpsMaxOpenSockets(int maxOpenSockets);

    /**
     * @brief Get the configured HTTP task stack size in bytes.
     */
    size_t getHttpStackSize() const { return _httpStackSize; }

    /**
     * @brief Get the configured maximum open sockets limit for HTTP.
     */
    int getHttpMaxOpenSockets() const { return _httpMaxOpenSockets; }

    /**
     * @brief Get the configured maximum open sockets limit for HTTPS.
     */
    int getHttpsMaxOpenSockets() const { return _httpsMaxOpenSockets; }

    /**
     * @brief Refresh the LRU recency counter for an active client socket.
     *
     * Server-push WebSocket handlers (e.g. live telemetry streams) only transmit
     * outbound frames and do not trigger httpd_sess_process() inbound reads, so
     * esp_http_server's LRU purge would otherwise treat them as idle and evict
     * them first. Call this periodically (e.g. once per second) from push loops
     * to protect active WebSockets from LRU eviction.
     *
     * @param sockfd Socket file descriptor of the client (from client->socket()).
     * @return ESP_OK on success, ESP_ERR_INVALID_STATE if server is not running
     *         or sockfd is negative, or the underlying httpd error code.
     */
    esp_err_t touchClientLru(int sockfd);

    /**
     * @brief Effective per-server socket budgets resolved by resolveSocketBudgets().
     */
    struct EffectiveSocketBudgets {
        int  httpSockets;      ///< Socket cap applied to port-80 HTTP server
        int  httpsSockets;     ///< Socket cap applied to port-443 HTTPS server (0 when TLS disabled)
        bool clampedForSafety; ///< True if safety/lwIP constraints reduced a requested cap
    };

    /**
     * @brief Compute safe HTTP/HTTPS max_open_sockets budgets for the active runtime.
     *
     * Enforces:
     * - Conservative internal-DRAM caps (HTTP <= 4, HTTPS <= 2) during
     *   BootMode::OtaMaintenance or when PSRAM is absent at runtime.
     * - Redirect-only port-80 HTTP cap (<= 2) when dual-server TLS mode is active.
     * - lwIP socket pool headroom (3 internal sockets per running server +
     *   outbound/ping reserve) against CONFIG_LWIP_MAX_SOCKETS.
     */
    static EffectiveSocketBudgets resolveSocketBudgets(
        int requestedHttp,
        int requestedHttps,
        bool useTls,
        bool isOtaMaintenance,
        bool hasPsram,
        int lwipMaxSockets);

    static constexpr int kKeepAliveIdleSec     = 10; ///< TCP keep-alive idle probe delay (seconds)
    static constexpr int kKeepAliveIntervalSec = 5;  ///< TCP keep-alive probe retry interval (seconds)
    static constexpr int kKeepAliveCount       = 3;  ///< TCP keep-alive failed probes before closing peer

    /**
     * @brief Initialize the web server(s), set up routes, register all
     *        contributor routes, and start listening.
     *
     * When authManager is non-null and auth is enabled with a cert present
     * (and not in AP mode), the manager starts an HTTPS server on port 443
     * and configures port 80 as a redirect-only server. Otherwise, all
     * routes are served on port 80 in HTTP-open mode.
     *
     * @param contributors List of IWebContributor pointers to register.
     * @param authManager  Pointer to the AuthManager for TLS cert loading
     *                     and auth state queries. Nullable (HTTP-open mode).
     * @param apMode       True if the device is in AP (access point) mode.
     *                     Forces HTTP-open mode regardless of auth/cert state.
     */
    void begin(const std::vector<IWebContributor*>& contributors,
               AuthManager* authManager = nullptr,
               WifiManager* wifiManager = nullptr);

    /** @brief Periodic tick handler. */
    void tick(uint32_t currentMillis) override;
    const char* getTickName() const override { return "WebServerManager"; }

    // IWebContributor — Status tab + system routes (registered in begin())
    /** @brief No-op — routes registered inline in begin(). */
    void registerRoutes(PsychicHttpServer& /*server*/) override {}  // Routes registered inline in begin()
    /** @brief Register the Status system tab. */
    void registerTabs(ITabRegistry& registry) override {
        registry.addTab("Status", "System", 10);
    }

    // Non-copyable, non-movable: AsyncWebServer member is not copy/move-safe.
    WebServerManager(const WebServerManager&) = delete;
    WebServerManager& operator=(const WebServerManager&) = delete;
    WebServerManager(WebServerManager&&) = delete;
    WebServerManager& operator=(WebServerManager&&) = delete;

    /**
     * @brief Get the active web server instance.
     *
     * Returns the HTTPS server when in TLS mode, otherwise the HTTP server.
     * Contributors and tests use this to inspect registered routes.
     *
     * @return Reference to the active PsychicHttpServer.
     */
    PsychicHttpServer& getServer();

    /**
     * @brief Inspect the port-80 HTTP server instance (including in TLS mode).
     */
    const PsychicHttpServer& getHttpServer() const { return _httpServer; }

private:
    PsychicHttpServer _httpServer; ///< HTTP server on port 80 (always exists)

    PsychicHttpsServer* _httpsServer = nullptr; ///< HTTPS server on port 443 (heap-allocated in TLS mode)

    bool         _tlsMode     = false;   ///< True when serving HTTPS on port 443
    AuthManager* _authManager = nullptr; ///< Stored for WO5 route guards (nullable)
    WifiManager* _wifiManager = nullptr; ///< Required to check network ready state
    bool         _serverStarted = false; ///< True if the underlying servers have been started
    std::atomic<bool> _restartRequested{false}; ///< True if a device restart has been requested
    const char*  _appName = nullptr;     ///< Runtime-settable app name for /api/app response
    const char*  _appStylesheet = nullptr; ///< Optional CSS path for portal branding
    const char*  _brandIcon = nullptr;   ///< Optional header brand icon override or "" to suppress
    const char*  _releaseNotesUrl = nullptr; ///< Optional release notes URL template for /api/system response

    size_t       _httpStackSize       = BOARD_HTTP_STACK_SIZE;       ///< Configured task stack size
    int          _httpMaxOpenSockets  = BOARD_HTTP_MAX_OPEN_SOCKETS; ///< Configured HTTP max open sockets
    int          _httpsMaxOpenSockets = BOARD_HTTPS_MAX_OPEN_SOCKETS; ///< Configured HTTPS max open sockets

public:
    /**
     * @brief Set the application name returned by /api/app.
     *
     * When non-null this overrides the compile-time APP_TITLE macro in the
     * /api/app JSON response, allowing downstream apps to brand the portal
     * at runtime via Application::setAppName().
     *
     * @note Must be called before begin() — the value is captured by copy
     *       into route handlers at begin() time.
     *
     * @param name  Pointer to a string with static lifetime.
     */
    void setAppName(const char* name) { _appName = name; }

    /**
     * @brief Set an optional CSS stylesheet path for portal branding.
     *
     * When non-null, this path is included as "stylesheet" in the /api/app
     * JSON response. The portal JS injects a <link> tag for it before loading
     * tab scripts, eliminating the branding FOUC.
     *
     * @note Must be called before begin() — the value is captured by copy
     *       into route handlers at begin() time.
     *
     * @param path  Pointer to a string with static lifetime (e.g. "/app.css").
     */
    void setAppStylesheet(const char* path) { _appStylesheet = path; }

    /**
     * @brief Set an optional header brand icon path or opt out with "".
     *
     * By default (`nullptr`), `/api/app` auto-detects compiled consumer assets
     * in precedence order: `brand-icon.svg` -> `favicon.svg` -> `icon-192.png`.
     * Pass `""` to suppress the header icon while keeping favicons/PWA tags,
     * or pass a custom URL path to override the header icon.
     *
     * @note Must be called before begin() — the value is captured by copy
     *       into route handlers at begin() time.
     *
     * @param path  Pointer to a string with static lifetime (or nullptr).
     */
    void setBrandIcon(const char* path) { _brandIcon = path; }

    /** @brief Return the configured brand icon override (nullptr if auto-detected). */
    const char* getBrandIcon() const { return _brandIcon; }

    /**
     * @brief Resolve the header brand icon URL for `/api/app`.
     *
     * Applies explicit override/suppression first (`""` returns nullptr), then
     * falls back across compiled-in assets: `brand-icon.svg` -> `favicon.svg` -> `icon-192.png`.
     */
    static const char* resolveBrandIcon(const char* overridePath,
                                        bool hasBrandIconSvg,
                                        bool hasFaviconSvg,
                                        bool hasIcon192Png);

    /**
     * @brief Set an optional release notes URL template returned by /api/system.
     *
     * @note Must be called before begin() — the value is captured by copy
     *       into route handlers at begin() time.
     *
     * @param url Pointer to a string with static lifetime.
     */
    void setReleaseNotesUrl(const char* url) { _releaseNotesUrl = url; }
};

