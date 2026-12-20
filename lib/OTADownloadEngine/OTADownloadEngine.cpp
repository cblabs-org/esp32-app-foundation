/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: lib/OTADownloadEngine/OTADownloadEngine.cpp
 * Description: Implementation of the OTA Download Engine — redirect-aware
 *              OTA binary downloader with signature fetch, ESP32 header
 *              verification, partition validation, chunked streaming flash
 *              writes, and IOTAVerifier cryptographic verification.
 *
 *              On hardware: full implementation using WiFiClient, HTTPClient,
 *              and the ESP32 Update library.
 *              On native: stub implementations that return safe failure values,
 *              enabling unit tests for the interface contract without hardware.
 *
 * Exported Functions/Classes:
 * - OTADownloadEngine: [Class implementation]
 *   - setVerifier():          Store verifier pointer
 *   - setProgressCallback():  Store progress callback
 *   - setPreCommitCallback(): Store pre-commit callback
 *   - setHttpTimeout():       Store timeout value
 *   - fetchSignature():       Redirect-aware .sig download (hardware) / stub (native)
 *   - downloadAndFlash():     Full download→verify→flash pipeline (hardware) / stub (native)
 *   - getLastError():         Return last OTAError
 *   - getLastErrorString():   Return human-readable error string
 *   - followRedirects():      Internal redirect follower (hardware) / stub (native)
 */

#include "OTADownloadEngine.hpp"
#include "platform/LogShim.h"
#include "DeepStackExecutor.h"

static constexpr const char* TAG = "OTADownloadEngine";

// =============================================================================
// Common implementations (both hardware and native)
// =============================================================================

/**
 * @brief Default constructor — initializes all members to safe defaults.
 */
OTADownloadEngine::OTADownloadEngine()
    : _verifier(nullptr)
    , _progressCb(nullptr)
    , _progressCtx(nullptr)
    , _preCommitCb(nullptr)
    , _preCommitCtx(nullptr)
    , _httpTimeout(8000)
    , _lastError(OTAError::None)
{
}

/**
 * @brief Set the IOTAVerifier to use during download. Ownership is NOT transferred.
 * @param verifier Pointer to an IOTAVerifier instance, or nullptr to disable verification.
 */
void OTADownloadEngine::setVerifier(IOTAVerifier* verifier) {
    _verifier = verifier;
}

/**
 * @brief Set the progress callback invoked after each chunk is written.
 * @param cb Callback receiving (bytesWritten, totalSize).
 */
void OTADownloadEngine::setProgressCallback(OTAProgressCallback cb, void* context) {
    _progressCb = cb;
    _progressCtx = context;
}

/**
 * @brief Set a pre-commit callback invoked immediately before Update.end().
 * @param cb      Static function pointer receiving (context).
 * @param context Opaque pointer forwarded to the callback.
 */
void OTADownloadEngine::setPreCommitCallback(OTAPreCommitCallback cb, void* context) {
    _preCommitCb = cb;
    _preCommitCtx = context;
}

/**
 * @brief Set the HTTP client timeout in milliseconds.
 * @param timeoutMs Timeout value (default: 8000).
 */
void OTADownloadEngine::setHttpTimeout(int timeoutMs) {
    _httpTimeout = timeoutMs;
}

/**
 * @brief Set the device identity for HTTP User-Agent header in download requests.
 *
 * Formats: "<sanitised-name>/<version> (ESP32-http-Update)"
 * If name or version is nullptr or empty, defaults to "ESP32-http-Update".
 *
 * @param name    Sanitised device name (e.g. "weather-station").
 * @param version Firmware version string (e.g. "0.1.0-dev.5" or BUILD_VERSION).
 */
void OTADownloadEngine::setDeviceIdentity(const char* name, const char* version) {
    if (name && name[0] != '\0' && version && version[0] != '\0') {
        snprintf(_userAgent, sizeof(_userAgent), "%s/%s (ESP32-http-Update)", name, version);
    } else {
        strlcpy(_userAgent, "ESP32-http-Update", sizeof(_userAgent));
    }
}

/**
 * @brief Get the last error code.
 * @return The OTAError from the most recent operation.
 */
OTAError OTADownloadEngine::getLastError() const {
    return _lastError;
}

/**
 * @brief Get human-readable string for the last error.
 * @return Null-terminated C-string describing the error.
 */
const char* OTADownloadEngine::getLastErrorString() const {
    return otaErrorToString(_lastError);
}

/**
 * @brief Set the expected firmware version for pre-flash validation.
 *
 * Stores the version string (stripping any leading 'v'/'V' prefix) into
 * the fixed-size _expectedVersion buffer. When set, downloadAndFlash()
 * will validate the binary's esp_app_desc_t.version field against this
 * string before any flash writes occur.
 *
 * @param version  Expected version string, or nullptr/empty to disable.
 */
void OTADownloadEngine::setExpectedVersion(const char* version) {
    if (version && version[0] != '\0') {
        // Strip leading 'v' or 'V' — BUILD_VERSION omits it
        const char* v = version;
        if (v[0] == 'v' || v[0] == 'V') {
            v++;
        }
        strncpy(_expectedVersion, v, sizeof(_expectedVersion) - 1);
        _expectedVersion[sizeof(_expectedVersion) - 1] = '\0';
    } else {
        _expectedVersion[0] = '\0';
    }
}

void OTADownloadEngine::setExpectedSize(uint32_t expectedSize) {
    _expectedSize = expectedSize;
}

void OTADownloadEngine::setExpectedSha256(const char* sha256Hex) {
    if (sha256Hex && sha256Hex[0] != '\0') {
        strncpy(_expectedSha256, sha256Hex, sizeof(_expectedSha256) - 1);
        _expectedSha256[sizeof(_expectedSha256) - 1] = '\0';
    } else {
        _expectedSha256[0] = '\0';
    }
}


// =============================================================================
// Hardware implementation — full OTA download engine
// =============================================================================

#include <WiFiClient.h>
#include <esp_app_format.h>
#include <esp_app_desc.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Esp.h>
#include "esp_task_wdt.h"
#include <mbedtls/md.h>
#include <algorithm>
#include <cctype>
#include <cstring>

namespace {
constexpr size_t kAppDescOffset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
constexpr size_t kMinHeaderBytes = kAppDescOffset + sizeof(esp_app_desc_t);
static_assert(kMinHeaderBytes == 288, "ESP32 image header + segment header + app_desc must be 288 bytes");

struct MdContextGuard {
    mbedtls_md_context_t ctx;
    bool active = false;
    MdContextGuard() { mbedtls_md_init(&ctx); }
    ~MdContextGuard() { mbedtls_md_free(&ctx); }
};

struct TaskWdtStreamGuard {
    bool added = false;
    TaskWdtStreamGuard() {
        added = (esp_task_wdt_add(NULL) == ESP_OK);
    }
    ~TaskWdtStreamGuard() {
        if (added) {
            esp_task_wdt_delete(NULL);
        }
    }
    void reset() const {
        if (added) {
            esp_task_wdt_reset();
        }
    }
    TaskWdtStreamGuard(const TaskWdtStreamGuard&) = delete;
    TaskWdtStreamGuard& operator=(const TaskWdtStreamGuard&) = delete;
};

void abortAndScrubInactiveSlot() {
    Update.abort();
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    if (next != nullptr && next->size >= 4096u) {
        esp_err_t err = esp_partition_erase_range(next, 0, 4096u);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "abortAndScrubInactiveSlot: failed to erase first sector of '%s' (%d)",
                     next->label ? next->label : "unknown", static_cast<int>(err));
        }
    }
}
} // namespace

bool OTADownloadEngine::isTimeoutElapsed(uint32_t startMs, uint32_t nowMs, uint32_t timeoutMs) {
    return (nowMs - startMs) >= timeoutMs;
}

bool OTADownloadEngine::validateAppDescVersion(const uint8_t* buf, size_t len,
                                               const char* expectedVersion, OTAError& outErr) {
    if (buf == nullptr || len == 0 || buf[0] != 0xE9) {
        ESP_LOGE(TAG, "Binary header invalid — expected 0xE9, got 0x%02X",
                 (buf != nullptr && len > 0) ? buf[0] : 0u);
        outErr = OTAError::BinaryHeaderInvalid;
        return false;
    }

    if (expectedVersion == nullptr || expectedVersion[0] == '\0') {
        outErr = OTAError::None;
        return true;
    }

    const char* exp = expectedVersion;
    if (exp[0] == 'v' || exp[0] == 'V') {
        exp++;
    }
    if (exp[0] == '\0') {
        outErr = OTAError::None;
        return true;
    }

    if (len < kMinHeaderBytes) {
        ESP_LOGE(TAG, "Binary too small for app descriptor (%u < %u bytes) — fail-closed",
                 static_cast<unsigned>(len), static_cast<unsigned>(kMinHeaderBytes));
        outErr = OTAError::BinaryHeaderInvalid;
        return false;
    }

    esp_app_desc_t appDesc{};
    memcpy(&appDesc, buf + kAppDescOffset, sizeof(appDesc));

    if (appDesc.magic_word != ESP_APP_DESC_MAGIC_WORD) {
        ESP_LOGE(TAG, "App descriptor magic word invalid (0x%08X) — fail-closed",
                 static_cast<unsigned>(appDesc.magic_word));
        outErr = OTAError::BinaryHeaderInvalid;
        return false;
    }

    char binaryVersion[32];
    memcpy(binaryVersion, appDesc.version, sizeof(binaryVersion));
    binaryVersion[sizeof(binaryVersion) - 1] = '\0';

    const char* cmpVersion = binaryVersion;
    if (cmpVersion[0] == 'v' || cmpVersion[0] == 'V') {
        cmpVersion++;
    }

    if (strncmp(cmpVersion, exp, sizeof(binaryVersion)) != 0) {
        ESP_LOGE(TAG, "SAFETY ABORT: Binary version mismatch — binary contains '%s', expected '%s'",
                 cmpVersion, exp);
        outErr = OTAError::BinaryVersionMismatch;
        return false;
    }

    ESP_LOGI(TAG, "Binary version validated: '%s' matches expected", cmpVersion);
    outErr = OTAError::None;
    return true;
}

bool OTADownloadEngine::compareSha256Hex(const uint8_t digest[32], const char* expectedHex) {
    if (digest == nullptr || expectedHex == nullptr) {
        return false;
    }
    if (strlen(expectedHex) != 64) {
        return false;
    }
    char actualHex[65];
    for (size_t i = 0; i < 32; ++i) {
        snprintf(actualHex + (i * 2), 3, "%02x", digest[i]);
    }
    actualHex[64] = '\0';
    for (size_t i = 0; i < 64; ++i) {
        if (tolower(static_cast<unsigned char>(actualHex[i])) !=
            tolower(static_cast<unsigned char>(expectedHex[i]))) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Follow HTTP redirects and return the final response code.
 *
 * Loops up to kMaxRedirects times. Each iteration opens a new HTTP request
 * with download headers (User-Agent, Cache-Control, Accept,
 * Authorization) and disables auto-redirect to
 * manually follow 301/302/307/308 responses via the Location header.
 *
 * Uses HTTP/1.0 to avoid chunked transfer encoding complications on
 * constrained devices.
 *
 * @param client Active WiFiClient reference.
 * @param http   HTTPClient instance to use for requests.
 * @param url    Initial URL to fetch.
 * @param token  Optional GitHub access token.
 * @return HTTP status code on success, or -1 on redirect exhaustion/failure.
 */
int OTADownloadEngine::followRedirects(WiFiClient& client, HTTPClient& http,
                                        const std::string& url, const std::string& token) {
    std::string currentUrl = url;
    String initialHost = extractHost(url);

    for (int hop = 0; hop < kMaxRedirects; hop++) {
        // --- Begin HTTP request for this hop ---
        if (!http.begin(client, String(currentUrl.c_str()))) {
            ESP_LOGE(TAG, "http.begin() failed for URL: %s", currentUrl.c_str());
            return -1;
        }

        // Configure headers for GitHub release asset API
        http.useHTTP10(true);
        http.setTimeout(_httpTimeout);
        http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
        http.setUserAgent(_userAgent);
        http.addHeader("Cache-Control", "no-cache");
        http.addHeader("Accept", "application/octet-stream");

        String currentHost = extractHost(currentUrl);
        if (!token.empty() && currentHost.length() > 0 && currentHost == initialHost) {
            http.addHeader("Authorization", String(("Bearer " + token).c_str()));
        }

        int code = http.GET();

        // --- Check for redirect responses ---
        if (code == HTTP_CODE_MOVED_PERMANENTLY  || code == HTTP_CODE_FOUND ||
            code == HTTP_CODE_TEMPORARY_REDIRECT || code == HTTP_CODE_PERMANENT_REDIRECT) {
            String newUrl = http.getLocation();
            http.end();

            if (newUrl.length() == 0) {
                ESP_LOGE(TAG, "Redirect response but empty Location header at hop %d", hop + 1);
                return -1;
            }

            ESP_LOGD(TAG, "Redirect hop %d/%d → %s", hop + 1, kMaxRedirects, newUrl.c_str());
            currentUrl = newUrl.c_str();
            continue;
        }

        // --- Non-redirect response: return the code with connection open ---
        return code;
    }

    // Exhausted all redirect hops
    ESP_LOGE(TAG, "Exceeded maximum redirect hops (%d)", kMaxRedirects);
    return -1;
}

/**
 * @brief Download the signature file from the given URL, following redirects.
 *
 * Uses followRedirects() to navigate GitHub's asset CDN redirects, then reads
 * the response body into the caller's buffer with a timeout-guarded loop.
 *
 * @param client     Active WiFiClient (secure or insecure), provided by caller.
 * @param sigUrl     URL of the .sig file (GitHub API asset URL).
 * @param token      Optional GitHub access token for private repos.
 * @param sigBuf     Output buffer for the raw signature bytes.
 * @param sigBufSize Size of the output buffer.
 * @return Number of bytes read, or 0 on failure.
 */
size_t OTADownloadEngine::fetchSignature(WiFiClient& client, const std::string& sigUrl,
                                          const std::string& token, uint8_t* sigBuf, size_t sigBufSize) {
    ESP_LOGI(TAG, "Fetching signature from: %s", sigUrl.c_str());
    HTTPClient http;

    int code = followRedirects(client, http, sigUrl, token);
    int contentLen = http.getSize();

    // --- Validate HTTP response ---
    if (code != HTTP_CODE_OK || contentLen <= 0 || static_cast<size_t>(contentLen) > sigBufSize) {
        ESP_LOGE(TAG, "Signature fetch failed — HTTP %d, Content-Length: %d", code, contentLen);
        http.end();
        _lastError = OTAError::SignatureFetchFailed;
        return 0;
    }

    // --- Read signature bytes with rollover-safe timeout guard ---
    WiFiClient* tcp = http.getStreamPtr();
    if (tcp == nullptr) {
        ESP_LOGE(TAG, "Signature fetch failed — null stream pointer");
        http.end();
        _lastError = OTAError::SignatureFetchFailed;
        return 0;
    }
    size_t bytesRead = 0;
    uint32_t lastActivityMs = static_cast<uint32_t>(millis());
    uint32_t timeoutMs = (_httpTimeout > 0) ? static_cast<uint32_t>(_httpTimeout) : 0u;

    while (bytesRead < static_cast<size_t>(contentLen) &&
           !isTimeoutElapsed(lastActivityMs, static_cast<uint32_t>(millis()), timeoutMs)) {
        if (tcp->available()) {
            size_t remaining = static_cast<size_t>(contentLen) - bytesRead;
            size_t r = tcp->readBytes(sigBuf + bytesRead, remaining);
            if (r > 0) {
                bytesRead += r;
                lastActivityMs = static_cast<uint32_t>(millis()); // Reset timeout on progress
            } else if (!http.connected()) {
                break;
            } else {
                delay(1);
            }
        } else if (!http.connected()) {
            break;
        } else {
            delay(1); // Yield to RTOS scheduler
        }
    }

    http.end();

    if (bytesRead != static_cast<size_t>(contentLen)) {
        ESP_LOGE(TAG, "Signature read incomplete — got %u of %d bytes", (unsigned)bytesRead, contentLen);
        _lastError = OTAError::SignatureFetchFailed;
        return 0;
    }

    ESP_LOGI(TAG, "Signature fetched successfully (%u bytes)", (unsigned)bytesRead);
    return bytesRead;
}

/**
 * @brief Download, verify, and flash the firmware binary.
 *
 * Orchestrates the complete download pipeline:
 * 1. Follow redirects to reach the binary asset
 * 2. Map HTTP error codes to OTAError values
 * 3. Validate content-length and partition space
 * 4. Verify ESP32 binary header magic byte (0xE9)
 * 5. Stream chunks through Update.write() with per-chunk verifier accumulation
 * 6. Verify cryptographic signature post-download
 * 7. Finalize the update with Update.end()
 *
 * @param client  Active WiFiClient (secure or insecure), provided by caller.
 * @param binUrl  URL of the .bin file (GitHub API asset URL).
 * @param token   Optional GitHub access token for private repos.
 * @param sigBuf  Previously-fetched signature bytes (from fetchSignature).
 * @param sigLen  Length of the signature.
 * @return OTAError::None on success, specific error otherwise.
 */
OTAError OTADownloadEngine::downloadAndFlash(WiFiClient& client, const std::string& binUrl,
                                              const std::string& token, const uint8_t* sigBuf, size_t sigLen) {
    ESP_LOGI(TAG, "Beginning firmware download from: %s", binUrl.c_str());
    HTTPClient http;

    // --- Step 1: Follow redirects to reach the binary ---
    int code = followRedirects(client, http, binUrl, token);

    // --- Step 2: Map HTTP error codes ---
    if (code <= 0) {
        ESP_LOGE(TAG, "HTTP connection failed (code: %d)", code);
        http.end();
        _lastError = OTAError::HttpConnectionFailed;
        return _lastError;
    }

    if (code == HTTP_CODE_NOT_FOUND) {
        ESP_LOGE(TAG, "Binary not found — server returned 404");
        http.end();
        _lastError = OTAError::HttpFileNotFound;
        return _lastError;
    }

    if (code == HTTP_CODE_FORBIDDEN) {
        ESP_LOGE(TAG, "Access forbidden — server returned 403");
        http.end();
        _lastError = OTAError::HttpForbidden;
        return _lastError;
    }

    if (code != HTTP_CODE_OK) {
        ESP_LOGE(TAG, "Unexpected HTTP response code: %d", code);
        http.end();
        _lastError = OTAError::HttpWrongResponseCode;
        return _lastError;
    }

    // --- Step 3: Validate content-length & expected size ---
    int contentLen = http.getSize();
    if (contentLen <= 0) {
        ESP_LOGE(TAG, "Server did not report Content-Length");
        http.end();
        _lastError = OTAError::ServerNoContentLength;
        return _lastError;
    }

    if (_expectedSize > 0 && static_cast<uint32_t>(contentLen) != _expectedSize) {
        ESP_LOGE(TAG, "Binary size mismatch pre-flash — reported %d, expected %u",
                 contentLen, static_cast<unsigned>(_expectedSize));
        http.end();
        _lastError = OTAError::SizeMismatch;
        return _lastError;
    }

    ESP_LOGI(TAG, "Binary size reported: %d bytes", contentLen);

    // --- Step 4: Check partition space ---
    int freeSpace = ESP.getFreeSketchSpace();
    if (freeSpace == 0) {
        ESP_LOGE(TAG, "No OTA partition available");
        http.end();
        _lastError = OTAError::NoOtaPartition;
        return _lastError;
    }

    if (contentLen > freeSpace) {
        ESP_LOGE(TAG, "Insufficient space — need %d bytes, have %d", contentLen, freeSpace);
        http.end();
        _lastError = OTAError::InsufficientSpace;
        return _lastError;
    }

    ESP_LOGI(TAG, "Partition space OK: %d free, %d needed", freeSpace, contentLen);

    // --- Step 5: Read first chunk and validate binary header ---
    if (_expectedVersion[0] != '\0' && static_cast<size_t>(contentLen) < kMinHeaderBytes) {
        ESP_LOGE(TAG, "Binary too small (%d bytes) for app descriptor — fail-closed", contentLen);
        http.end();
        _lastError = OTAError::BinaryHeaderInvalid;
        return _lastError;
    }

    WiFiClient* tcp = http.getStreamPtr();
    if (tcp == nullptr) {
        ESP_LOGE(TAG, "Failed to read first chunk — null stream pointer");
        http.end();
        _lastError = OTAError::StreamReadTimeout;
        return _lastError;
    }
    tcp->setTimeout(15000); // 15s — generous for flash write stalls and TLS record gaps
    delay(200); // Brief delay to ensure stream buffer is populated

    // Static buffer — keeps 1 KB off the task stack. Safe because only one
    // OTA download runs at a time. Located in BSS (DRAM), not PSRAM, so it
    // remains accessible during SPI flash write operations.
    static uint8_t buf[kChunkSize];

    // Buffer initial bytes until at least minInitialBytes (288 B when version
    // validation is active) so small initial TCP packets never bypass Gate 3.
    static constexpr uint32_t kReadTimeoutMs = 15000u;
    const size_t minInitialBytes = (_expectedVersion[0] != '\0')
        ? std::min<size_t>(static_cast<size_t>(contentLen), kMinHeaderBytes)
        : 1u;
    const size_t maxInitialRead = std::min<size_t>(static_cast<size_t>(contentLen), kChunkSize);
    size_t firstChunkLen = 0;
    uint32_t startMs = static_cast<uint32_t>(millis());

    while (firstChunkLen < minInitialBytes &&
           !isTimeoutElapsed(startMs, static_cast<uint32_t>(millis()), kReadTimeoutMs)) {
        if (tcp->available()) {
            size_t toRead = maxInitialRead - firstChunkLen;
            size_t got = tcp->readBytes(buf + firstChunkLen, toRead);
            if (got > 0) {
                firstChunkLen += got;
            } else if (!http.connected()) {
                break;
            } else {
                delay(1);
            }
        } else if (!http.connected()) {
            break;
        } else {
            delay(10);
        }
    }

    if (firstChunkLen < minInitialBytes) {
        ESP_LOGE(TAG, "Failed to read initial header bytes — got %u of %u required",
                 static_cast<unsigned>(firstChunkLen), static_cast<unsigned>(minInitialBytes));
        http.end();
        _lastError = OTAError::StreamReadTimeout;
        return _lastError;
    }

    // --- Step 5a & 5b: Validate ESP32 binary magic byte & Gate 3 app_desc version ---
    OTAError headerErr = OTAError::None;
    if (!validateAppDescVersion(buf, firstChunkLen, _expectedVersion, headerErr)) {
        http.end();
        _lastError = headerErr;
        return _lastError;
    }

    // --- Step 6: Initialize streaming SHA-256 (if configured) & Begin Update ---
    MdContextGuard shaGuard;
    if (_expectedSha256[0] != '\0') {
        const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
        if (mdInfo == nullptr ||
            mbedtls_md_setup(&shaGuard.ctx, mdInfo, 0) != 0 ||
            mbedtls_md_starts(&shaGuard.ctx) != 0) {
            ESP_LOGE(TAG, "Failed to initialize SHA-256 digest context");
            http.end();
            _lastError = OTAError::Sha256Mismatch;
            return _lastError;
        }
        shaGuard.active = true;
    }

    // Ensure no screenshots or other deep stack jobs are mid-flight.
    DeepStackExecutor::awaitAllIdle();

    if (!Update.begin(contentLen)) {
        ESP_LOGE(TAG, "Update.begin() failed for size %d", contentLen);
        http.end();
        _lastError = OTAError::UpdateBeginFailed;
        return _lastError;
    }

    // --- Step 7: Warn if no verifier set ---
    if (_verifier == nullptr) {
        ESP_LOGW(TAG, "No IOTAVerifier set — proceeding WITHOUT cryptographic verification");
    }

    size_t totalWritten = 0;

    // Subscribe to TWDT strictly for the chunk-streaming loop (Steps 8-9).
    // Pre-stream phases (redirect TLS handshakes, delay(200), header read,
    // DeepStackExecutor::awaitAllIdle(), Update.begin()) and post-stream
    // phases (SHA-256 finish, RSA verify(), Update.end()) run outside TWDT
    // so blocking TLS/flash operations cannot trip a 5s Task Watchdog.
    {
        TaskWdtStreamGuard wdtGuard;

        // --- Step 8: Report initial progress ---
        if (_progressCb) {
            _progressCb(_progressCtx, 0, static_cast<size_t>(contentLen));
        }
        wdtGuard.reset();

        ESP_LOGI(TAG, "Streaming firmware (%d bytes) in %u-byte chunks...", contentLen, (unsigned)kChunkSize);

        // --- Step 8b: Write the already-buffered first chunk ---
        if (shaGuard.active) {
            mbedtls_md_update(&shaGuard.ctx, buf, firstChunkLen);
        }
        if (_verifier != nullptr) {
            _verifier->update(buf, firstChunkLen);
        }
        if (Update.write(buf, firstChunkLen) != firstChunkLen) {
            ESP_LOGE(TAG, "Update.write() failed on first chunk");
            abortAndScrubInactiveSlot();
            http.end();
            _lastError = OTAError::UpdateWriteFailed;
            return _lastError;
        }
        wdtGuard.reset();

        totalWritten = firstChunkLen;

        if (_progressCb) {
            _progressCb(_progressCtx, totalWritten, static_cast<size_t>(contentLen));
        }

        // --- Step 9: Chunked streaming write for remaining data ---
        while (totalWritten < static_cast<size_t>(contentLen)) {
            size_t remaining = static_cast<size_t>(contentLen) - totalWritten;
            size_t bytesToRead = (remaining < kChunkSize) ? remaining : kChunkSize;

            // Wait for data with retry — TLS record boundaries can cause
            // brief gaps where no decrypted data is available
            size_t bytesRead = 0;
            uint32_t readStartMs = static_cast<uint32_t>(millis());

            while (bytesRead == 0 &&
                   !isTimeoutElapsed(readStartMs, static_cast<uint32_t>(millis()), kReadTimeoutMs)) {
                int avail = tcp->available();
                if (avail > 0) {
                    size_t toRead = std::min<size_t>(static_cast<size_t>(avail), bytesToRead);
                    bytesRead = tcp->readBytes(buf, toRead);
                } else if (!http.connected()) {
                    break;
                } else {
                    wdtGuard.reset();
                    delay(10); // yield to WiFi/TCP stack
                }
            }

            if (bytesRead == 0) {
                ESP_LOGE(TAG, "Stream read timeout at %u/%d bytes (%.1f%%)",
                         (unsigned)totalWritten, contentLen,
                         (totalWritten * 100.0f) / contentLen);
                abortAndScrubInactiveSlot();
                http.end();
                _lastError = OTAError::StreamReadTimeout;
                return _lastError;
            }

            // Feed chunk to streaming SHA-256 and cryptographic verifier if present
            if (shaGuard.active) {
                mbedtls_md_update(&shaGuard.ctx, buf, bytesRead);
            }
            if (_verifier != nullptr) {
                _verifier->update(buf, bytesRead);
            }

            // Write chunk to OTA partition
            if (Update.write(buf, bytesRead) != bytesRead) {
                ESP_LOGE(TAG, "Update.write() failed at offset %u", (unsigned)totalWritten);
                abortAndScrubInactiveSlot();
                http.end();
                _lastError = OTAError::UpdateWriteFailed;
                return _lastError;
            }

            totalWritten += bytesRead;

            // Yield to network stack between chunks and feed TWDT unconditionally
            delay(1);
            wdtGuard.reset();

            // Report progress
            if (_progressCb) {
                _progressCb(_progressCtx, totalWritten, static_cast<size_t>(contentLen));
            }

            // Debug milestone logging at 25% intervals
            size_t quarter = static_cast<size_t>(contentLen) / 4;
            if (quarter > 0 && totalWritten % quarter < kChunkSize) {
                ESP_LOGD(TAG, "Progress: %u/%d bytes (%d%%)",
                         (unsigned)totalWritten, contentLen,
                         static_cast<int>((totalWritten * 100) / contentLen));
            }
        }
    }

    ESP_LOGI(TAG, "Download complete — %u bytes written to flash", (unsigned)totalWritten);

    // --- Step 10: Size, SHA-256, and cryptographic signature verification ---
    if (_expectedSize > 0 && totalWritten != static_cast<size_t>(_expectedSize)) {
        ESP_LOGE(TAG, "SECURITY ABORT: Downloaded size %u != expected %u",
                 static_cast<unsigned>(totalWritten), static_cast<unsigned>(_expectedSize));
        abortAndScrubInactiveSlot();
        http.end();
        _lastError = OTAError::SizeMismatch;
        return _lastError;
    }

    if (shaGuard.active) {
        uint8_t digest[32] = {};
        if (mbedtls_md_finish(&shaGuard.ctx, digest) != 0 ||
            !compareSha256Hex(digest, _expectedSha256)) {
            ESP_LOGE(TAG, "SECURITY ABORT: SHA-256 checksum verification FAILED");
            abortAndScrubInactiveSlot();
            http.end();
            _lastError = OTAError::Sha256Mismatch;
            return _lastError;
        }
        ESP_LOGI(TAG, "SHA-256 checksum verification PASSED");
    }

    if (_verifier != nullptr) {
        // Fail closed: verifier is set, signature MUST be present
        if (sigBuf == nullptr || sigLen == 0) {
            ESP_LOGE(TAG, "SECURITY ABORT: Verifier configured but no signature provided — aborting");
            abortAndScrubInactiveSlot();
            http.end();
            _lastError = OTAError::SignatureFetchFailed;
            return _lastError;
        }
        if (!_verifier->verify(sigBuf, sigLen)) {
            ESP_LOGE(TAG, "Cryptographic signature verification FAILED — update discarded securely");
            abortAndScrubInactiveSlot();
            http.end();
            _lastError = OTAError::SignatureVerifyFailed;
            return _lastError;
        }
        ESP_LOGI(TAG, "Cryptographic signature verification PASSED");
    } else {
        ESP_LOGW(TAG, "No OTA public key — signature verification SKIPPED (dev mode)");
    }

    // --- Step 11: Finalize update ---
    if (_preCommitCb) {
        _preCommitCb(_preCommitCtx);
    }

    if (!Update.end()) {
        ESP_LOGE(TAG, "Update.end() failed");
        http.end();
        _lastError = OTAError::UpdateEndFailed;
        return _lastError;
    }

    http.end();
    ESP_LOGI(TAG, "OTA update finalized successfully");
    _lastError = OTAError::None;
    return _lastError;
}



String OTADownloadEngine::extractHost(const std::string& urlStr) {
    size_t idx = urlStr.find("://");
    if (idx == std::string::npos) return "";
    size_t start = idx + 3;
    size_t end = urlStr.find("/", start);
    if (end == std::string::npos) end = urlStr.length();
    return String(urlStr.substr(start, end - start).c_str());
}
