/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_hardware/test_ota/test_ota.cpp
 * Description: Hardware Unity tests for stabilized OTA contracts on ESP32:
 *              app descriptor version alignment, OTA A/B partition checks,
 *              OTADownloadEngine validation & rollover helpers, heap-allocated
 *              OTAManifest v2 parsing, hardware mbedTLS RSA-2048/SHA-256
 *              signature verification, DRAM/PSRAM headroom, and conditional
 *              OTAUpdateManager contracts under WITH_OTA.
 */

#include <Arduino.h>
#include <unity.h>

#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#include "MbedTLSSignatureVerifier.hpp"
#include "OTADownloadEngine.hpp"
#include "OTAError.hpp"
#include "OTAManifest.hpp"

#ifdef WITH_OTA
#include "OTAUpdateManager.hpp"
#endif

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

#ifndef BOARD_ID
#define BOARD_ID "esp32s3nano"
#endif

namespace {

// Test-only RSA-2048 PUBLIC key (no private key is stored anywhere in the repo).
constexpr const char kTestPublicKeyPem[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuv4YBFGEphZ/NKdd69KV\n"
    "v09M9mcmsslPOUn6U6+ZKmhEKaVGYHcSP6HuPc3OveYntL47uvcofVh9biIFd9W3\n"
    "+5IR/rDexOgNW2DqyyW3xDhpQXAbWIWQ8ZO8rnf1CVb/n1+phRiv6tvbbTDcRfz7\n"
    "0Mkpbox9JUFL30/cZqJf+KFRTzPJZb/Mz0ACnERHj5+GTY3ALvJXtI+Ea+Wc0y61\n"
    "cKX6L7rSKxL4Db9mkqCWycm0WWRb0PChXAu7y/AYX58/6sDczj0ED445NiFmi07Z\n"
    "5CPYtd3VrMaQ2fHZaQNN9G2xRe4FmHeBLOlGoDYUX/IAQOptpd5FMRz6Urh7qdzr\n"
    "vQIDAQAB\n"
    "-----END PUBLIC KEY-----\n";

constexpr const char kTestPayloadStr[] = "ESP32 App Foundation OTA Hardware Test Payload";
constexpr size_t kTestPayloadLen = sizeof(kTestPayloadStr) - 1;

// Precomputed RSA-2048 PKCS#1 v1.5 SHA-256 signature over kTestPayloadStr.
constexpr uint8_t kValidSignature[256] = {
    0x2C, 0x1B, 0xE1, 0x5F, 0x66, 0xFE, 0x58, 0xA6, 0xAB, 0x1B, 0xAE, 0x64, 0x2C, 0x8B, 0x78, 0x41,
    0x59, 0x6A, 0x50, 0x80, 0x85, 0xD0, 0x99, 0xA8, 0xC9, 0xF0, 0x06, 0xD7, 0xAC, 0xA7, 0x92, 0xBA,
    0xF7, 0x9B, 0xEF, 0x84, 0x2F, 0x92, 0xE0, 0xDE, 0x27, 0xB9, 0x15, 0xA8, 0x57, 0x70, 0x2D, 0x15,
    0xFE, 0x98, 0x20, 0xD4, 0xEC, 0x84, 0xDA, 0x16, 0xAC, 0x7C, 0xA4, 0xE2, 0xA1, 0x53, 0x88, 0x07,
    0xD6, 0x21, 0xBF, 0xA0, 0x62, 0x6D, 0x1C, 0xC4, 0x06, 0xBE, 0x83, 0x5D, 0x6E, 0xAE, 0xE0, 0x05,
    0x85, 0xE0, 0x0A, 0x5E, 0xFD, 0x45, 0xE2, 0xFF, 0xA9, 0x01, 0x21, 0x34, 0x2A, 0xEF, 0xE0, 0x6B,
    0x15, 0x37, 0x0E, 0xA5, 0x26, 0xBD, 0x02, 0x1A, 0x73, 0xCF, 0x49, 0x37, 0x5C, 0xF3, 0x9E, 0x7F,
    0xC4, 0x50, 0xF4, 0xEF, 0x31, 0xCC, 0x22, 0xB3, 0x4A, 0xCB, 0xC0, 0xE9, 0x97, 0x6E, 0xB6, 0x9D,
    0x71, 0x34, 0x6C, 0x0C, 0xFE, 0x03, 0xAB, 0xF6, 0x57, 0x36, 0xF7, 0x9B, 0x52, 0x3C, 0xED, 0xDC,
    0xDE, 0xAC, 0xF2, 0xC6, 0xCF, 0x4B, 0xF9, 0xF3, 0x10, 0x67, 0x9D, 0x5C, 0x6E, 0xE5, 0x58, 0x77,
    0x66, 0xDB, 0xF8, 0x3E, 0x00, 0xD8, 0xD9, 0x3A, 0x2E, 0x99, 0x38, 0xC8, 0x5A, 0xED, 0x89, 0x85,
    0xB7, 0x02, 0xF2, 0xF3, 0x0F, 0x76, 0x23, 0x85, 0xD3, 0xED, 0x72, 0x9D, 0xA5, 0x27, 0x32, 0xC8,
    0x77, 0x5B, 0xED, 0xEA, 0xE2, 0x2D, 0xEE, 0x74, 0xA1, 0xCF, 0x2E, 0x68, 0x5A, 0x4B, 0xBF, 0x58,
    0x3C, 0x02, 0x52, 0x26, 0x15, 0x62, 0x56, 0x40, 0x2E, 0xE6, 0x14, 0x21, 0x90, 0x84, 0x79, 0x4E,
    0x9D, 0x49, 0xFE, 0x31, 0x87, 0x6C, 0xB1, 0x5A, 0xA6, 0x75, 0xE6, 0x00, 0xDD, 0xFD, 0x8D, 0x44,
    0x09, 0xFD, 0x32, 0xB3, 0xF5, 0x86, 0xE6, 0x65, 0x28, 0xB9, 0xB0, 0x59, 0x0F, 0x33, 0x37, 0xFB,
};

} // namespace

void setUp(void) {
    fflush(stdout);
    Serial.flush();
    delay(50);
}

void tearDown(void) {
}

void test_ota_project_ver_matches_build_version(void) {
    const esp_app_desc_t* desc = esp_app_get_description();
    TEST_ASSERT_NOT_NULL(desc);
    TEST_ASSERT_EQUAL_UINT32(ESP_APP_DESC_MAGIC_WORD, desc->magic_word);

#ifdef BUILD_VERSION
    Serial.printf("[test_ota] app_desc.version=%s BUILD_VERSION=%s SECURITY_VERSION=%u\n",
                  desc->version, BUILD_VERSION, static_cast<unsigned>(SECURITY_VERSION));
    TEST_ASSERT_EQUAL_STRING(BUILD_VERSION, desc->version);
#endif

    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1u, static_cast<uint32_t>(SECURITY_VERSION));
}

void test_ota_partitions_available(void) {
    const esp_partition_t* running = esp_ota_get_running_partition();
    const esp_partition_t* next    = esp_ota_get_next_update_partition(nullptr);

    TEST_ASSERT_NOT_NULL(running);
    TEST_ASSERT_NOT_NULL(next);
    TEST_ASSERT_NOT_EQUAL(running, next);
    TEST_ASSERT_NOT_EQUAL(running->address, next->address);
    TEST_ASSERT_EQUAL_INT(ESP_PARTITION_TYPE_APP, running->type);
    TEST_ASSERT_EQUAL_INT(ESP_PARTITION_TYPE_APP, next->type);
    TEST_ASSERT_GREATER_THAN_UINT32(0u, next->size);

    Serial.printf("[test_ota] running=%s (0x%06X) next=%s (0x%06X, size=%u)\n",
                  running->label, static_cast<unsigned>(running->address),
                  next->label, static_cast<unsigned>(next->address),
                  static_cast<unsigned>(next->size));
}

void test_ota_download_engine_contracts(void) {
    OTADownloadEngine engine;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAError::None),
                          static_cast<int>(engine.getLastError()));
    TEST_ASSERT_EQUAL_STRING("ESP32-http-Update", engine.getUserAgent());

#ifdef BUILD_VERSION
    engine.setDeviceIdentity("test-device", BUILD_VERSION);
    char expectedUa[96];
    snprintf(expectedUa, sizeof(expectedUa), "test-device/%s (ESP32-http-Update)", BUILD_VERSION);
    TEST_ASSERT_EQUAL_STRING(expectedUa, engine.getUserAgent());
#else
    engine.setDeviceIdentity("test-device", "1.0.0");
    TEST_ASSERT_EQUAL_STRING("test-device/1.0.0 (ESP32-http-Update)", engine.getUserAgent());
#endif
    engine.setDeviceIdentity(nullptr, nullptr);
    TEST_ASSERT_EQUAL_STRING("ESP32-http-Update", engine.getUserAgent());

    engine.setExpectedSize(912384u);
    engine.setExpectedSha256("10171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2e9");
    engine.setExpectedVersion("v1.0.0");
    engine.setExpectedSize(0u);
    engine.setExpectedSha256(nullptr);
    engine.setExpectedVersion(nullptr);

    // Uint32 rollover contract: 0xFFFFFF00 -> 0x00000100 = 512 ms elapsed
    TEST_ASSERT_TRUE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 512u));
    TEST_ASSERT_FALSE(OTADownloadEngine::isTimeoutElapsed(0xFFFFFF00u, 0x00000100u, 513u));

    // SHA-256 hex comparison (case-insensitive + malformed guards)
    uint8_t digest[32];
    for (uint8_t i = 0; i < 32; ++i) {
        digest[i] = static_cast<uint8_t>(i * 7u + 0x10u);
    }
    const char* lowerHex = "10171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2e9";
    const char* upperHex = "10171E252C333A41484F565D646B727980878E959CA3AAB1B8BFC6CDD4DBE2E9";
    const char* wrongHex = "10171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2ea";

    TEST_ASSERT_TRUE(OTADownloadEngine::compareSha256Hex(digest, lowerHex));
    TEST_ASSERT_TRUE(OTADownloadEngine::compareSha256Hex(digest, upperHex));
    TEST_ASSERT_FALSE(OTADownloadEngine::compareSha256Hex(digest, wrongHex));
    TEST_ASSERT_FALSE(OTADownloadEngine::compareSha256Hex(digest, "1017"));
    TEST_ASSERT_FALSE(OTADownloadEngine::compareSha256Hex(digest, ""));
    TEST_ASSERT_FALSE(OTADownloadEngine::compareSha256Hex(digest, nullptr));
    TEST_ASSERT_FALSE(OTADownloadEngine::compareSha256Hex(nullptr, lowerHex));

    // Pre-flash esp_app_desc_t binary version validation
    constexpr size_t kAppDescOffset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    constexpr size_t kMinHeaderBytes = kAppDescOffset + sizeof(esp_app_desc_t);

    uint8_t shortBuf[128] = {};
    shortBuf[0] = 0xE9;
    OTAError err = OTAError::None;
    TEST_ASSERT_FALSE(OTADownloadEngine::validateAppDescVersion(shortBuf, sizeof(shortBuf), "0.1.0", err));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAError::BinaryHeaderInvalid), static_cast<int>(err));

    uint8_t validBuf[kMinHeaderBytes] = {};
    validBuf[0] = 0xE9;
    esp_app_desc_t synthDesc{};
    synthDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    strncpy(synthDesc.version, "1.2.3", sizeof(synthDesc.version) - 1);
    memcpy(validBuf + kAppDescOffset, &synthDesc, sizeof(synthDesc));

    err = OTAError::None;
    TEST_ASSERT_TRUE(OTADownloadEngine::validateAppDescVersion(validBuf, sizeof(validBuf), "1.2.3", err));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAError::None), static_cast<int>(err));

    TEST_ASSERT_TRUE(OTADownloadEngine::validateAppDescVersion(validBuf, sizeof(validBuf), "v1.2.3", err));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAError::None), static_cast<int>(err));

    err = OTAError::None;
    TEST_ASSERT_FALSE(OTADownloadEngine::validateAppDescVersion(validBuf, sizeof(validBuf), "v2.0.0", err));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAError::BinaryVersionMismatch), static_cast<int>(err));
}

void test_ota_manifest_heap_allocation_and_parse(void) {
    Serial.printf("[test_ota] sizeof(OTAManifest)=%u\n",
                  static_cast<unsigned>(sizeof(OTAManifest)));
    TEST_ASSERT_GREATER_THAN_UINT32(8192u, static_cast<uint32_t>(sizeof(OTAManifest)));

    std::unique_ptr<OTAManifest> manifest(new (std::nothrow) OTAManifest{});
    TEST_ASSERT_NOT_NULL(manifest.get());

    static constexpr const char* kManifestJson =
        "{"
        "\"manifestVersion\":1,"
        "\"manifestUrl\":\"https://example.com/manifest.json\","
        "\"channels\":{"
            "\"stable\":{"
                "\"version\":\"v1.0.0\","
                "\"securityVersion\":1,"
                "\"assets\":[{"
                    "\"board\":\"" BOARD_ID "\","
                    "\"firmwareUrl\":\"https://example.com/v1.0.0/firmware.bin\","
                    "\"signatureUrl\":\"https://example.com/v1.0.0/firmware.bin.sig\","
                    "\"size\":843776,"
                    "\"sha256\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\""
                "}]"
            "},"
            "\"rc\":{"
                "\"version\":\"v1.2.0-rc.1\","
                "\"securityVersion\":2,"
                "\"assets\":[{"
                    "\"board\":\"" BOARD_ID "\","
                    "\"firmwareUrl\":\"https://example.com/v1.2.0-rc.1/firmware.bin\","
                    "\"signatureUrl\":\"https://example.com/v1.2.0-rc.1/firmware.bin.sig\","
                    "\"size\":912384,"
                    "\"sha256\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\""
                "}]"
            "}"
        "}"
        "}";

    TEST_ASSERT_TRUE(parseManifest(kManifestJson, strlen(kManifestJson), *manifest));
    TEST_ASSERT_EQUAL_UINT8(1u, manifest->manifestVersion);
    TEST_ASSERT_EQUAL_UINT8(2u, manifest->channelCount);

    const OTAChannel* stableCh = findChannel(*manifest, "stable");
    TEST_ASSERT_NOT_NULL(stableCh);
    TEST_ASSERT_EQUAL_UINT32(1u, stableCh->securityVersion);

    const OTAChannel* rcCh = findChannel(*manifest, "rc");
    TEST_ASSERT_NOT_NULL(rcCh);
    TEST_ASSERT_EQUAL_STRING("v1.2.0-rc.1", rcCh->version);
    TEST_ASSERT_EQUAL_UINT32(2u, rcCh->securityVersion);

    const OTAAsset* asset = findAssetForBoard(*rcCh, BOARD_ID);
    TEST_ASSERT_NOT_NULL(asset);
    TEST_ASSERT_EQUAL_UINT32(912384u, asset->size);
    TEST_ASSERT_EQUAL_STRING(
        "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
        asset->sha256);

    TEST_ASSERT_NULL(findAssetForBoard(*rcCh, "unknown-board"));
}

void test_ota_mbedtls_verifier_hardware(void) {
    // 1. Fail closed on null or malformed PEM inputs
    {
        MbedTLSSignatureVerifier failVerifier;
        TEST_ASSERT_FALSE(failVerifier.begin(nullptr));
        TEST_ASSERT_FALSE(failVerifier.begin("not-a-pem"));
        TEST_ASSERT_FALSE(failVerifier.verify(kValidSignature, sizeof(kValidSignature)));
    }

    // 2. Real hardware SHA-256 + RSA-2048 PKCS#1 v1.5 verification
    {
        MbedTLSSignatureVerifier okVerifier;
        TEST_ASSERT_TRUE(okVerifier.begin(kTestPublicKeyPem));
        okVerifier.update(reinterpret_cast<const uint8_t*>(kTestPayloadStr), kTestPayloadLen);
        TEST_ASSERT_TRUE(okVerifier.verify(kValidSignature, sizeof(kValidSignature)));
    }

    // 3. Tampered payload must fail closed
    {
        MbedTLSSignatureVerifier tamperedPayloadVerifier;
        TEST_ASSERT_TRUE(tamperedPayloadVerifier.begin(kTestPublicKeyPem));
        uint8_t tamperedPayload[kTestPayloadLen];
        memcpy(tamperedPayload, kTestPayloadStr, kTestPayloadLen);
        tamperedPayload[0] ^= 0x01u;
        tamperedPayloadVerifier.update(tamperedPayload, kTestPayloadLen);
        TEST_ASSERT_FALSE(tamperedPayloadVerifier.verify(kValidSignature, sizeof(kValidSignature)));
    }

    // 4. Flipped signature bit must fail closed
    {
        MbedTLSSignatureVerifier tamperedSigVerifier;
        TEST_ASSERT_TRUE(tamperedSigVerifier.begin(kTestPublicKeyPem));
        tamperedSigVerifier.update(reinterpret_cast<const uint8_t*>(kTestPayloadStr), kTestPayloadLen);
        uint8_t badSig[sizeof(kValidSignature)];
        memcpy(badSig, kValidSignature, sizeof(kValidSignature));
        badSig[sizeof(badSig) - 1] ^= 0x01u;
        TEST_ASSERT_FALSE(tamperedSigVerifier.verify(badSig, sizeof(badSig)));
    }
}

void test_ota_dram_and_psram_headroom(void) {
    const size_t freeInternal    = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const size_t largestInternal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);

    Serial.printf("[test_ota] DRAM free=%u largest_block=%u\n",
                  static_cast<unsigned>(freeInternal),
                  static_cast<unsigned>(largestInternal));

    TEST_ASSERT_GREATER_THAN_UINT32(32768u, static_cast<uint32_t>(freeInternal));
    TEST_ASSERT_GREATER_THAN_UINT32(16384u, static_cast<uint32_t>(largestInternal));

#ifdef BOARD_HAS_PSRAM
    const size_t freePsram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    Serial.printf("[test_ota] PSRAM free=%u\n", static_cast<unsigned>(freePsram));
    TEST_ASSERT_GREATER_THAN_UINT32(0u, static_cast<uint32_t>(freePsram));
#endif
}

#ifdef WITH_OTA
void test_ota_update_manager_contracts(void) {
    TEST_ASSERT_TRUE(OTAUpdateManager::isValidChannel("rc"));
    TEST_ASSERT_FALSE(OTAUpdateManager::isValidChannel("invalid"));

    OTAUpdateManager mgr;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAState::Idle), static_cast<int>(mgr.getState()));
    TEST_ASSERT_TRUE(mgr.checkSecurityVersion());
    mgr.applyDefaults();
}
#endif

void setup() {
    delay(2000); // Wait for USB CDC / serial monitor
    UNITY_BEGIN();
    RUN_TEST(test_ota_project_ver_matches_build_version);
    RUN_TEST(test_ota_partitions_available);
    RUN_TEST(test_ota_download_engine_contracts);
    RUN_TEST(test_ota_manifest_heap_allocation_and_parse);
    RUN_TEST(test_ota_mbedtls_verifier_hardware);
    RUN_TEST(test_ota_dram_and_psram_headroom);
#ifdef WITH_OTA
    RUN_TEST(test_ota_update_manager_contracts);
#endif
    UNITY_END();
}

void loop() {
}
