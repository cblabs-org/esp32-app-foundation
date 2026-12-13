/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_hardware/test_ble_ota/test_ble_ota.cpp
 * Description: Hardware Unity tests for Dedicated OTA Maintenance Boot (#341),
 *              BLE+OTA Normal-boot contracts, PSRAM/DRAM headroom, SPI flash XIP
 *              safety (mbedTLS + LittleFS while NimBLE is active and advertising),
 *              Normal-boot /api/ota/upload 409 gate, OtaBootState one-shot mailbox,
 *              and non-blocking central peer cancellation on pause()/forget().
 */

#include "sdkconfig.h"

// PlatformIO's test runner injects -DUNIT_TEST only for test/ translation units,
// not for modules/. Undefine it on ESP_PLATFORM so EventBus.hpp (and other
// headers embedded by value in Application) match the modules/ ABI (esp_event).
#if defined(ESP_PLATFORM) && defined(UNIT_TEST)
#undef UNIT_TEST
#endif

#include <Arduino.h>
#include <unity.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <esp_app_desc.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

#include "AppFoundation.h"
#include "BLEManager/BLEManager.hpp"
#include "BLEManager/IBLEClientProvider.hpp"
#include "MbedTLSSignatureVerifier.hpp"
#include "OTAManifest.hpp"
#include "OtaBootState.hpp"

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

extern "C" bool bleInUse(void);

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

class HwTestClientProvider : public IBLEClientProvider {
public:
    const char* getProviderId() const override { return "hw_hrm"; }
    const char* getDeviceTypeLabel() const override { return "HW Test HR Sensor"; }

    size_t getTargetServiceUUIDs(uint16_t* out, size_t max) const override {
        if (!out || max < 1) {
            return 0;
        }
        out[0] = 0x180Du;
        return 1;
    }

    size_t getSubscriptions(BLESubscriptionSpec* out, size_t max) const override {
        if (!out || max < 1) {
            return 0;
        }
        out[0].serviceUuid16 = 0x180Du;
        out[0].charUuid16    = 0x2A37u;
        out[0].indicate      = false;
        out[0].required      = false;
        return 1;
    }

    void onConnected(const BLEStoredDevice& /*device*/) override {}
    void onNotification(const BLENotification& /*notification*/) override {}
    void onDisconnected(BLEDisconnectReason /*reason*/) override { ++disconnectCount; }
    void onDevicePaired(const BLEStoredDevice& /*device*/) override { ++pairedCount; }
    void onDeviceForgotten() override { ++forgottenCount; }

    uint32_t disconnectCount = 0;
    uint32_t pairedCount     = 0;
    uint32_t forgottenCount  = 0;
};

static Application app;
static BLEManager bleManager;
static HwTestClientProvider hwTestClientProvider;
#ifdef WITH_OTA
static OTAUpdateManager otaManager;
#endif
static bool g_appBeginOk = false;

#ifdef WITH_OTA
static constexpr size_t kProgressRingSize = 24; // >= 16 for the 16-event progress burst
static ApplicationEvents::OtaProgressPayload g_progressRing[kProgressRingSize]{};
static size_t g_progressHead = 0;

void publishOtaProgress(float progress, const char* status, bool complete, bool success) {
    auto& slot = g_progressRing[g_progressHead];
    g_progressHead = (g_progressHead + 1) % kProgressRingSize;
    slot.progress = progress;
    slot.status   = status;
    slot.complete = complete;
    slot.success  = success;
    app.getEventBus().publish(ApplicationEvents::OTA_PROGRESS, &slot);
}
#endif

void pumpAppTicks(uint32_t ticks, uint32_t delayMs = 20) {
    for (uint32_t i = 0; i < ticks; ++i) {
        app.tick();
        delay(delayMs);
    }
}

bool waitForBleActive(uint32_t maxTicks = 100) {
    for (uint32_t i = 0; i < maxTicks; ++i) {
        app.tick();
        if (bleManager.getState() == BLEManager::State::Active &&
            bleManager.isAdvertising()) {
            return true;
        }
        delay(20);
    }
    return bleManager.getState() == BLEManager::State::Active &&
           bleManager.isAdvertising();
}

void verifyRsaHardwareSuite() {
    // 1. Valid RSA-2048 PKCS#1 v1.5 SHA-256 signature
    {
        MbedTLSSignatureVerifier verifier;
        TEST_ASSERT_TRUE(verifier.begin(kTestPublicKeyPem));
        verifier.update(reinterpret_cast<const uint8_t*>(kTestPayloadStr), kTestPayloadLen);
        TEST_ASSERT_TRUE(verifier.verify(kValidSignature, sizeof(kValidSignature)));
    }

    // 2. Tampered payload must fail closed
    {
        MbedTLSSignatureVerifier verifier;
        TEST_ASSERT_TRUE(verifier.begin(kTestPublicKeyPem));
        uint8_t tampered[kTestPayloadLen];
        memcpy(tampered, kTestPayloadStr, kTestPayloadLen);
        tampered[0] ^= 0x01u;
        verifier.update(tampered, kTestPayloadLen);
        TEST_ASSERT_FALSE(verifier.verify(kValidSignature, sizeof(kValidSignature)));
    }

    // 3. Flipped signature bit must fail closed
    {
        MbedTLSSignatureVerifier verifier;
        TEST_ASSERT_TRUE(verifier.begin(kTestPublicKeyPem));
        verifier.update(reinterpret_cast<const uint8_t*>(kTestPayloadStr), kTestPayloadLen);
        uint8_t badSig[sizeof(kValidSignature)];
        memcpy(badSig, kValidSignature, sizeof(kValidSignature));
        badSig[sizeof(badSig) - 1] ^= 0x01u;
        TEST_ASSERT_FALSE(verifier.verify(badSig, sizeof(badSig)));
    }
}

void exerciseLittleFsRoundTrip(uint32_t cycles) {
    static constexpr const char* kLittleFsTestPath = "/ble_ota_hw_test.bin";
    for (uint32_t cycle = 0; cycle < cycles; ++cycle) {
        char writeBuf[64];
        const int writeLen = snprintf(writeBuf, sizeof(writeBuf),
                                      "ble-ota-littlefs-cycle-%u",
                                      static_cast<unsigned>(cycle));
        TEST_ASSERT_GREATER_THAN_INT(0, writeLen);

        File wf = LittleFS.open(kLittleFsTestPath, FILE_WRITE);
        TEST_ASSERT_TRUE(static_cast<bool>(wf));
        const size_t written = wf.write(reinterpret_cast<const uint8_t*>(writeBuf),
                                        static_cast<size_t>(writeLen));
        wf.flush();
        wf.close();
        TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(writeLen),
                                 static_cast<uint32_t>(written));

        File rf = LittleFS.open(kLittleFsTestPath, FILE_READ);
        TEST_ASSERT_TRUE(static_cast<bool>(rf));
        char readBuf[64] = {};
        const size_t bytesRead = rf.readBytes(readBuf, static_cast<size_t>(writeLen));
        rf.close();
        TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(writeLen),
                                 static_cast<uint32_t>(bytesRead));
        TEST_ASSERT_EQUAL_STRING(writeBuf, readBuf);

        TEST_ASSERT_TRUE(LittleFS.remove(kLittleFsTestPath));
        TEST_ASSERT_FALSE(LittleFS.exists(kLittleFsTestPath));
    }
}

} // namespace

void setUp(void) {
    fflush(stdout);
    Serial.flush();
    delay(50);
}

void tearDown(void) {
}

void test_ble_stack_operational_and_advertising(void) {
    TEST_ASSERT_TRUE(g_appBeginOk);
    TEST_ASSERT_FALSE(app.isOtaMaintenanceBoot());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BootMode::Normal),
                          static_cast<int>(app.getBootMode()));
    TEST_ASSERT_TRUE(bleInUse());
    TEST_ASSERT_FALSE(OtaBootState::latchEarly().isOtaMaintenance());
    TEST_ASSERT_GREATER_THAN_UINT32(0u, static_cast<uint32_t>(LittleFS.totalBytes()));

    // Verify BLE + PSRAM + coexistence Kconfig defaults
    TEST_ASSERT_EQUAL_INT(1, CONFIG_BT_ENABLED);
    TEST_ASSERT_EQUAL_INT(1, CONFIG_BT_NIMBLE_ENABLED);
    TEST_ASSERT_EQUAL_INT(1, CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL);
    TEST_ASSERT_EQUAL_INT(1, CONFIG_ESP_COEX_SW_COEXIST_ENABLE);
    TEST_ASSERT_EQUAL_INT(1, CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP);
    TEST_ASSERT_EQUAL_INT(1, CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC);

    TEST_ASSERT_TRUE(waitForBleActive(100));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());

    const esp_app_desc_t* desc = esp_app_get_description();
    TEST_ASSERT_NOT_NULL(desc);
#ifdef BUILD_VERSION
    Serial.printf("[test_ble_ota] app_desc.version=%s BUILD_VERSION=%s\n",
                  desc->version, BUILD_VERSION);
    TEST_ASSERT_EQUAL_STRING(BUILD_VERSION, desc->version);
#endif

    const size_t dramFree    = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    const size_t dramLargest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    const size_t dramMinFree = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
#ifdef BOARD_HAS_PSRAM
    const size_t psramFree   = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
#else
    const size_t psramFree   = 0;
#endif

    Serial.printf("[test_ble_ota] operational DRAM free=%u largest_block=%u min_free=%u PSRAM free=%u\n",
                  static_cast<unsigned>(dramFree),
                  static_cast<unsigned>(dramLargest),
                  static_cast<unsigned>(dramMinFree),
                  static_cast<unsigned>(psramFree));

    TEST_ASSERT_GREATER_THAN_UINT32(32768u, static_cast<uint32_t>(dramFree));
    TEST_ASSERT_GREATER_THAN_UINT32(16384u, static_cast<uint32_t>(dramLargest));
}

void test_ble_active_ota_crypto_manifest_and_littlefs_safety(void) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());

    verifyRsaHardwareSuite();

    // Heap-allocated OTAManifest v2 parsing while BLE is active and advertising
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

    // 3 LittleFS write/flush/read-back/remove cycles while NimBLE is active
    exerciseLittleFsRoundTrip(3);

    pumpAppTicks(5, 20);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());
}

void test_ble_central_pause_and_forget_nonblocking(void) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());

    // Legacy OTA teardown config keys must be silently ignored
    JsonDocument legacyCfg;
    legacyCfg["enabled"] = true;
    legacyCfg["advertiseInConfiguring"] = true;
    legacyCfg["otaMode"] = "full_teardown";
    legacyCfg["otaTeardownThresholdBytes"] = 0;
    bleManager.applyConfig(legacyCfg.as<JsonObject>());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));

    // Pair an unreachable central peer so ble_worker runs a bounded connect attempt (#340)
    BLEPeerAddress unreachableAddr;
    unreachableAddr.type = BLEPeerAddress::Type::RandomStatic;
    unreachableAddr.bytes[0] = 0x01;
    unreachableAddr.bytes[1] = 0xEE;
    unreachableAddr.bytes[2] = 0xDD;
    unreachableAddr.bytes[3] = 0xCC;
    unreachableAddr.bytes[4] = 0xBB;
    unreachableAddr.bytes[5] = 0xDE;

    TEST_ASSERT_TRUE(bleManager.pair("hw_hrm", unreachableAddr, "UnreachableHRM"));
    BLEStoredDevice stored;
    TEST_ASSERT_TRUE(bleManager.getStoredDevice("hw_hrm", stored));

    // Give ble_worker a brief moment to enter central connect, then verify pause() aborts non-blocking
    pumpAppTicks(5, 20);
    const uint32_t pauseStartMs = static_cast<uint32_t>(millis());
    bleManager.pause("admin");
    const uint32_t pauseElapsedMs = static_cast<uint32_t>(millis()) - pauseStartMs;

    TEST_ASSERT_LESS_THAN_UINT32(1000u, pauseElapsedMs);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Paused),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_FALSE(bleManager.isAdvertising());

    bleManager.resume();
    pumpAppTicks(5, 20);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());

    // Re-queue connect to unreachable peer and verify forget() aborts & clears synchronously
    TEST_ASSERT_TRUE(bleManager.pair("hw_hrm", unreachableAddr, "UnreachableHRM"));
    pumpAppTicks(5, 20);

    const uint32_t forgetStartMs = static_cast<uint32_t>(millis());
    TEST_ASSERT_TRUE(bleManager.forget("hw_hrm"));
    const uint32_t forgetElapsedMs = static_cast<uint32_t>(millis()) - forgetStartMs;

    TEST_ASSERT_LESS_THAN_UINT32(1000u, forgetElapsedMs);
    TEST_ASSERT_FALSE(bleManager.getStoredDevice("hw_hrm", stored));

    pumpAppTicks(10, 20);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());
    TEST_ASSERT_EQUAL_UINT32(0u, bleManager.getDroppedEventsCount());
}

#ifdef WITH_OTA
void test_ota_normal_boot_upload_gate_and_boot_state(void) {
    // Verify OTAUpdateManager contracts in Normal boot
    TEST_ASSERT_TRUE(OTAUpdateManager::isValidChannel("stable"));
    TEST_ASSERT_TRUE(OTAUpdateManager::isValidChannel("rc"));
    TEST_ASSERT_FALSE(OTAUpdateManager::isValidChannel("invalid"));
    TEST_ASSERT_TRUE(otaManager.checkSecurityVersion());
    otaManager.markAppValid();

    static bool s_deferralDummy = false;
    otaManager.setDeferralCheck(
        [](void* ctx) -> bool {
            if (ctx) {
                *static_cast<bool*>(ctx) = true;
            }
            return false;
        },
        &s_deferralDummy);
    otaManager.setDeferralCheck(nullptr, nullptr);
    otaManager.setDefaultAutoCheck(false);
    otaManager.setDefaultCheckOnBoot(false);
    otaManager.applyDefaults();

    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());

    // Verify 16-event OTA_PROGRESS burst via real EventBus drops zero BLE events
    for (uint32_t i = 0; i < 16; ++i) {
        publishOtaProgress(static_cast<float>(i + 1u) / 16.0f, "checking", false, false);
    }
    publishOtaProgress(0.0f, "idle", true, false);
    pumpAppTicks(10, 20);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(BLEManager::State::Active),
                          static_cast<int>(bleManager.getState()));
    TEST_ASSERT_TRUE(bleManager.isAdvertising());
    TEST_ASSERT_EQUAL_UINT32(0u, bleManager.getDroppedEventsCount());

    // Normal boot must reject direct /api/ota/upload without touching flash or OTAState
    uint8_t dummyBin[16] = { 0xE9u, 0x01u, 0x02u, 0x03u };
    TEST_ASSERT_EQUAL_INT(
        ESP_OK,
        otaManager.handleSignedUpload(nullptr, String("firmware.sig"), 0,
                                      const_cast<uint8_t*>(kValidSignature),
                                      sizeof(kValidSignature), true));
    TEST_ASSERT_EQUAL_INT(
        ESP_OK,
        otaManager.handleSignedUpload(nullptr, String("firmware.bin"), 0,
                                      dummyBin, sizeof(dummyBin), true));
    TEST_ASSERT_EQUAL_INT(ESP_OK, otaManager.finaliseSignedUpload(nullptr));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OTAState::Idle),
                          static_cast<int>(otaManager.getState()));
    TEST_ASSERT_NULL(otaManager.getLastOtaError());

    // Verify OtaBootState arm/disarm & OtaBootResult semantics without triggering esp_restart()
    const uint8_t dummySessionToken[16] = {
        0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u, 0x70u, 0x80u,
        0x90u, 0xA0u, 0xB0u, 0xC0u, 0xD0u, 0xE0u, 0xF0u, 0x01u
    };
    TEST_ASSERT_TRUE(OtaBootState::armPullUpdate("rc", "v1.2.3"));
    OtaBootState::clearRequest();
    TEST_ASSERT_TRUE(OtaBootState::armUploadWindow(dummySessionToken, true));
    OtaBootState::clearRequest();

    OtaBootState::writeResult(OtaBootOutcome::Failed, 403, "Signature verification failed");
    OtaBootOutcome outcome = OtaBootOutcome::None;
    int16_t errCode = 0;
    char errMsg[80] = {};
    const bool consumed = OtaBootState::consumeResult(outcome, errCode, errMsg, sizeof(errMsg));
    if (esp_reset_reason() == ESP_RST_SW) {
        TEST_ASSERT_TRUE(consumed);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaBootOutcome::Failed),
                              static_cast<int>(outcome));
        TEST_ASSERT_EQUAL_INT(403, static_cast<int>(errCode));
        TEST_ASSERT_EQUAL_STRING("Signature verification failed", errMsg);
    } else {
        TEST_ASSERT_FALSE(consumed);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaBootOutcome::None),
                              static_cast<int>(outcome));
    }

    // One-shot clear guarantees a second consumeResult() always returns false
    TEST_ASSERT_FALSE(OtaBootState::consumeResult(outcome, errCode, errMsg, sizeof(errMsg)));
    TEST_ASSERT_FALSE(OtaBootState::latchEarly().isOtaMaintenance());
}
#endif

void setup() {
    delay(2000); // Wait for USB CDC / serial monitor settle

    app.setAppName("ESP32 BLE OTA Test");
#ifdef WITH_OTA
    app.registerModule(&otaManager);
#endif
    bleManager.registerClientProvider(&hwTestClientProvider);
    app.registerModule(&bleManager);

    FrameworkConfig config;
    config.otaManifestUrl = "https://example.com/manifest.json";

    g_appBeginOk = app.begin(config);
    if (LittleFS.totalBytes() == 0) {
        LittleFS.begin(true, "/littlefs", 10, "storage");
    }

    bleManager.begin(app);
#ifdef WITH_OTA
    otaManager.begin(app);
#endif

    // Apply BLE config in RAM only (do NOT persist to flash/NVS)
    JsonDocument cfgDoc;
    cfgDoc["enabled"] = true;
    cfgDoc["advertiseInConfiguring"] = true;
    bleManager.applyConfig(cfgDoc.as<JsonObject>());

    UNITY_BEGIN();
    RUN_TEST(test_ble_stack_operational_and_advertising);
    RUN_TEST(test_ble_active_ota_crypto_manifest_and_littlefs_safety);
    RUN_TEST(test_ble_central_pause_and_forget_nonblocking);
#ifdef WITH_OTA
    RUN_TEST(test_ota_normal_boot_upload_gate_and_boot_state);
#endif
    UNITY_END();
}

void loop() {
    delay(10);
}
