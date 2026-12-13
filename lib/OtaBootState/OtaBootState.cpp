/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Library: lib/OtaBootState/OtaBootState.cpp
 * Description: Implementation of OtaBootState RTC_NOINIT_ATTR one-shot mailbox.
 */

#include "OtaBootState.hpp"

#include <esp_system.h>
#ifdef ESP_PLATFORM
#include <esp_attr.h>
#endif

#include <cstring>

namespace {

// POD structs placed in .rtc_noinit — MUST NOT have default member initializers
// or runtime constructors so startup code never overwrites RTC_NOINIT storage.
struct OtaBootRequest {
    uint32_t magic;
    uint8_t  schemaVersion;
    uint8_t  intent;
    uint8_t  hasSessionToken;
    uint8_t  sessionToken[16];
    char     channel[16];
    char     expectedVersion[32];
    uint32_t crc32;
};

struct OtaBootResult {
    uint32_t magic;
    uint8_t  schemaVersion;
    uint8_t  outcome;
    int16_t  errorCode;
    char     message[80];
    uint32_t crc32;
};

RTC_NOINIT_ATTR static OtaBootRequest s_rtcRequest;
RTC_NOINIT_ATTR static OtaBootResult  s_rtcResult;

struct LatchStorage {
    OtaBootState::LatchedState state{};
    bool latched = false;
};

// Function-local static avoids static initialization order fiasco across TUs.
LatchStorage& latchStorage() {
    static LatchStorage s_storage;
    return s_storage;
}

uint32_t computeCrc32(const void* data, size_t len) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            const uint32_t mask = (crc & 1u) ? 0xEDB88320u : 0u;
            crc = (crc >> 1) ^ mask;
        }
    }
    return ~crc;
}

void copyTruncated(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    std::strncpy(dst, src, dstSize - 1);
    dst[dstSize - 1] = '\0';
}

bool isValidIntent(uint8_t rawIntent) {
    return rawIntent == static_cast<uint8_t>(OtaBootIntent::PullUpdate) ||
           rawIntent == static_cast<uint8_t>(OtaBootIntent::UploadWindow);
}

bool isValidOutcome(uint8_t rawOutcome) {
    return rawOutcome == static_cast<uint8_t>(OtaBootOutcome::Failed) ||
           rawOutcome == static_cast<uint8_t>(OtaBootOutcome::WifiTimeout) ||
           rawOutcome == static_cast<uint8_t>(OtaBootOutcome::UploadTimeout);
}

} // namespace

const OtaBootState::LatchedState& OtaBootState::latchEarly() {
    LatchStorage& storage = latchStorage();
    if (storage.latched) {
        return storage.state;
    }

    storage.latched = true;
    storage.state = LatchedState{};

    OtaBootRequest req;
    std::memcpy(&req, &s_rtcRequest, sizeof(req));
    // Unconditionally disarm RTC_NOINIT request immediately so any crash,
    // watchdog reset, brownout, or power loss falls back to BootMode::Normal.
    std::memset(&s_rtcRequest, 0, sizeof(s_rtcRequest));

    const bool swReset = (esp_reset_reason() == ESP_RST_SW);
    const uint32_t expectedCrc = computeCrc32(&req, offsetof(OtaBootRequest, crc32));

    if (swReset &&
        req.magic == kRequestMagic &&
        req.schemaVersion == kSchemaVersion &&
        req.crc32 == expectedCrc &&
        isValidIntent(req.intent)) {
        storage.state.bootMode = BootMode::OtaMaintenance;
        storage.state.intent   = static_cast<OtaBootIntent>(req.intent);

        if (storage.state.intent == OtaBootIntent::UploadWindow) {
            storage.state.hasSessionToken = (req.hasSessionToken != 0);
            if (storage.state.hasSessionToken) {
                std::memcpy(storage.state.sessionToken, req.sessionToken,
                            sizeof(storage.state.sessionToken));
            }
        } else if (storage.state.intent == OtaBootIntent::PullUpdate) {
            req.channel[sizeof(req.channel) - 1] = '\0';
            req.expectedVersion[sizeof(req.expectedVersion) - 1] = '\0';
            copyTruncated(storage.state.channel, sizeof(storage.state.channel), req.channel);
            copyTruncated(storage.state.expectedVersion,
                          sizeof(storage.state.expectedVersion),
                          req.expectedVersion);
        }
    }

    std::memset(&req, 0, sizeof(req));
    return storage.state;
}

bool OtaBootState::armPullUpdate(const char* channel, const char* expectedVersion) {
    // Clear any stale result from an earlier OTA cycle.
    std::memset(&s_rtcResult, 0, sizeof(s_rtcResult));

    OtaBootRequest req;
    std::memset(&req, 0, sizeof(req));
    req.magic           = kRequestMagic;
    req.schemaVersion   = kSchemaVersion;
    req.intent          = static_cast<uint8_t>(OtaBootIntent::PullUpdate);
    req.hasSessionToken = 0;
    copyTruncated(req.channel, sizeof(req.channel), channel);
    copyTruncated(req.expectedVersion, sizeof(req.expectedVersion), expectedVersion);
    req.crc32 = computeCrc32(&req, offsetof(OtaBootRequest, crc32));

    std::memcpy(&s_rtcRequest, &req, sizeof(req));
    std::memset(&req, 0, sizeof(req));
    return true;
}

bool OtaBootState::armUploadWindow(const uint8_t* sessionToken, bool hasSessionToken) {
    // Clear any stale result from an earlier OTA cycle.
    std::memset(&s_rtcResult, 0, sizeof(s_rtcResult));

    OtaBootRequest req;
    std::memset(&req, 0, sizeof(req));
    req.magic         = kRequestMagic;
    req.schemaVersion = kSchemaVersion;
    req.intent        = static_cast<uint8_t>(OtaBootIntent::UploadWindow);
    if (hasSessionToken && sessionToken != nullptr) {
        req.hasSessionToken = 1;
        std::memcpy(req.sessionToken, sessionToken, sizeof(req.sessionToken));
    } else {
        req.hasSessionToken = 0;
    }
    req.crc32 = computeCrc32(&req, offsetof(OtaBootRequest, crc32));

    std::memcpy(&s_rtcRequest, &req, sizeof(req));
    std::memset(&req, 0, sizeof(req));
    return true;
}

void OtaBootState::clearRequest() {
    std::memset(&s_rtcRequest, 0, sizeof(s_rtcRequest));
}

void OtaBootState::clearLatchedSessionToken() {
    LatchStorage& storage = latchStorage();
    std::memset(storage.state.sessionToken, 0, sizeof(storage.state.sessionToken));
    storage.state.hasSessionToken = false;
}

void OtaBootState::writeResult(OtaBootOutcome outcome, int16_t errorCode, const char* message) {
    OtaBootResult res;
    std::memset(&res, 0, sizeof(res));
    res.magic         = kResultMagic;
    res.schemaVersion = kSchemaVersion;
    res.outcome       = static_cast<uint8_t>(outcome);
    res.errorCode     = errorCode;
    copyTruncated(res.message, sizeof(res.message), message);
    res.crc32 = computeCrc32(&res, offsetof(OtaBootResult, crc32));

    std::memcpy(&s_rtcResult, &res, sizeof(res));
}

bool OtaBootState::consumeResult(OtaBootOutcome& outcomeOut,
                                 int16_t& errorCodeOut,
                                 char* msgBuf,
                                 size_t msgBufSize) {
    outcomeOut   = OtaBootOutcome::None;
    errorCodeOut = 0;
    if (msgBuf && msgBufSize > 0) {
        msgBuf[0] = '\0';
    }

    OtaBootResult res;
    std::memcpy(&res, &s_rtcResult, sizeof(res));
    // Unconditionally clear RTC_NOINIT result so outcomes are strictly one-shot.
    std::memset(&s_rtcResult, 0, sizeof(s_rtcResult));

    const bool swReset = (esp_reset_reason() == ESP_RST_SW);
    const uint32_t expectedCrc = computeCrc32(&res, offsetof(OtaBootResult, crc32));

    if (!swReset ||
        res.magic != kResultMagic ||
        res.schemaVersion != kSchemaVersion ||
        res.crc32 != expectedCrc ||
        !isValidOutcome(res.outcome)) {
        return false;
    }

    res.message[sizeof(res.message) - 1] = '\0';
    outcomeOut   = static_cast<OtaBootOutcome>(res.outcome);
    errorCodeOut = res.errorCode;
    copyTruncated(msgBuf, msgBufSize, res.message);
    return true;
}

void OtaBootState::resetForTesting() {
    std::memset(&s_rtcRequest, 0, sizeof(s_rtcRequest));
    std::memset(&s_rtcResult, 0, sizeof(s_rtcResult));
    LatchStorage& storage = latchStorage();
    storage.state = LatchedState{};
    storage.latched = false;
}

#ifdef UNIT_TEST
void OtaBootState::simulateRebootKeepRtcForTesting() {
    LatchStorage& storage = latchStorage();
    storage.state = LatchedState{};
    storage.latched = false;
}

void OtaBootState::corruptRequestCrcForTesting() {
    s_rtcRequest.crc32 ^= 0x00000001u;
}

void OtaBootState::corruptResultCrcForTesting() {
    s_rtcResult.crc32 ^= 0x00000001u;
}
#endif
