/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_ota_download_engine/test_ota_download_engine.cpp
 * Description: Native unit tests for the OTADownloadEngine class and OTAError
 *              utilities. Validates the interface contract: default state,
 *              setter safety, error string coverage, and native stub return
 *              values. Uses a lightweight MockVerifier for verifier injection
 *              tests without crypto dependencies.
 *
 * Exported Functions/Classes:
 * - MockVerifier: Minimal IOTAVerifier implementation for testing
 * - OtaDownloadEngineTest: GoogleTest fixture for engine contract tests
 *   - DefaultState_NoVerifier_NullptrByDefault
 *   - SetVerifier_StoresPointer
 *   - SetProgressCallback_StoresCallback
 *   - SetHttpTimeout_StoresValue
 *   - OtaErrorToString_AllCodes_ReturnNonNull
 *   - OtaErrorToString_None_ReturnsSuccess
 *   - FetchSignature_NativeStub_ReturnsZero
 *   - DownloadAndFlash_NativeStub_ReturnsError
 */

#include <gtest/gtest.h>
#include "OTADownloadEngine.hpp"
#include "OTAError.hpp"
#include <HTTPClient.h>
#include <esp_app_format.h>
#include <esp_app_desc.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_task_wdt.h>
#include <Preferences.h>
#include <cstring>
#include <vector>

// =============================================================================
// Mock verifier — lightweight IOTAVerifier for injection testing
// =============================================================================

/**
 * @brief Minimal IOTAVerifier mock for testing setVerifier() without crypto.
 *
 * All methods are safe no-ops. begin() always returns false (matching the
 * native stub behavior of MbedTLSSignatureVerifier).
 */
class MockVerifier : public IOTAVerifier {
public:
    bool begin(const char* publicKeyPem) override {
        (void)publicKeyPem;
        return false; // No real crypto in native tests
    }

    void update(const uint8_t* data, size_t length) override {
        (void)data;
        (void)length;
    }

    bool verify(const uint8_t* signature, size_t signatureLength) override {
        (void)signature;
        (void)signatureLength;
        return false;
    }
};

// =============================================================================
// Test fixture
// =============================================================================

/**
 * @brief GoogleTest fixture providing a fresh OTADownloadEngine per test.
 */
class OtaDownloadEngineTest : public ::testing::Test {
protected:
    OTADownloadEngine engine;

    void SetUp() override {
        HTTPClient::resetMocks();
        mockTaskWdtState().reset();
        setMockMillis(0);
        Preferences::resetMockStorage();
        _mockPartitionState() = MockPartitionState{};
        _mockOtaOpsState() = MockOtaOpsState{};
        _mockImageFormatState() = MockImageFormatState{};
    }

    void TearDown() override {
        HTTPClient::resetMocks();
        mockTaskWdtState().reset();
        setMockMillis(0);
        Preferences::resetMockStorage();
        _mockPartitionState() = MockPartitionState{};
        _mockOtaOpsState() = MockOtaOpsState{};
        _mockImageFormatState() = MockImageFormatState{};
    }
};

// =============================================================================
// Tests
// =============================================================================

/**
 * @brief A freshly constructed engine should report no error.
 */
TEST_F(OtaDownloadEngineTest, DefaultState_NoVerifier_NullptrByDefault) {
    EXPECT_EQ(engine.getLastError(), OTAError::None);
}

/**
 * @brief Setting a mock verifier should not crash or throw.
 */
TEST_F(OtaDownloadEngineTest, SetVerifier_StoresPointer) {
    MockVerifier mock;
    // Must not crash — the engine stores the pointer internally
    engine.setVerifier(&mock);
    // Also test setting nullptr (disable verification)
    engine.setVerifier(nullptr);
}

/**
 * @brief Setting a progress callback should not crash or throw.
 */
TEST_F(OtaDownloadEngineTest, SetProgressCallback_StoresCallback) {
    bool called = false;
    engine.setProgressCallback([](void* ctx, size_t written, size_t total) {
        (void)written;
        (void)total;
        *static_cast<bool*>(ctx) = true;
    }, &called);
    // Callback is stored but not invoked until downloadAndFlash runs
    EXPECT_FALSE(called);
}

/**
 * @brief Setting the HTTP timeout should not crash or throw.
 */
TEST_F(OtaDownloadEngineTest, SetHttpTimeout_StoresValue) {
    // Must not crash with any reasonable value
    engine.setHttpTimeout(5000);
    engine.setHttpTimeout(0);
    engine.setHttpTimeout(30000);
}

/**
 * @brief Every OTAError enum value must map to a non-null, non-empty string.
 */
TEST_F(OtaDownloadEngineTest, OtaErrorToString_AllCodes_ReturnNonNull) {
    // Iterate all known OTAError values via their underlying int8_t range
    const OTAError allErrors[] = {
        OTAError::None,
        OTAError::HttpConnectionFailed,
        OTAError::HttpWrongResponseCode,
        OTAError::HttpFileNotFound,
        OTAError::HttpForbidden,
        OTAError::ServerNoContentLength,
        OTAError::TooManyRedirects,
        OTAError::InsufficientSpace,
        OTAError::NoOtaPartition,
        OTAError::BinaryHeaderInvalid,
        OTAError::SignatureFetchFailed,
        OTAError::SignatureVerifyFailed,
        OTAError::UpdateBeginFailed,
        OTAError::UpdateWriteFailed,
        OTAError::UpdateEndFailed,
        OTAError::StreamReadTimeout,
        OTAError::BinaryVersionMismatch,
        OTAError::SizeMismatch,
        OTAError::Sha256Mismatch,
    };

    for (OTAError err : allErrors) {
        const char* str = otaErrorToString(err);
        EXPECT_NE(str, nullptr) << "otaErrorToString returned nullptr for code "
                                << static_cast<int>(err);
        EXPECT_GT(strlen(str), 0u) << "otaErrorToString returned empty string for code "
                                   << static_cast<int>(err);
    }
}

/**
 * @brief OTAError::None should map to a string containing "success" or "no error".
 */
TEST_F(OtaDownloadEngineTest, OtaErrorToString_None_ReturnsSuccess) {
    const char* str = otaErrorToString(OTAError::None);
    ASSERT_NE(str, nullptr);

    // Convert to lowercase std::string for case-insensitive check
    std::string lower(str);
    for (char& c : lower) c = static_cast<char>(tolower(c));

    bool containsSuccess = lower.find("success") != std::string::npos;
    bool containsNone    = lower.find("no error") != std::string::npos;
    EXPECT_TRUE(containsSuccess || containsNone)
        << "Expected 'success' or 'no error' in: " << str;
}

/**
 * @brief The native stub of fetchSignature() must return 0.
 */
TEST_F(OtaDownloadEngineTest, FetchSignature_NativeStub_ReturnsZero) {
    WiFiClient stubClient;
    uint8_t sigBuf[256] = {};
    std::string url("https://example.com/firmware.bin.sig");
    std::string token("");

    size_t result = engine.fetchSignature(stubClient, url, token, sigBuf, sizeof(sigBuf));
    EXPECT_EQ(result, 0u);
}

/**
 * @brief The native stub of downloadAndFlash() must return a non-None error.
 */
TEST_F(OtaDownloadEngineTest, DownloadAndFlash_NativeStub_ReturnsError) {
    WiFiClient stubClient;
    uint8_t sigBuf[256] = {};
    std::string url("https://example.com/firmware.bin");
    std::string token("");

    OTAError result = engine.downloadAndFlash(stubClient, url, token, sigBuf, sizeof(sigBuf));
    EXPECT_NE(result, OTAError::None);
}

/**
 * @brief Default user agent should be "ESP32-http-Update".
 */
TEST_F(OtaDownloadEngineTest, SetDeviceIdentity_DefaultUserAgent) {
    EXPECT_STREQ(engine.getUserAgent(), "ESP32-http-Update");
}

/**
 * @brief Setting device identity populates formatted User-Agent.
 */
TEST_F(OtaDownloadEngineTest, SetDeviceIdentity_FormattedUserAgent) {
    engine.setDeviceIdentity("weather-station", "0.1.0-dev.5");
    EXPECT_STREQ(engine.getUserAgent(), "weather-station/0.1.0-dev.5 (ESP32-http-Update)");

    // Null or empty resets to default
    engine.setDeviceIdentity(nullptr, nullptr);
    EXPECT_STREQ(engine.getUserAgent(), "ESP32-http-Update");
}

TEST_F(OtaDownloadEngineTest, SetExpectedSizeAndSha256_SafeInputs) {
    engine.setExpectedSize(0);
    engine.setExpectedSize(1048576u);
    engine.setExpectedSha256("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    engine.setExpectedSha256("");
    engine.setExpectedSha256(nullptr);
    SUCCEED();
}

TEST_F(OtaDownloadEngineTest, IsTimeoutElapsed_HandlesUint32Rollover) {
    // Non-rollover boundary checks
    EXPECT_FALSE(OTADownloadEngine::isTimeoutElapsed(1000u, 1499u, 500u));
    EXPECT_TRUE(OTADownloadEngine::isTimeoutElapsed(1000u, 1500u, 500u));
    EXPECT_TRUE(OTADownloadEngine::isTimeoutElapsed(1000u, 2000u, 500u));

    // Rollover across UINT32_MAX: 0xFFFFFF00 -> 0x00000100 = 512 ms elapsed
    EXPECT_FALSE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 8000u));
    EXPECT_TRUE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 256u));
    EXPECT_TRUE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 512u));
    EXPECT_FALSE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 513u));
}

TEST_F(OtaDownloadEngineTest, ValidateAppDescVersion_FailClosedAndVersionChecks) {
    constexpr size_t kAppDescOffset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    constexpr size_t kMinBytes = kAppDescOffset + sizeof(esp_app_desc_t);
    static_assert(kMinBytes == 288, "Expected 288-byte header");

    // 1. Short buffer (< 288 B) with expectedVersion -> fail closed (NOT skipped)
    std::vector<uint8_t> shortBuf(128, 0x00);
    shortBuf[0] = 0xE9;
    OTAError err = OTAError::None;
    EXPECT_FALSE(OTADownloadEngine::validateAppDescVersion(shortBuf.data(), shortBuf.size(), "0.1.0", err));
    EXPECT_EQ(err, OTAError::BinaryHeaderInvalid);

    // 2. Invalid binary magic byte (0x00 instead of 0xE9)
    std::vector<uint8_t> badMagic(kMinBytes, 0x00);
    err = OTAError::None;
    EXPECT_FALSE(OTADownloadEngine::validateAppDescVersion(badMagic.data(), badMagic.size(), "0.1.0", err));
    EXPECT_EQ(err, OTAError::BinaryHeaderInvalid);

    // 3. Valid 0xE9, invalid ESP_APP_DESC_MAGIC_WORD -> fail closed
    std::vector<uint8_t> badDescMagic(kMinBytes, 0x00);
    badDescMagic[0] = 0xE9;
    esp_app_desc_t desc{};
    desc.magic_word = 0x12345678u;
    std::strncpy(desc.version, "0.1.0", sizeof(desc.version) - 1);
    std::memcpy(badDescMagic.data() + kAppDescOffset, &desc, sizeof(desc));
    err = OTAError::None;
    EXPECT_FALSE(OTADownloadEngine::validateAppDescVersion(badDescMagic.data(), badDescMagic.size(), "0.1.0", err));
    EXPECT_EQ(err, OTAError::BinaryHeaderInvalid);

    // 4. Valid 0xE9 + valid magic_word + matching version (with & without 'v')
    std::vector<uint8_t> validBuf(kMinBytes, 0x00);
    validBuf[0] = 0xE9;
    desc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    std::memset(desc.version, 0, sizeof(desc.version));
    std::strncpy(desc.version, "0.1.0", sizeof(desc.version) - 1);
    std::memcpy(validBuf.data() + kAppDescOffset, &desc, sizeof(desc));

    EXPECT_TRUE(OTADownloadEngine::validateAppDescVersion(validBuf.data(), validBuf.size(), "0.1.0", err));
    EXPECT_EQ(err, OTAError::None);
    EXPECT_TRUE(OTADownloadEngine::validateAppDescVersion(validBuf.data(), validBuf.size(), "v0.1.0", err));
    EXPECT_EQ(err, OTAError::None);

    // 5. Mismatched version -> BinaryVersionMismatch
    err = OTAError::None;
    EXPECT_FALSE(OTADownloadEngine::validateAppDescVersion(validBuf.data(), validBuf.size(), "v0.2.0", err));
    EXPECT_EQ(err, OTAError::BinaryVersionMismatch);
}

TEST_F(OtaDownloadEngineTest, CompareSha256Hex_CaseInsensitiveAndMalformedGuards) {
    uint8_t digest[32];
    for (uint8_t i = 0; i < 32; ++i) {
        digest[i] = static_cast<uint8_t>(i * 7u + 0x10u);
    }
    const char* lowerHex = "10171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2e9";
    const char* upperHex = "10171E252C333A41484F565D646B727980878E959CA3AAB1B8BFC6CDD4DBE2E9";
    const char* wrongHex = "10171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2ea";

    EXPECT_TRUE(OTADownloadEngine::compareSha256Hex(digest, lowerHex));
    EXPECT_TRUE(OTADownloadEngine::compareSha256Hex(digest, upperHex));
    EXPECT_FALSE(OTADownloadEngine::compareSha256Hex(digest, wrongHex));
    EXPECT_FALSE(OTADownloadEngine::compareSha256Hex(digest, "1017"));
    EXPECT_FALSE(OTADownloadEngine::compareSha256Hex(digest, ""));
    EXPECT_FALSE(OTADownloadEngine::compareSha256Hex(digest, nullptr));
    EXPECT_FALSE(OTADownloadEngine::compareSha256Hex(nullptr, lowerHex));
}

namespace {

std::string buildValidTestFirmwareImage(size_t totalSize, const char* version = "1.2.3") {
    constexpr size_t kAppDescOffset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    std::string img(totalSize, '\xAB');
    if (totalSize > 0) {
        img[0] = static_cast<char>(0xE9);
    }
    if (totalSize >= kAppDescOffset + sizeof(esp_app_desc_t)) {
        esp_app_desc_t desc{};
        desc.magic_word = ESP_APP_DESC_MAGIC_WORD;
        std::strncpy(desc.version, version, sizeof(desc.version) - 1);
        std::memcpy(&img[kAppDescOffset], &desc, sizeof(desc));
    }
    return img;
}

class TrackingVerifier : public IOTAVerifier {
public:
    bool begin(const char* /*publicKeyPem*/) override { return true; }
    void update(const uint8_t* data, size_t length) override {
        (void)data;
        totalUpdated += length;
    }
    bool verify(const uint8_t* /*signature*/, size_t /*signatureLength*/) override {
        verifyCalled = true;
        wdtSubscribedDuringVerify = mockTaskWdtState().subscribed;
        wdtDeleteCountDuringVerify = mockTaskWdtState().deleteCount;
        return verifyResult;
    }

    size_t totalUpdated = 0;
    bool verifyCalled = false;
    bool verifyResult = true;
    bool wdtSubscribedDuringVerify = true;
    int wdtDeleteCountDuringVerify = 0;
};

struct TwdtObservation {
    bool wdtSubscribedOnRedirect = true;
    int wdtAddCountOnRedirect = -1;
    bool wdtSubscribedOnCdn = true;
    int wdtAddCountOnCdn = -1;
    std::string payload;
    int progressCalls = 0;
    bool allProgressCallbacksUnderTwdt = true;
};

} // namespace

TEST_F(OtaDownloadEngineTest, DownloadAndFlash_TwdtScopedStrictlyToStreamingLoop) {
    TwdtObservation obs;
    obs.payload = buildValidTestFirmwareImage(2048, "1.2.3");

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* state = static_cast<TwdtObservation*>(ctx);
        if (url == "https://github.com/org/repo/releases/download/v1.2.3/fw.bin") {
            state->wdtSubscribedOnRedirect = mockTaskWdtState().subscribed;
            state->wdtAddCountOnRedirect = mockTaskWdtState().addCount;
            return {HTTP_CODE_FOUND, "", "https://cdn.example.com/fw.bin", -1, true};
        }
        state->wdtSubscribedOnCdn = mockTaskWdtState().subscribed;
        state->wdtAddCountOnCdn = mockTaskWdtState().addCount;
        return {HTTP_CODE_OK, state->payload, "", static_cast<int>(state->payload.size()), true};
    }, &obs);

    TrackingVerifier verifier;
    engine.setVerifier(&verifier);
    engine.setExpectedVersion("v1.2.3");
    engine.setProgressCallback([](void* ctx, size_t /*written*/, size_t /*total*/) {
        auto* state = static_cast<TwdtObservation*>(ctx);
        ++state->progressCalls;
        if (!mockTaskWdtState().subscribed) {
            state->allProgressCallbacksUnderTwdt = false;
        }
    }, &obs);

    WiFiClient client;
    uint8_t sig[256] = {};
    std::memset(sig, 0x42, sizeof(sig));
    OTAError err = engine.downloadAndFlash(
        client,
        "https://github.com/org/repo/releases/download/v1.2.3/fw.bin",
        "",
        sig,
        sizeof(sig));

    EXPECT_EQ(err, OTAError::None);
    // Pre-stream TLS/redirect phase must NOT be subscribed to TWDT
    EXPECT_FALSE(obs.wdtSubscribedOnRedirect);
    EXPECT_EQ(obs.wdtAddCountOnRedirect, 0);
    EXPECT_FALSE(obs.wdtSubscribedOnCdn);
    EXPECT_EQ(obs.wdtAddCountOnCdn, 0);

    // Streaming progress callbacks must execute while subscribed to TWDT
    EXPECT_GE(obs.progressCalls, 2);
    EXPECT_TRUE(obs.allProgressCallbacksUnderTwdt);

    // Post-stream RSA signature verification must execute AFTER TWDT unsubscribe
    EXPECT_TRUE(verifier.verifyCalled);
    EXPECT_EQ(verifier.totalUpdated, obs.payload.size());
    EXPECT_FALSE(verifier.wdtSubscribedDuringVerify);
    EXPECT_EQ(verifier.wdtDeleteCountDuringVerify, 1);

    // Final TWDT state cleanly unsubscribed and fed only while subscribed
    const auto& wdt = mockTaskWdtState();
    EXPECT_FALSE(wdt.subscribed);
    EXPECT_EQ(wdt.addCount, 1);
    EXPECT_EQ(wdt.deleteCount, 1);
    EXPECT_GE(wdt.resetCount, 2);
    EXPECT_FALSE(wdt.resetWhileUnsubscribed);
}

TEST_F(OtaDownloadEngineTest, DownloadAndFlash_PreStreamFailureNeverSubscribesTwdt) {
    // 1. HTTP 404 during pre-stream request
    HTTPClient::enqueueMockResponse(
        "https://example.com/missing.bin",
        {HTTP_CODE_NOT_FOUND, "", "", 0, true});

    WiFiClient client;
    uint8_t sig[256] = {};
    OTAError err404 = engine.downloadAndFlash(client, "https://example.com/missing.bin", "", sig, sizeof(sig));
    EXPECT_EQ(err404, OTAError::HttpFileNotFound);
    EXPECT_FALSE(mockTaskWdtState().subscribed);
    EXPECT_EQ(mockTaskWdtState().addCount, 0);
    EXPECT_EQ(mockTaskWdtState().deleteCount, 0);

    // 2. Bad magic byte during pre-stream header validation
    mockTaskWdtState().reset();
    std::string badImg(512, '\x00');
    HTTPClient::enqueueMockResponse(
        "https://example.com/bad.bin",
        {HTTP_CODE_OK, badImg, "", static_cast<int>(badImg.size()), true});

    OTAError errMagic = engine.downloadAndFlash(client, "https://example.com/bad.bin", "", sig, sizeof(sig));
    EXPECT_EQ(errMagic, OTAError::BinaryHeaderInvalid);
    EXPECT_FALSE(mockTaskWdtState().subscribed);
    EXPECT_EQ(mockTaskWdtState().addCount, 0);
    EXPECT_EQ(mockTaskWdtState().deleteCount, 0);
}

TEST_F(OtaDownloadEngineTest, DownloadAndFlash_MidStreamFailureUnsubscribesTwdtViaRaii) {
    // Header reports 4096 bytes, body truncates at 512 bytes -> StreamReadTimeout mid-stream
    std::string partialImg = buildValidTestFirmwareImage(512, "1.2.3");
    HTTPClient::enqueueMockResponse(
        "https://example.com/truncated.bin",
        {HTTP_CODE_OK, partialImg, "", 4096, true});

    WiFiClient client;
    uint8_t sig[256] = {};
    OTAError err = engine.downloadAndFlash(client, "https://example.com/truncated.bin", "", sig, sizeof(sig));

    EXPECT_EQ(err, OTAError::StreamReadTimeout);
    const auto& wdt = mockTaskWdtState();
    EXPECT_FALSE(wdt.subscribed);
    EXPECT_EQ(wdt.addCount, 1);
    EXPECT_EQ(wdt.deleteCount, 1);
    EXPECT_FALSE(wdt.resetWhileUnsubscribed);
}

TEST_F(OtaDownloadEngineTest, DownloadAndFlash_AbortScrubsInactiveSlotFirstSector) {
    // 1. StreamReadTimeout abort scrubs first 4 KB sector of inactive OTA slot
    _mockOtaOpsState().updatePartition.address = 0x190000u;
    _mockOtaOpsState().updatePartition.size = 0x180000u;

    std::string partialImg = buildValidTestFirmwareImage(512, "1.2.3");
    HTTPClient::enqueueMockResponse(
        "https://example.com/truncated_scrub.bin",
        {HTTP_CODE_OK, partialImg, "", 4096, true});

    WiFiClient client;
    uint8_t sig[256] = {};
    OTAError err = engine.downloadAndFlash(
        client, "https://example.com/truncated_scrub.bin", "", sig, sizeof(sig));
    EXPECT_EQ(err, OTAError::StreamReadTimeout);
    EXPECT_EQ(_mockPartitionState().eraseCalls, 1);
    EXPECT_EQ(_mockPartitionState().lastErasedPartition, &_mockOtaOpsState().updatePartition);
    EXPECT_EQ(_mockPartitionState().lastEraseOffset, 0u);
    EXPECT_EQ(_mockPartitionState().lastEraseSize, 4096u);

    // 2. SignatureVerifyFailed abort scrubs first 4 KB sector of inactive OTA slot
    _mockPartitionState() = MockPartitionState{};
    TrackingVerifier verifier;
    verifier.verifyResult = false;
    engine.setVerifier(&verifier);
    engine.setExpectedVersion("1.2.3");
    std::string validImg = buildValidTestFirmwareImage(2048, "1.2.3");
    HTTPClient::enqueueMockResponse(
        "https://example.com/badsig_scrub.bin",
        {HTTP_CODE_OK, validImg, "", static_cast<int>(validImg.size()), true});

    std::memset(sig, 0x33, sizeof(sig));
    err = engine.downloadAndFlash(
        client, "https://example.com/badsig_scrub.bin", "", sig, sizeof(sig));
    EXPECT_EQ(err, OTAError::SignatureVerifyFailed);
    EXPECT_EQ(_mockPartitionState().eraseCalls, 1);
    EXPECT_EQ(_mockPartitionState().lastErasedPartition, &_mockOtaOpsState().updatePartition);
    EXPECT_EQ(_mockPartitionState().lastEraseOffset, 0u);
    EXPECT_EQ(_mockPartitionState().lastEraseSize, 4096u);

    // 3. Guard: partition smaller than 4 KB must NOT erase
    _mockPartitionState() = MockPartitionState{};
    _mockOtaOpsState().updatePartition.size = 4095u;
    HTTPClient::enqueueMockResponse(
        "https://example.com/small_part.bin",
        {HTTP_CODE_OK, partialImg, "", 4096, true});
    err = engine.downloadAndFlash(
        client, "https://example.com/small_part.bin", "", sig, sizeof(sig));
    EXPECT_EQ(err, OTAError::StreamReadTimeout);
    EXPECT_EQ(_mockPartitionState().eraseCalls, 0);

    // 4. Guard: null next update partition must NOT erase or crash
    _mockPartitionState() = MockPartitionState{};
    _mockOtaOpsState().updatePartition.size = 0x180000u;
    _mockOtaOpsState().returnNullUpdatePartition = true;
    HTTPClient::enqueueMockResponse(
        "https://example.com/null_part.bin",
        {HTTP_CODE_OK, partialImg, "", 4096, true});
    err = engine.downloadAndFlash(
        client, "https://example.com/null_part.bin", "", sig, sizeof(sig));
    EXPECT_EQ(err, OTAError::StreamReadTimeout);
    EXPECT_EQ(_mockPartitionState().eraseCalls, 0);
}

TEST_F(OtaDownloadEngineTest, SetPreCommitCallback_InvokedOnlyAfterVerificationPasses) {
    struct HookState {
        int calls = 0;
        bool verifierAlreadyCalled = false;
        TrackingVerifier* verifier = nullptr;
    };

    // Compile-time check that the hook is a plain function pointer (no std::function).
    OTAPreCommitCallback typedCb = [](void* ctx) {
        auto* s = static_cast<HookState*>(ctx);
        s->calls++;
        s->verifierAlreadyCalled = (s->verifier != nullptr) && s->verifier->verifyCalled;
    };

    // 1. Successful verified download invokes pre-commit hook once, after verify().
    std::string validImg = buildValidTestFirmwareImage(2048, "1.2.3");
    HTTPClient::enqueueMockResponse(
        "https://example.com/ok.bin",
        {HTTP_CODE_OK, validImg, "", static_cast<int>(validImg.size()), true});

    TrackingVerifier verifier;
    HookState state;
    state.verifier = &verifier;
    engine.setVerifier(&verifier);
    engine.setExpectedVersion("1.2.3");
    engine.setPreCommitCallback(typedCb, &state);

    WiFiClient client;
    uint8_t sig[256] = {};
    std::memset(sig, 0x55, sizeof(sig));
    EXPECT_EQ(engine.downloadAndFlash(client, "https://example.com/ok.bin", "", sig, sizeof(sig)),
              OTAError::None);
    EXPECT_EQ(state.calls, 1);
    EXPECT_TRUE(state.verifierAlreadyCalled);

    // 2. Signature verify failure MUST NOT invoke pre-commit hook.
    state.calls = 0;
    state.verifierAlreadyCalled = false;
    verifier.verifyCalled = false;
    verifier.verifyResult = false;
    HTTPClient::enqueueMockResponse(
        "https://example.com/badsig.bin",
        {HTTP_CODE_OK, validImg, "", static_cast<int>(validImg.size()), true});
    EXPECT_EQ(engine.downloadAndFlash(client, "https://example.com/badsig.bin", "", sig, sizeof(sig)),
              OTAError::SignatureVerifyFailed);
    EXPECT_EQ(state.calls, 0);

    // 3. Clearing callback with nullptr is safe.
    engine.setPreCommitCallback(nullptr, nullptr);
    verifier.verifyResult = true;
    HTTPClient::enqueueMockResponse(
        "https://example.com/nocb.bin",
        {HTTP_CODE_OK, validImg, "", static_cast<int>(validImg.size()), true});
    EXPECT_EQ(engine.downloadAndFlash(client, "https://example.com/nocb.bin", "", sig, sizeof(sig)),
              OTAError::None);
    EXPECT_EQ(state.calls, 0);
}

TEST_F(OtaDownloadEngineTest, NativeOtaAndPreferencesStubs_WorkWithDefaults) {
    // Preferences remove() and clear() + read-only guard
    Preferences prefs;
    ASSERT_TRUE(prefs.begin("ota_rollback", false));
    prefs.putUInt("a", 1u);
    prefs.putUInt("b", 2u);
    EXPECT_TRUE(prefs.remove("a"));
    EXPECT_FALSE(prefs.remove("a"));
    EXPECT_FALSE(prefs.remove(nullptr));
    EXPECT_FALSE(prefs.isKey("a"));
    EXPECT_TRUE(prefs.isKey("b"));
    EXPECT_TRUE(prefs.clear());
    EXPECT_FALSE(prefs.isKey("b"));
    prefs.end();

    ASSERT_TRUE(prefs.begin("ota_rollback", true));
    EXPECT_FALSE(prefs.clear());
    EXPECT_FALSE(prefs.remove("b"));
    prefs.end();

    // esp_partition.h running/update SHA-256, read, erase, and null-running guard
    const esp_partition_t* running = esp_ota_get_running_partition();
    ASSERT_NE(running, nullptr);
    const esp_partition_t* update = esp_ota_get_next_update_partition(running);
    ASSERT_NE(update, nullptr);

    auto& pst = _mockPartitionState();
    std::memset(pst.runningSha256, 0xAA, 32);
    std::memset(pst.updateSha256, 0xBB, 32);
    uint8_t sha[32] = {};
    EXPECT_EQ(esp_partition_get_sha256(running, sha), ESP_OK);
    EXPECT_EQ(sha[0], 0xAA);
    EXPECT_EQ(esp_partition_get_sha256(update, sha), ESP_OK);
    EXPECT_EQ(sha[0], 0xBB);

    uint8_t hdr[4] = {};
    EXPECT_EQ(esp_partition_read(update, 0, hdr, sizeof(hdr)), ESP_OK);
    EXPECT_EQ(hdr[0], ESP_IMAGE_HEADER_MAGIC);
    EXPECT_EQ(hdr[1], 0x00);

    EXPECT_EQ(esp_partition_erase_range(update, 0, 4096), ESP_OK);
    EXPECT_EQ(pst.eraseCalls, 1);
    EXPECT_EQ(pst.lastErasedPartition, update);
    EXPECT_EQ(pst.lastEraseOffset, 0u);
    EXPECT_EQ(pst.lastEraseSize, 4096u);

    // esp_ota_ops.h running vs update partition descriptions
    auto& ost = _mockOtaOpsState();
    std::strncpy(ost.runningPartitionDesc.version, "1.0.0", sizeof(ost.runningPartitionDesc.version) - 1);
    std::strncpy(ost.partitionDesc.version, "0.9.0", sizeof(ost.partitionDesc.version) - 1);
    esp_app_desc_t desc{};
    EXPECT_EQ(esp_ota_get_partition_description(running, &desc), ESP_OK);
    EXPECT_STREQ(desc.version, "1.0.0");
    EXPECT_EQ(esp_ota_get_partition_description(update, &desc), ESP_OK);
    EXPECT_STREQ(desc.version, "0.9.0");

    pst.returnNullRunningPartition = true;
    EXPECT_EQ(esp_ota_get_running_partition(), nullptr);
    pst.returnNullRunningPartition = false;

    // esp_image_format.h verify()
    esp_partition_pos_t pos{0x10000u, 0x100000u};
    esp_image_metadata_t meta{};
    EXPECT_EQ(esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta), ESP_OK);
    EXPECT_EQ(_mockImageFormatState().verifyCalls, 1);
    EXPECT_TRUE(_mockImageFormatState().lastDataWasNonNull);
    EXPECT_EQ(_mockImageFormatState().lastOffset, 0x10000u);
    EXPECT_EQ(_mockImageFormatState().lastSize, 0x100000u);
    EXPECT_EQ(esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, nullptr), -1);
    EXPECT_FALSE(_mockImageFormatState().lastDataWasNonNull);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
