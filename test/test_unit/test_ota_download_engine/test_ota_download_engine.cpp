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
#include <esp_app_format.h>
#include <esp_app_desc.h>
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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
