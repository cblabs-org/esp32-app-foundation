/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: lib/OTADownloadEngine/OTADownloadEngine.hpp
 * Description: OTA firmware download engine. Handles the complete
 *              download→verify→flash pipeline: redirect-aware HTTP fetching,
 *              .sig signature file retrieval, ESP32 binary header validation,
 *              partition space checks, chunked streaming writes through the
 *              Update library, and IOTAVerifier-based cryptographic signature
 *              verification.
 *
 *              This is a utility class in lib/ — not a module. It is consumed
 *              by OTAUpdateManager (WO3) which orchestrates the full OTA
 *              lifecycle. The engine accepts a WiFiClient& from the caller
 *              and never creates its own network client.
 *
 * Exported Functions/Classes:
 * - OTAProgressCallback:  Function type for download progress notifications
 * - OTAPreCommitCallback: Function type for pre-commit hook before Update.end()
 * - OTADownloadEngine: Download engine class for OTA firmware updates
 *   - setVerifier():          Inject an IOTAVerifier for cryptographic checks
 *   - setProgressCallback():  Register a progress notification callback
 *   - setPreCommitCallback(): Register a pre-commit callback before Update.end()
 *   - setHttpTimeout():       Configure HTTP client timeout (default 8000ms)
 *   - fetchSignature():       Download .sig file following HTTP redirects
 *   - downloadAndFlash():     Download, verify, and flash a firmware binary
 *   - getLastError():         Retrieve the last OTAError code
 *   - getLastErrorString():   Retrieve a human-readable error description
 */

#pragma once

#include "../../include/interfaces/IOTAVerifier.hpp"
#include "OTAError.hpp"

#include <cstddef>
#include <cstdint>
#include <string>


    #include <Arduino.h>
    // WiFiClient is a typedef for NetworkClient in the ESP32 Arduino framework.
    // Forward-declare the real class and replicate the typedef to avoid pulling
    // the full WiFi library into the LDF dependency graph from this header.
    #include <WiFiClient.h>
    typedef NetworkClient WiFiClient;
    // Forward declaration only — heavy HTTPClient header included in .cpp
    class HTTPClient;

/**
 * @brief Callback type for reporting OTA download progress.
 *
 * Static function pointer — replaces std::function to avoid hidden heap
 * allocations from lambda captures (GRAVE-05 compliance).
 *
 * @param context      Opaque pointer forwarded from setProgressCallback().
 * @param bytesWritten Number of bytes written so far.
 * @param totalSize    Total firmware size in bytes.
 */
using OTAProgressCallback = void(*)(void* context, size_t bytesWritten, size_t totalSize);

/**
 * @brief Callback type invoked immediately before Update.end() commits an OTA image.
 *
 * Static function pointer + opaque context to avoid std::function heap overhead
 * and keep OTADownloadEngine decoupled from NVS/Preferences. Invoked only after
 * size, SHA-256, and cryptographic signature verification have all passed.
 *
 * @param context Opaque pointer forwarded from setPreCommitCallback().
 */
using OTAPreCommitCallback = void(*)(void* context);

/**
 * @brief OTA firmware download engine.
 *
 * Handles redirect-following HTTP fetches from release asset URLs,
 * .sig signature file retrieval, ESP32 binary header verification (0xE9),
 * partition space validation, chunked streaming flash writes, and
 * IOTAVerifier-based cryptographic signature verification.
 *
 * The engine does NOT create its own WiFiClient — the caller provides
 * a configured client (secure or insecure). The caller is also responsible
 * for calling _verifier->begin(publicKey) before invoking downloadAndFlash().
 */
class OTADownloadEngine {
public:
    /** @brief Construct a OTADownloadEngine instance. */
    OTADownloadEngine();
    /** @brief Destructor for OTADownloadEngine. */
    ~OTADownloadEngine() = default;

    /**
     * @brief Set the IOTAVerifier to use during download. Ownership is NOT transferred.
     * @param verifier Pointer to an IOTAVerifier instance, or nullptr to disable verification.
     */
    void setVerifier(IOTAVerifier* verifier);

    /**
     * @brief Set the progress callback invoked after each chunk is written.
     * @param cb      Static function pointer receiving (context, bytesWritten, totalSize).
     * @param context Opaque pointer forwarded to the callback as its first argument.
     */
    void setProgressCallback(OTAProgressCallback cb, void* context = nullptr);

    /**
     * @brief Set a pre-commit callback invoked immediately before Update.end().
     *
     * Fired only after expected size, SHA-256, and cryptographic signature checks
     * have all passed — never on aborted or rejected downloads. Returns void so a
     * best-effort predecessor snapshot hiccup does not block a verified upgrade.
     *
     * @param cb      Static function pointer receiving (context).
     * @param context Opaque pointer forwarded to the callback.
     */
    void setPreCommitCallback(OTAPreCommitCallback cb, void* context = nullptr);

    /**
     * @brief Set the HTTP client timeout in milliseconds.
     * @param timeoutMs Timeout value (default: 8000).
     */
    void setHttpTimeout(int timeoutMs);

    /**
     * @brief Set the expected firmware version for pre-flash validation.
     *
     * If set, downloadAndFlash() will read the esp_app_desc_t from the
     * first chunk of the binary and compare its version field against
     * this string. On mismatch, the download is aborted before any
     * flash writes occur.
     *
     * @param version  The expected BUILD_VERSION string (e.g. "v0.0.11-dev.13").
     *                 A leading 'v' or 'V' is automatically stripped.
     *                 Pass nullptr or empty string to disable the check.
     */
    void setExpectedVersion(const char* version);

    /**
     * @brief Set the expected firmware binary size in bytes.
     *
     * When > 0, downloadAndFlash() rejects mismatched Content-Length pre-flash
     * and mismatched written byte count post-download with OTAError::SizeMismatch.
     *
     * @param expectedSize Expected size in bytes (0 = disabled).
     */
    void setExpectedSize(uint32_t expectedSize);

    /**
     * @brief Set the expected SHA-256 hex digest (64 hex chars).
     *
     * When non-empty, downloadAndFlash() computes a streaming SHA-256 over the
     * downloaded firmware and rejects mismatches (or malformed expected hex)
     * with OTAError::Sha256Mismatch before Update.end().
     *
     * @param sha256Hex Null-terminated 64-char hex string, or nullptr/empty to disable.
     */
    void setExpectedSha256(const char* sha256Hex);

    /**
     * @brief Set the device identity for HTTP User-Agent header in download requests.
     *
     * Format generated: "<sanitised-name>/<version> (ESP32-http-Update)"
     * If name or version is nullptr or empty, defaults to "ESP32-http-Update".
     *
     * @param name    Sanitised device name (e.g. "weather-station").
     * @param version Firmware version string (e.g. "0.1.0-dev.5" or BUILD_VERSION).
     */
    void setDeviceIdentity(const char* name, const char* version);

    /**
     * @brief Get the configured User-Agent string.
     * @return Null-terminated C-string with the User-Agent.
     */
    const char* getUserAgent() const { return _userAgent; }

    /**
     * @brief Download the signature file from the given URL, following redirects.
     *
     * Performs a redirect-aware HTTP GET (up to kMaxRedirects hops) to fetch
     * the detached .sig file from a release asset URL.
     *
     * @param client     Active WiFiClient (secure or insecure), provided by caller.
     * @param sigUrl     URL of the .sig file (HTTPS asset URL).
     * @param token      Optional access token for private release repos.
     * @param sigBuf     Output buffer for the raw signature bytes.
     * @param sigBufSize Size of the output buffer.
     * @return Number of bytes read, or 0 on failure.
     */
    size_t fetchSignature(WiFiClient& client, const std::string& sigUrl,
                          const std::string& token, uint8_t* sigBuf, size_t sigBufSize);

    /**
     * @brief Download, verify, and flash the firmware binary.
     *
     * Orchestrates the complete binary download pipeline:
     * redirect-following fetch → content-length validation → partition space
     * check → header verification (0xE9) → chunked streaming write with
     * per-chunk verifier accumulation → signature verification → Update.end().
     *
     * @param client  Active WiFiClient (secure or insecure), provided by caller.
     * @param binUrl  URL of the .bin file (HTTPS asset URL).
     * @param token   Optional access token for private release repos.
     * @param sigBuf  Previously-fetched signature bytes (from fetchSignature).
     * @param sigLen  Length of the signature.
     * @return OTAError::None on success, specific error otherwise.
     */
    OTAError downloadAndFlash(WiFiClient& client, const std::string& binUrl,
                              const std::string& token, const uint8_t* sigBuf, size_t sigLen);

    /**
     * @brief Get the last error code.
     * @return The OTAError from the most recent operation.
     */
    OTAError getLastError() const;

    /**
     * @brief Get human-readable string for the last error.
     * @return Null-terminated C-string describing the error.
     */
    const char* getLastErrorString() const;

    /**
     * @brief Extract the host string from a URL safely.
     * @param urlStr The full URL.
     * @return The extracted host, or an empty string if malformed.
     */
    static String extractHost(const std::string& urlStr);

    /**
     * @brief Rollover-safe elapsed-timeout check using unsigned 32-bit arithmetic.
     * @param startMs   Start timestamp in milliseconds.
     * @param nowMs     Current timestamp in milliseconds.
     * @param timeoutMs Timeout duration in milliseconds.
     * @return true if (nowMs - startMs) >= timeoutMs.
     */
    static bool isTimeoutElapsed(uint32_t startMs, uint32_t nowMs, uint32_t timeoutMs);

    /**
     * @brief Validate ESP32 binary magic byte (0xE9) and optional esp_app_desc_t version.
     *
     * Fail-closed: if expectedVersion is non-empty, requires len >= 288 bytes,
     * valid ESP_APP_DESC_MAGIC_WORD, and matching version (with optional leading 'v'/'V'
     * stripped from both).
     *
     * @param buf             Pointer to initial binary bytes.
     * @param len             Number of valid bytes in buf.
     * @param expectedVersion Expected version string, or nullptr/empty to skip version check.
     * @param outErr          [out] Specific OTAError on failure, OTAError::None on success.
     * @return true if valid, false otherwise.
     */
    static bool validateAppDescVersion(const uint8_t* buf, size_t len,
                                       const char* expectedVersion, OTAError& outErr);

    /**
     * @brief Compare a 32-byte SHA-256 digest against a 64-character hex string (case-insensitive).
     *
     * Rejects nullptr inputs and malformed non-64-character or non-hex strings.
     *
     * @param digest      32-byte binary SHA-256 digest.
     * @param expectedHex 64-character hexadecimal string.
     * @return true if digest matches expectedHex, false otherwise.
     */
    static bool compareSha256Hex(const uint8_t digest[32], const char* expectedHex);

private:
    IOTAVerifier*        _verifier        = nullptr;  // Optional verifier (not owned)
    OTAProgressCallback  _progressCb      = nullptr;  // Progress notification callback
    void*                _progressCtx     = nullptr;  // Opaque context for _progressCb
    OTAPreCommitCallback _preCommitCb     = nullptr;  // Pre-commit hook before Update.end()
    void*                _preCommitCtx    = nullptr;  // Opaque context for _preCommitCb
    int                  _httpTimeout     = 8000;     // HTTP client timeout in ms
    OTAError             _lastError       = OTAError::None; // Most recent error
    char                 _expectedVersion[32] = {};   // Expected version for pre-flash validation
    uint32_t             _expectedSize    = 0;        // Expected firmware binary size (0 = skip)
    char                 _expectedSha256[65] = {};    // Expected 64-char SHA-256 hex (empty = skip)
    char                 _userAgent[96]   = "ESP32-http-Update"; // HTTP User-Agent header string

    static constexpr int kMaxRedirects = 5;       // Maximum redirect hops before failure ///< Maximum kmaxredirects
    static constexpr size_t kChunkSize = 1024;    // Streaming read/write buffer size ///< Size of kchunksize

    /**
     * @brief Follow HTTP redirects and return the final response code.
     *
     * Loops up to kMaxRedirects times, extracting the Location header on
     * 301/302/307/308 responses. On a non-redirect response, returns the
     * HTTP status code with the HTTPClient left in a connected state.
     *
     * @param client Active WiFiClient reference.
     * @param http   HTTPClient instance to use for requests.
     * @param url    Initial URL to fetch.
     * @param token  Optional access token.
     * @return HTTP status code on success, or -1 on redirect exhaustion/failure.
     */
    int followRedirects(WiFiClient& client, HTTPClient& http,
                        const std::string& url, const std::string& token);
};
