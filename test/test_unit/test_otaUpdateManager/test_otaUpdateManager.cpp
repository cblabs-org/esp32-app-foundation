/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * Module: test/test_unit/test_otaUpdateManager/test_otaUpdateManager.cpp
 * Description: Native unit tests for the OTAUpdateManager OTA orchestrator.
 *              Tests the new state machine, guard logic, and legacy API on
 *              the native (non-FreeRTOS) platform.
 */

#include <gtest/gtest.h>

#ifdef WITH_OTA

// Include the real Application header (Application now owns OTAUpdateManager)
#include "Application.hpp"

#include "OTAUpdateManager.hpp"
#include "OtaBootState.hpp"
#include "MCPToolRegistry.hpp"
#include "interfaces/IPreconditionRegistry.hpp"
#include "../test_helpers/MockTabRegistry.hpp"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <mbedtls/pk.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "WebServer.hpp"

class OtaUpdateManagerTest : public ::testing::Test {
protected:
    OTAUpdateManager manager;

    void SetUp() override {
        Preferences::resetMockStorage();
        Update.resetMockState();
        _mockMbedtlsPkVerifyResult() = 0;
        _mockOtaOpsState() = MockOtaOpsState{};
        _mockPartitionState() = MockPartitionState{};
        _mockImageFormatState() = MockImageFormatState{};
        HTTPClient::resetMocks();
        setMockMillis(0);
        stub_set_reset_reason(ESP_RST_POWERON);
        stub_reset_esp_restart_count();
        OtaBootState::resetForTesting();
        std::remove("test/tmp/mod/ota.json");
        std::remove("test/tmp/config_manifest.json");
    }

    void TearDown() override {
        Preferences::resetMockStorage();
        Update.resetMockState();
        _mockMbedtlsPkVerifyResult() = 0;
        _mockOtaOpsState() = MockOtaOpsState{};
        _mockPartitionState() = MockPartitionState{};
        _mockImageFormatState() = MockImageFormatState{};
        HTTPClient::resetMocks();
        setMockMillis(0);
        stub_set_reset_reason(ESP_RST_POWERON);
        stub_reset_esp_restart_count();
        OtaBootState::resetForTesting();
        std::remove("test/tmp/mod/ota.json");
        std::remove("test/tmp/config_manifest.json");
    }
};

// ---------------------------------------------------------------------------
// New Orchestrator API Tests
// ---------------------------------------------------------------------------

/// Verify the initial state is Idle.
TEST_F(OtaUpdateManagerTest, DefaultState_IsIdle) {
    EXPECT_EQ(OTAState::Idle, manager.getState());
}

/// checkForUpdate() must return false if begin() was never called.
TEST_F(OtaUpdateManagerTest, CheckForUpdate_WithoutBegin_ReturnsFalse) {
    EXPECT_FALSE(manager.checkForUpdate());
}

/// performUpdate() without begin() should set state to Error on native.
TEST_F(OtaUpdateManagerTest, PerformUpdate_WithoutBegin_SetsError) {
    manager.performUpdate();
    EXPECT_EQ(OTAState::Error, manager.getState());
}

/// getLastOtaError() should return nullptr initially.
TEST_F(OtaUpdateManagerTest, GetLastOtaError_Default_ReturnsNull) {
    EXPECT_EQ(nullptr, manager.getLastOtaError());
}

/// performUpdate() after begin() transitions state to Checking and notifies
/// the persistent worker task. On native the worker runs synchronously via the
/// xTaskCreateWithCaps stub but exits at ulTaskNotifyTake before running the
/// pipeline — so state stays at Checking (not Error) after performUpdate().
TEST_F(OtaUpdateManagerTest, PerformUpdate_AfterBegin_TransitionsToChecking) {
    Application app;
    manager.begin(app);
    manager.performUpdate();
    EXPECT_EQ(OTAState::Checking, manager.getState());
    EXPECT_EQ(nullptr, manager.getLastOtaError());
}

/// checkForUpdate() after begin() with no repo should return false.
TEST_F(OtaUpdateManagerTest, CheckForUpdate_NoRepo_ReturnsFalse) {
    Application app;
    manager.begin(app);
    EXPECT_FALSE(manager.checkForUpdate());
    // State should return to Idle (not stuck in Checking)
    EXPECT_EQ(OTAState::Idle, manager.getState());
}

// ---------------------------------------------------------------------------
// Legacy API Tests
// ---------------------------------------------------------------------------

// Legacy beginUpdate() tests were removed because the #ifndef native test stubs
// were removed in PR-41, so they now execute the real stubbed update logic.

/// markAppValid() should not crash.
TEST_F(OtaUpdateManagerTest, MarkAppValid_NoCrash) {
    manager.markAppValid();
    SUCCEED();
}

/// rollbackFirmware() should not crash.
TEST_F(OtaUpdateManagerTest, RollbackFirmware_NoCrash) {
    manager.rollbackFirmware();
    SUCCEED();
}

/// registerTabs() should register OTA under System at order 50.
TEST_F(OtaUpdateManagerTest, RegisterTabs_OTAUnderSystem) {
    MockTabRegistry collector;
    manager.registerTabs(collector);
    ASSERT_EQ(collector.entries.size(), 1u);
    EXPECT_EQ(collector.entries[0].name, "OTA");
    EXPECT_EQ(collector.entries[0].parent, "System");
    EXPECT_EQ(collector.entries[0].order, 50);
}

/// writeStream() should return 0 on native.
TEST_F(OtaUpdateManagerTest, WriteStream_OnNative_ReturnsZero) {
    Stream stream;
    EXPECT_EQ(0u, manager.writeStream(stream));
}

/// registerRoutes() should not crash on native.
TEST_F(OtaUpdateManagerTest, RegisterRoutes_NoCrash) {
    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    SUCCEED();
}

/// A locally-constructed OTAUpdateManager instance starts in Idle state.
TEST_F(OtaUpdateManagerTest, LocalInstance_StartsIdle) {
    OTAUpdateManager localManager;
    EXPECT_EQ(OTAState::Idle, localManager.getState());
}

// ---------------------------------------------------------------------------
// updatesEnabled config persistence (WO2b — moved from FrameworkConfig)
// ---------------------------------------------------------------------------

/// resetConfig() must restore the secure-by-design default: updates enabled.
TEST_F(OtaUpdateManagerTest, ResetConfig_UpdatesEnabled_DefaultsTrue) {
    manager.resetConfig();
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    manager.serializeConfig(section);
    ASSERT_TRUE(section["updatesEnabled"].is<bool>());
    EXPECT_TRUE(section["updatesEnabled"].as<bool>());
}

/// applyConfig()/serializeConfig() must round-trip updatesEnabled in both states.
TEST_F(OtaUpdateManagerTest, Config_UpdatesEnabled_RoundTrips) {
    // false → persisted as false
    JsonDocument inDoc;
    inDoc["updatesEnabled"] = false;
    manager.applyConfig(inDoc.as<JsonObject>());

    JsonDocument outDoc;
    JsonObject out = outDoc.to<JsonObject>();
    manager.serializeConfig(out);
    EXPECT_FALSE(out["updatesEnabled"].as<bool>());

    // true → persisted as true
    JsonDocument inDoc2;
    inDoc2["updatesEnabled"] = true;
    manager.applyConfig(inDoc2.as<JsonObject>());

    JsonDocument outDoc2;
    JsonObject out2 = outDoc2.to<JsonObject>();
    manager.serializeConfig(out2);
    EXPECT_TRUE(out2["updatesEnabled"].as<bool>());
}

/// A missing updatesEnabled key must default to true (secure-by-design fallback).
TEST_F(OtaUpdateManagerTest, ApplyConfig_MissingUpdatesEnabled_DefaultsTrue) {
    JsonDocument inDoc;
    inDoc["channel"] = "stable";  // present but updatesEnabled absent
    manager.applyConfig(inDoc.as<JsonObject>());

    JsonDocument outDoc;
    JsonObject out = outDoc.to<JsonObject>();
    manager.serializeConfig(out);
    EXPECT_TRUE(out["updatesEnabled"].as<bool>());
}

// ---------------------------------------------------------------------------
// checkOnBoot config tests
// ---------------------------------------------------------------------------

TEST_F(OtaUpdateManagerTest, ResetConfig_CheckOnBoot_DefaultsTrue) {
    manager.resetConfig();
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    manager.serializeConfig(section);
    ASSERT_TRUE(section["checkOnBoot"].is<bool>());
    EXPECT_TRUE(section["checkOnBoot"].as<bool>());
}

TEST_F(OtaUpdateManagerTest, Config_CheckOnBoot_RoundTrips) {
    JsonDocument inDoc;
    inDoc["checkOnBoot"] = false;
    manager.applyConfig(inDoc.as<JsonObject>());
    JsonDocument outDoc;
    JsonObject out = outDoc.to<JsonObject>();
    manager.serializeConfig(out);
    EXPECT_FALSE(out["checkOnBoot"].as<bool>());
}

TEST_F(OtaUpdateManagerTest, ApplyConfig_MissingCheckOnBoot_DefaultsTrue) {
    JsonDocument inDoc;
    manager.applyConfig(inDoc.as<JsonObject>());
    JsonDocument outDoc;
    JsonObject out = outDoc.to<JsonObject>();
    manager.serializeConfig(out);
    EXPECT_TRUE(out["checkOnBoot"].as<bool>());
}

TEST_F(OtaUpdateManagerTest, Tick_SkipsBootCheck_WhenCheckOnBootFalse) {
    Application app;
    manager.begin(app);
    time_t now = time(nullptr);
    struct tm t{};
    localtime_r(&now, &t);
    JsonDocument inDoc;
    inDoc["checkOnBoot"] = false;
    inDoc["checkHour"] = (t.tm_hour + 1) % 24;
    manager.applyConfig(inDoc.as<JsonObject>());
    manager.tick(0); // Should skip performUpdate()
    EXPECT_EQ(OTAState::Idle, manager.getState());
}

TEST_F(OtaUpdateManagerTest, Tick_PerformsBootCheck_WhenCheckOnBootTrue) {
    Application app;
    manager.begin(app);
    JsonDocument inDoc;
    inDoc["checkOnBoot"] = true;
    manager.applyConfig(inDoc.as<JsonObject>());
    manager.tick(0); // Should trigger performUpdate()
    EXPECT_EQ(OTAState::Checking, manager.getState());
}

TEST_F(OtaUpdateManagerTest, MigrateConfig_V5_AddsCheckOnBoot) {
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    manager.migrateConfig(section, 5);
    EXPECT_TRUE(section["checkOnBoot"].as<bool>());
}

// ---------------------------------------------------------------------------
// PR-332 Tests: Manual upload lifecycle, security, channels, preconditions, API
// ---------------------------------------------------------------------------

namespace {

static constexpr const char* kTestPemKey =
    "-----BEGIN PUBLIC KEY-----\n"
    "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAtestkey\n"
    "-----END PUBLIC KEY-----\n";

class MockOtaHttpRequest : public PsychicRequest {
public:
    MockOtaHttpRequest(const char* uri = "/api/ota",
                       int method = HTTP_POST,
                       const char* body = "",
                       size_t contentLen = 0,
                       const char* contentType = "")
        : _uri(uri), _method(method), _body(body ? body : ""), _contentLen(contentLen),
          _contentType(contentType ? contentType : "") {}

    String uri() override { return String(_uri); }
    int method() override { return _method; }
    const char* bodyCStr() override { return _body.c_str(); }
    std::string body() override { return _body; }
    size_t contentLength() override { return _contentLen > 0 ? _contentLen : _body.size(); }
    String header(const char* name) override {
        if (name != nullptr && std::strcmp(name, "Content-Type") == 0) {
            return String(_contentType);
        }
        return String("");
    }

    void setBody(const std::string& b) { _body = b; }
    void setContentType(const std::string& ct) { _contentType = ct; }

private:
    const char* _uri;
    int _method;
    std::string _body;
    size_t _contentLen;
    std::string _contentType;
};

class MockPreconditionRegistry : public IPreconditionRegistry {
public:
    struct Entry {
        std::string name;
        PreconditionRole role;
        EvalFn evaluate;
        DescribeFn describe;
        void* context;
    };
    std::vector<Entry> entries;

    void add(const char* name,
             PreconditionRole role,
             EvalFn evaluate,
             DescribeFn describe = nullptr,
             void* context = nullptr,
             const Edge* /*edges*/ = nullptr,
             uint8_t /*edgeCount*/ = 0,
             const DampingPolicy* /*damping*/ = nullptr,
             const RetryPolicy* /*retry*/ = nullptr) override {
        entries.push_back({name ? name : "", role, evaluate, describe, context});
    }
};

struct RecordedProgress {
    float progress;
    std::string status;
    bool complete;
    bool success;
};

const PsychicHttpServer::Route* findRoute(const PsychicHttpServer& server, const char* uri, int method) {
    for (const auto& r : server.routes) {
        if (r.uri == uri && r.method == method) {
            return &r;
        }
    }
    return nullptr;
}

void enterMaintenanceUploadWindowForTest() {
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armUploadWindow());
    ASSERT_TRUE(OtaBootState::latchEarly().isOtaMaintenance());
}

void enterMaintenancePullUpdateForTest(const char* channel = "stable",
                                       const char* expectedVersion = "v1.2.0") {
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armPullUpdate(channel, expectedVersion));
    ASSERT_TRUE(OtaBootState::latchEarly().isOtaMaintenance());
}

} // namespace

TEST_F(OtaUpdateManagerTest, ManualUpload_ResetAbortedOnRetry_AndClearsStaleSig) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 131072);

    // 1. First upload fails with invalid magic byte (0x00) at index == 0
    uint8_t sig1[256];
    std::memset(sig1, 0xAA, sizeof(sig1));
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig1, sizeof(sig1), true), ESP_OK);

    uint8_t badBin[16] = {0x00, 0x01, 0x02, 0x03};
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, badBin, sizeof(badBin), true), ESP_OK);
    EXPECT_EQ(manager.getState(), OTAState::Error);

    PsychicResponse resp1;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp1), ESP_FAIL);
    ASSERT_EQ(resp1.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp1.sentResponses[0]), 400);

    // 2. Verify stale signature was cleared on abort/error: uploading valid .bin without .sig must fail 400
    //    before Update.begin() is called.
    Update.resetMockState();
    uint8_t goodBin[16] = {0xE9, 0x01, 0x02, 0x03};
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, goodBin, sizeof(goodBin), true), ESP_OK);
    EXPECT_EQ(Update.beginCalls, 0);
    EXPECT_EQ(Update.writeCalls, 0);
    PsychicResponse respNoSig;
    EXPECT_EQ(manager.finaliseSignedUpload(&respNoSig), ESP_FAIL);
    ASSERT_EQ(respNoSig.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(respNoSig.sentResponses[0]), 400);
    EXPECT_NE(std::get<2>(respNoSig.sentResponses[0]).find("Signature file required"), std::string::npos);

    // 3. Retry with valid .sig + valid 0xE9 .bin succeeds (NOT permanently bricked)
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig1, sizeof(sig1), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, goodBin, sizeof(goodBin), true), ESP_OK);
    PsychicResponse resp2;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp2), ESP_OK);
    ASSERT_EQ(resp2.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp2.sentResponses[0]), 200);
    EXPECT_EQ(manager.getState(), OTAState::Complete);
}

TEST_F(OtaUpdateManagerTest, ManualUpload_RejectsConcurrentPullOtaWith409) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // Put OTAUpdateManager into an active pull-OTA state (Checking)
    manager.performUpdate();
    ASSERT_EQ(manager.getState(), OTAState::Checking);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t sig[256];
    std::memset(sig, 0x55, sizeof(sig));
    uint8_t bin[16] = {0xE9, 0x01, 0x02};

    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_OK);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 409);
    EXPECT_EQ(manager.getState(), OTAState::Checking);
}

TEST_F(OtaUpdateManagerTest, ManualUpload_PublishesLifecycleEventsSnapshotsConfigAndRunsHook) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // Seed Active schema version in ConfigManifest so snapshotActiveToPrevious() is observable
    app.getConfigManager().getManifest().updateActive("ota", 6);
    app.getConfigManager().getManifest().updatePrevious("ota", 0);

    std::vector<RecordedProgress> events;
    app.getEventBus().subscribe(ApplicationEvents::OTA_PROGRESS,
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* list = static_cast<std::vector<RecordedProgress>*>(ctx);
            const auto* ev = static_cast<const OTAProgressEvent*>(payload);
            list->push_back({ev->progress, ev->status ? ev->status : "", ev->complete, ev->success});
        }, &events);

    bool hookCalled = false;
    manager.setPreRebootHook([](void* ctx) {
        *static_cast<bool*>(ctx) = true;
    }, &hookCalled);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 131072);
    uint8_t sig[256];
    std::memset(sig, 0xBB, sizeof(sig));
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);

    // Send 70 KB in two chunks to trigger start + chunk (>=64 KB) + final completion events
    std::vector<uint8_t> chunk1(70000, 0xAA);
    chunk1[0] = 0xE9;
    std::vector<uint8_t> chunk2(1024, 0x55);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, chunk1.data(), chunk1.size(), false), ESP_OK);
    EXPECT_EQ(manager.getState(), OTAState::Downloading);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), chunk1.size(), chunk2.data(), chunk2.size(), true), ESP_OK);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_OK);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 200);

    EXPECT_TRUE(hookCalled);
    EXPECT_EQ(app.getConfigManager().getManifest().getPreviousVersion("ota"), 6);

    ASSERT_GE(events.size(), 3u);
    EXPECT_FALSE(events.front().complete);
    EXPECT_GT(events[1].progress, 0.0f);
    EXPECT_FALSE(events[1].complete);
    EXPECT_TRUE(events.back().complete);
    EXPECT_TRUE(events.back().success);
    EXPECT_FLOAT_EQ(events.back().progress, 1.0f);
}

TEST_F(OtaUpdateManagerTest, SetChannel_AllowlistAcceptsValidAndRejectsInvalid) {
    EXPECT_TRUE(OTAUpdateManager::isValidChannel("stable"));
    EXPECT_TRUE(OTAUpdateManager::isValidChannel("beta"));
    EXPECT_TRUE(OTAUpdateManager::isValidChannel("rc"));
    EXPECT_TRUE(OTAUpdateManager::isValidChannel("dev"));
    EXPECT_FALSE(OTAUpdateManager::isValidChannel("nightly"));
    EXPECT_FALSE(OTAUpdateManager::isValidChannel(""));
    EXPECT_FALSE(OTAUpdateManager::isValidChannel("../evil"));
    EXPECT_FALSE(OTAUpdateManager::isValidChannel(nullptr));

    Application app;
    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(postRoute, nullptr);

    const char* validChannels[] = {"stable", "beta", "rc", "dev"};
    for (const char* ch : validChannels) {
        std::string body = std::string("{\"action\":\"setChannel\",\"channel\":\"") + ch + "\"}";
        MockOtaHttpRequest req("/api/ota", HTTP_POST, body.c_str());
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

        MockOtaHttpRequest statusReq("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse statusRes;
        EXPECT_EQ(postRoute->handler(&statusReq, &statusRes), ESP_OK);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(statusRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["channel"] | "", ch);
    }

    // Channel is currently "dev"; invalid channels must return 400 and leave _channel unchanged
    const char* invalidChannels[] = {"nightly", "", "../evil"};
    for (const char* ch : invalidChannels) {
        std::string body = std::string("{\"action\":\"setChannel\",\"channel\":\"") + ch + "\"}";
        MockOtaHttpRequest req("/api/ota", HTTP_POST, body.c_str());
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);

        MockOtaHttpRequest statusReq("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse statusRes;
        EXPECT_EQ(postRoute->handler(&statusReq, &statusRes), ESP_OK);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(statusRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["channel"] | "", "dev");
    }
}

TEST_F(OtaUpdateManagerTest, SecurityVersion_AntiRollbackFailClosed) {
    // 1. Fresh NVS (stored == 0) -> updates to SECURITY_VERSION and succeeds
    EXPECT_EQ(manager.getStoredSecurityVersion(), 0u);
    EXPECT_TRUE(manager.checkSecurityVersion());
    EXPECT_EQ(manager.getStoredSecurityVersion(), static_cast<uint32_t>(SECURITY_VERSION));

    // 2. Stored == SECURITY_VERSION -> succeeds
    EXPECT_TRUE(manager.checkSecurityVersion());

    // 3. Stored > SECURITY_VERSION -> checkSecurityVersion() returns false (fail closed)
    //    and markAppValid() refuses to bless and triggers rollbackFirmware()
    Preferences prefs;
    ASSERT_TRUE(prefs.begin("ota_security", false));
    prefs.putUInt("sec_ver", static_cast<uint32_t>(SECURITY_VERSION) + 1u);
    prefs.end();

    EXPECT_FALSE(manager.checkSecurityVersion());

    _mockOtaOpsState().partitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    manager.markAppValid();
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
}

TEST_F(OtaUpdateManagerTest, RollbackFirmware_ValidatesBootablePartitionAndInvokesHook) {
    bool hookCalled = false;
    manager.setPreRebootHook([](void* ctx) {
        *static_cast<bool*>(ctx) = true;
    }, &hookCalled);

    // 1. Null update partition -> fails closed
    _mockOtaOpsState().returnNullUpdatePartition = true;
    EXPECT_FALSE(manager.canRollback());
    EXPECT_FALSE(manager.rollbackFirmware());
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
    EXPECT_FALSE(hookCalled);

    // 2. Invalid magic_word -> fails closed
    _mockOtaOpsState().returnNullUpdatePartition = false;
    _mockOtaOpsState().getPartitionDescResult = ESP_OK;
    _mockOtaOpsState().partitionDesc.magic_word = 0xDEADBEEFu;
    EXPECT_FALSE(manager.canRollback());
    EXPECT_FALSE(manager.rollbackFirmware());
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
    EXPECT_FALSE(hookCalled);

    // 3. Valid bootable partition with matching predecessor snapshot -> sets boot partition,
    //    invokes pre-reboot hook, and clears "ota_rollback" so a second rollback is rejected.
    _mockOtaOpsState().partitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.project_name, "esp32-app", 31);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.version, "1.0.0", 31);
    std::strncpy(_mockOtaOpsState().partitionDesc.project_name, "esp32-app", 31);
    std::memset(_mockPartitionState().runningSha256, 0x42, 32);
    std::memset(_mockPartitionState().updateSha256, 0x42, 32);
    ASSERT_TRUE(manager.recordPredecessorSnapshot());

    EXPECT_TRUE(manager.canRollback());
    EXPECT_TRUE(manager.rollbackFirmware());
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
    EXPECT_TRUE(hookCalled);

    // Predecessor record was cleared on manual rollback to prevent ping-ponging
    EXPECT_FALSE(manager.canRollback());
    EXPECT_FALSE(manager.rollbackFirmware());
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
}

TEST_F(OtaUpdateManagerTest, Precondition_OtaSignature_ReflectsPublicKeyConfig) {
    // Before begin() -> Indeterminate
    {
        MockPreconditionRegistry reg;
        manager.registerPreconditions(reg);
        ASSERT_EQ(reg.entries.size(), 1u);
        EXPECT_EQ(reg.entries[0].name, "ota_signature");
        PreconditionStatus st = reg.entries[0].evaluate(reg.entries[0].context);
        EXPECT_FALSE(st.met);
        EXPECT_EQ(st.cause, Cause::Indeterminate);
    }

    // With otaPublicKey == nullptr (and no OTA_ALLOW_UNSIGNED) -> NotConfigured
    {
        Application app;
        FrameworkConfig cfg;
        cfg.otaPublicKey = nullptr;
        ASSERT_TRUE(app.begin(cfg));
        manager.begin(app);

        MockPreconditionRegistry reg;
        manager.registerPreconditions(reg);
        ASSERT_EQ(reg.entries.size(), 1u);
        PreconditionStatus st = reg.entries[0].evaluate(reg.entries[0].context);
        EXPECT_FALSE(st.met);
#ifdef OTA_ALLOW_UNSIGNED
        EXPECT_EQ(st.cause, Cause::FallbackEngaged);
#else
        EXPECT_EQ(st.cause, Cause::NotConfigured);
#endif
    }

    // With otaPublicKey configured -> Met
    {
        Application app;
        FrameworkConfig cfg;
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));
        manager.begin(app);

        MockPreconditionRegistry reg;
        manager.registerPreconditions(reg);
        ASSERT_EQ(reg.entries.size(), 1u);
        PreconditionStatus st = reg.entries[0].evaluate(reg.entries[0].context);
        EXPECT_TRUE(st.met);
        EXPECT_EQ(st.cause, Cause::Met);
    }
}

TEST_F(OtaUpdateManagerTest, ApiOta_ReleaseNotesUrl_OmittedWhenNullAndPresentWhenConfigured) {
    // 1. Unconfigured (nullptr) -> omitted from GET /api/ota and POST /api/ota status
    {
        Application app;
        FrameworkConfig cfg;
        cfg.otaReleaseNotesUrl = nullptr;
        ASSERT_TRUE(app.begin(cfg));
        manager.begin(app);

        PsychicHttpServer server(80);
        manager.registerRoutes(server);

        const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
        const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
        ASSERT_NE(getRoute, nullptr);
        ASSERT_NE(postRoute, nullptr);

        MockOtaHttpRequest getReq("/api/ota", HTTP_GET);
        PsychicResponse getRes;
        EXPECT_EQ(getRoute->handler(&getReq, &getRes), ESP_OK);
        ASSERT_EQ(getRes.sentResponses.size(), 1u);
        JsonDocument getDoc;
        ASSERT_EQ(deserializeJson(getDoc, std::get<2>(getRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(getDoc["release_notes_url"].isNull());

        MockOtaHttpRequest statusReq("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse statusRes;
        EXPECT_EQ(postRoute->handler(&statusReq, &statusRes), ESP_OK);
        ASSERT_EQ(statusRes.sentResponses.size(), 1u);
        JsonDocument statusDoc;
        ASSERT_EQ(deserializeJson(statusDoc, std::get<2>(statusRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(statusDoc["release_notes_url"].isNull());
    }

    // 2. Configured -> included in GET /api/ota and POST /api/ota status
    {
        Application app;
        FrameworkConfig cfg;
        cfg.otaReleaseNotesUrl = "https://example.com/releases/tag/{version}";
        ASSERT_TRUE(app.begin(cfg));
        manager.begin(app);

        PsychicHttpServer server(80);
        manager.registerRoutes(server);

        const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
        const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
        ASSERT_NE(getRoute, nullptr);
        ASSERT_NE(postRoute, nullptr);

        MockOtaHttpRequest getReq("/api/ota", HTTP_GET);
        PsychicResponse getRes;
        EXPECT_EQ(getRoute->handler(&getReq, &getRes), ESP_OK);
        JsonDocument getDoc;
        ASSERT_EQ(deserializeJson(getDoc, std::get<2>(getRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(getDoc["release_notes_url"] | "", "https://example.com/releases/tag/{version}");

        MockOtaHttpRequest statusReq("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse statusRes;
        EXPECT_EQ(postRoute->handler(&statusReq, &statusRes), ESP_OK);
        JsonDocument statusDoc;
        ASSERT_EQ(deserializeJson(statusDoc, std::get<2>(statusRes.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(statusDoc["release_notes_url"] | "", "https://example.com/releases/tag/{version}");
    }
}

// ---------------------------------------------------------------------------
// PR-333 Tests: #227 ring buffer & throttling, thread safety, two-step check,
//               and #226 Part 2 deferral veto, defaults, error recovery
// ---------------------------------------------------------------------------

namespace {

std::string buildTestManifestJson(const char* version,
                                  uint32_t securityVersion = 1,
                                  uint32_t assetSize = 654321,
                                  const char* board = BOARD_ID,
                                  const char* channel = "stable",
                                  const char* manifestUrl = "https://example.com/manifest.json") {
    JsonDocument doc;
    doc["manifestVersion"] = 1;
    doc["manifestUrl"] = manifestUrl;
    JsonObject chObj = doc["channels"][channel].to<JsonObject>();
    chObj["version"] = version;
    chObj["securityVersion"] = securityVersion;
    JsonArray assets = chObj["assets"].to<JsonArray>();
    JsonObject asset = assets.add<JsonObject>();
    asset["board"] = board;
    asset["firmwareUrl"] = "https://example.com/firmware.bin";
    asset["signatureUrl"] = "https://example.com/firmware.bin.sig";
    asset["size"] = assetSize;
    asset["sha256"] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    std::string out;
    serializeJson(doc, out);
    return out;
}

void enqueueSignedManifest(const std::string& manifestJson,
                           const std::string& manifestUrl = "https://example.com/manifest.json") {
    HTTPClient::enqueueMockResponse(manifestUrl, {200, manifestJson, "", -1, true});
    HTTPClient::enqueueMockResponse(manifestUrl + ".sig", {200, std::string(256, '\xAA'), "", -1, true});
}

} // namespace

TEST_F(OtaUpdateManagerTest, ProgressRingBuffer_PreservesEightNonTerminalAndTerminalSlots) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    std::vector<const OTAProgressEvent*> receivedPtrs;
    app.getEventBus().subscribe(ApplicationEvents::OTA_PROGRESS,
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* ptrs = static_cast<std::vector<const OTAProgressEvent*>*>(ctx);
            ptrs->push_back(static_cast<const OTAProgressEvent*>(payload));
        }, &receivedPtrs);

    // 4194304 = 64 * 65536; 131072-byte chunks advance by 2/64 = 0.03125 (>= 0.02 threshold).
    constexpr size_t kTotalBytes = 64u * 65536u;
    constexpr size_t kChunkBytes = 2u * 65536u;
    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", kTotalBytes);

    // First upload sends a 256-byte .sig with verification forced to fail so all chunks stream
    // and finalisation transitions to OTAState::Error (403) with a terminal (complete=true,
    // success=false) event, allowing a retry upload next.
    uint8_t badSig[256];
    std::memset(badSig, 0xBB, sizeof(badSig));
    _mockMbedtlsPkVerifyResult() = -1;
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, badSig, sizeof(badSig), true), ESP_OK);
    std::vector<uint8_t> chunk(kChunkBytes, 0x55);
    for (int i = 0; i < 10; ++i) {
        chunk[0] = (i == 0) ? 0xE9 : 0x55;
        EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"),
                                             static_cast<uint64_t>(i) * kChunkBytes,
                                             chunk.data(), chunk.size(), i == 9),
                  ESP_OK);
    }

    // 1 initial 0% event + 10 chunk events = 11 non-terminal publishes
    ASSERT_EQ(receivedPtrs.size(), 11u);
    std::set<const OTAProgressEvent*> lastEightRingPtrs;
    float prevProgress = -1.0f;
    for (size_t i = 3; i < 11; ++i) {
        lastEightRingPtrs.insert(receivedPtrs[i]);
        EXPECT_FALSE(receivedPtrs[i]->complete);
        EXPECT_GT(receivedPtrs[i]->progress, prevProgress);
        prevProgress = receivedPtrs[i]->progress;
    }
    EXPECT_EQ(lastEightRingPtrs.size(), 8u);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_FAIL);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 403);
    ASSERT_EQ(manager.getState(), OTAState::Error);

    ASSERT_EQ(receivedPtrs.size(), 12u);
    const OTAProgressEvent* terminalPtr = receivedPtrs.back();
    EXPECT_TRUE(terminalPtr->complete);
    EXPECT_FALSE(terminalPtr->success);
    EXPECT_FLOAT_EQ(terminalPtr->progress, 0.0f);
    EXPECT_EQ(lastEightRingPtrs.count(terminalPtr), 0u);

    // Start a retry upload (now with verification passing) and wrap the 8-slot non-terminal ring buffer completely.
    // The reserved terminal slot pointer must remain uncorrupted.
    _mockMbedtlsPkVerifyResult() = 0;
    uint8_t sig[256];
    std::memset(sig, 0xCC, sizeof(sig));
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    for (int i = 0; i < 10; ++i) {
        chunk[0] = (i == 0) ? 0xE9 : 0x55;
        EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"),
                                             static_cast<uint64_t>(i) * kChunkBytes,
                                             chunk.data(), chunk.size(), i == 9),
                  ESP_OK);
    }
    ASSERT_EQ(receivedPtrs.size(), 23u);
    EXPECT_TRUE(terminalPtr->complete);
    EXPECT_FALSE(terminalPtr->success);
    EXPECT_FLOAT_EQ(terminalPtr->progress, 0.0f);

    PsychicResponse resp2;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp2), ESP_OK);
    ASSERT_EQ(resp2.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp2.sentResponses[0]), 200);
    ASSERT_EQ(receivedPtrs.size(), 24u);
    EXPECT_TRUE(receivedPtrs.back()->complete);
    EXPECT_TRUE(receivedPtrs.back()->success);
    EXPECT_FLOAT_EQ(receivedPtrs.back()->progress, 1.0f);
}

TEST_F(OtaUpdateManagerTest, ProgressThrottling_SuppressesSmallFastDeltasAndPublishesThresholds) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    std::vector<RecordedProgress> events;
    app.getEventBus().subscribe(ApplicationEvents::OTA_PROGRESS,
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* list = static_cast<std::vector<RecordedProgress>*>(ctx);
            const auto* ev = static_cast<const OTAProgressEvent*>(payload);
            list->push_back({ev->progress, ev->status ? ev->status : "", ev->complete, ev->success});
        }, &events);

    // 16777216 = 256 * 65536, so each 64 KB chunk is 1/256 = 0.00390625 (< 2% threshold).
    constexpr size_t kTotalBytes = 256u * 65536u;
    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", kTotalBytes);

    // First cycle sends a 256-byte .sig with verification forced to fail so chunks stream
    // and finalisation ends in OTAState::Error (403), allowing req2 retry.
    uint8_t badSig[256];
    std::memset(badSig, 0xEE, sizeof(badSig));
    _mockMbedtlsPkVerifyResult() = -1;
    std::vector<uint8_t> oneChunk(65536u, 0x44);
    setMockMillis(1000);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, badSig, sizeof(badSig), true), ESP_OK);

    // Chunk 0 (t=1000): initial 0% publishes (1); chunk progress 1/256 (<2%, dt=0) is suppressed.
    oneChunk[0] = 0xE9;
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, oneChunk.data(), oneChunk.size(), false), ESP_OK);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_FLOAT_EQ(events[0].progress, 0.0f);
    EXPECT_FALSE(events[0].complete);

    // Chunk 1 (t=1249, dt=249 ms < 250 ms, p=2/256=0.0078125 < 2%): suppressed.
    oneChunk[0] = 0x44;
    setMockMillis(1249);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 65536u, oneChunk.data(), oneChunk.size(), false), ESP_OK);
    EXPECT_EQ(events.size(), 1u);

    // Chunk 2 (t=1250, dt=250 ms >= 250 ms, p=3/256=0.01171875 < 2%): publishes via time threshold.
    setMockMillis(1250);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 2u * 65536u, oneChunk.data(), oneChunk.size(), false), ESP_OK);
    ASSERT_EQ(events.size(), 2u);
    EXPECT_NEAR(events[1].progress, 3.0f / 256.0f, 1e-5f);
    EXPECT_FALSE(events[1].complete);

    // Chunk 3 (t=1250, dt=0, dp=1/256 < 2%): suppressed.
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 3u * 65536u, oneChunk.data(), oneChunk.size(), false), ESP_OK);
    EXPECT_EQ(events.size(), 2u);

    // Chunk 4 (6 * 64 KB at t=1250, dt=0, dp=7/256=0.02734375 >= 2%): publishes via delta threshold.
    std::vector<uint8_t> sixChunks(6u * 65536u, 0x44);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 4u * 65536u, sixChunks.data(), sixChunks.size(), true), ESP_OK);
    ASSERT_EQ(events.size(), 3u);
    EXPECT_NEAR(events[2].progress, 10.0f / 256.0f, 1e-5f);
    EXPECT_FALSE(events[2].complete);

    // Terminal event at t=1250 (dt=0) always publishes.
    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_FAIL);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 403);
    ASSERT_EQ(events.size(), 4u);
    EXPECT_TRUE(events[3].complete);
    EXPECT_FALSE(events[3].success);

    // Terminal publish resets _hasPublishedProgress so the next cycle's initial 0% publishes at dt=0.
    _mockMbedtlsPkVerifyResult() = 0;
    uint8_t sig[256];
    std::memset(sig, 0xDD, sizeof(sig));
    MockOtaHttpRequest req2("/api/ota/upload", HTTP_POST, "", kTotalBytes);
    EXPECT_EQ(manager.handleSignedUpload(&req2, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    oneChunk[0] = 0xE9;
    EXPECT_EQ(manager.handleSignedUpload(&req2, String("firmware.bin"), 0, oneChunk.data(), oneChunk.size(), true), ESP_OK);
    ASSERT_EQ(events.size(), 5u);
    EXPECT_FLOAT_EQ(events[4].progress, 0.0f);
    EXPECT_FALSE(events[4].complete);

    PsychicResponse resp2;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp2), ESP_OK);
    ASSERT_EQ(events.size(), 6u);
    EXPECT_TRUE(events[5].complete);
    EXPECT_TRUE(events[5].success);
    EXPECT_FLOAT_EQ(events[5].progress, 1.0f);
}

TEST_F(OtaUpdateManagerTest, Concurrency_ThreadSafeStateAndStatusReadsDuringUpload) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(getRoute, nullptr);
    ASSERT_NE(postRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    manager.registerMCPTools(mcpRegistry);
    const MCPToolEntry* statusTool = mcpRegistry.findTool("ota_get_status");
    ASSERT_NE(statusTool, nullptr);

    // Put OTAUpdateManager into Checking state via performUpdate() so concurrent
    // handleSignedUpload() conflict checks must reject cleanly with HTTP 409.
    manager.performUpdate();
    ASSERT_EQ(manager.getState(), OTAState::Checking);

    std::atomic<bool> ok{true};
    constexpr int kIterations = 120;

    std::thread tState([&]() {
        for (int i = 0; i < kIterations; ++i) {
            OTAState st = manager.getState();
            const char* err = manager.getLastOtaError();
            (void)err;
            (void)manager.hasUpdateAvailable();
            AvailableUpdateInfo avail{};
            (void)manager.getAvailableUpdateInfo(avail);
            if (st != OTAState::Checking) {
                ok.store(false);
            }
        }
    });

    std::thread tGetApi([&]() {
        for (int i = 0; i < kIterations; ++i) {
            MockOtaHttpRequest req("/api/ota", HTTP_GET);
            PsychicResponse res;
            if (getRoute->handler(&req, &res) != ESP_OK || res.sentResponses.size() != 1u) {
                ok.store(false);
                continue;
            }
            JsonDocument doc;
            if (deserializeJson(doc, std::get<2>(res.sentResponses[0])) != DeserializationError::Ok ||
                std::string(doc["status"] | "") != "ready") {
                ok.store(false);
            }
        }
    });

    std::thread tPostStatus([&]() {
        for (int i = 0; i < kIterations; ++i) {
            MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
            PsychicResponse res;
            if (postRoute->handler(&req, &res) != ESP_OK || res.sentResponses.size() != 1u) {
                ok.store(false);
                continue;
            }
            JsonDocument doc;
            if (deserializeJson(doc, std::get<2>(res.sentResponses[0])) != DeserializationError::Ok ||
                std::string(doc["state"] | "") != "checking") {
                ok.store(false);
            }
        }
    });

    std::thread tMcpAndConflict([&]() {
        for (int i = 0; i < kIterations; ++i) {
            JsonDocument pDoc, rDoc;
            JsonObject pObj = pDoc.to<JsonObject>();
            JsonObject rObj = rDoc.to<JsonObject>();
            statusTool->handler(statusTool->context, pObj, rObj);
            if (std::string(rObj["state"] | "") != "Checking") {
                ok.store(false);
            }

            MockOtaHttpRequest conflictReq("/api/ota/upload", HTTP_POST, "", 64);
            uint8_t bad[16] = {0xE9, 0x01};
            manager.handleSignedUpload(&conflictReq, String("other.bin"), 0, bad, sizeof(bad), true);
            PsychicResponse conflictRes;
            if (manager.finaliseSignedUpload(&conflictRes) != ESP_OK ||
                conflictRes.sentResponses.size() != 1u ||
                std::get<0>(conflictRes.sentResponses[0]) != 409) {
                ok.store(false);
            }
        }
    });

    tState.join();
    tGetApi.join();
    tPostStatus.join();
    tMcpAndConflict.join();

    EXPECT_TRUE(ok.load());
    EXPECT_EQ(manager.getState(), OTAState::Checking);
}

TEST_F(OtaUpdateManagerTest, TwoStepCheck_UpToDate_Available_And_AntiRollback) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    cfg.otaReleaseNotesUrl = "https://example.com/releases/tag/{version}";
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // 1. Up-to-date manifest (0.0.0 matches native 0.0.0-native)
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    EXPECT_FALSE(manager.checkForUpdate());
    EXPECT_FALSE(manager.hasUpdateAvailable());
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_EQ(manager.getLastOtaError(), nullptr);

    // 2. Newer manifest -> checkForUpdate() returns true, stays Idle, populates metadata
    enqueueSignedManifest(buildTestManifestJson("v1.2.0", 2, 654321));
    EXPECT_TRUE(manager.checkForUpdate());
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_TRUE(manager.hasUpdateAvailable());
    EXPECT_EQ(manager.getLastOtaError(), nullptr);

    AvailableUpdateInfo info{};
    EXPECT_TRUE(manager.getAvailableUpdateInfo(info));
    EXPECT_TRUE(info.updateAvailable);
    EXPECT_STREQ(info.version, "v1.2.0");
    EXPECT_STREQ(info.channel, "stable");
    EXPECT_EQ(info.securityVersion, 2u);
    EXPECT_EQ(info.size, 654321u);
    EXPECT_STREQ(info.releaseNotesUrl, "https://example.com/releases/tag/v1.2.0");

    // 3. Anti-rollback rejection (manifest securityVersion < stored NVS securityVersion)
    Preferences prefs;
    ASSERT_TRUE(prefs.begin("ota_security", false));
    prefs.putUInt("sec_ver", 5u);
    prefs.end();

    enqueueSignedManifest(buildTestManifestJson("v1.3.0", 2, 700000));
    EXPECT_FALSE(manager.checkForUpdate());
    EXPECT_FALSE(manager.hasUpdateAvailable());
    EXPECT_EQ(manager.getState(), OTAState::Error);
    EXPECT_STREQ(manager.getLastOtaError(), "Security version rollback rejected");
}

TEST_F(OtaUpdateManagerTest, CheckForUpdateRejectsInvalidManifestVersionFailClosed) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    for (const char* badVersion : { "v1.0.0-alpha.1", "2.foo", "v4294967296.0.0" }) {
        enqueueSignedManifest(buildTestManifestJson(badVersion, 1, 500000));
        EXPECT_FALSE(manager.checkForUpdate()) << "Expected fail-closed rejection for " << badVersion;
        EXPECT_FALSE(manager.hasUpdateAvailable());
        EXPECT_EQ(manager.getState(), OTAState::Error);
        EXPECT_STREQ(manager.getLastOtaError(), "Invalid version string in manifest");
    }
}

TEST_F(OtaUpdateManagerTest, TwoStepCheck_RestAndMcpEndpointsExposeMetadataAndInstall) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    cfg.otaReleaseNotesUrl = "https://example.com/releases/tag/{version}";
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(getRoute, nullptr);
    ASSERT_NE(checkRoute, nullptr);
    ASSERT_NE(postRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    manager.registerMCPTools(mcpRegistry);
    const MCPToolEntry* statusTool = mcpRegistry.findTool("ota_get_status");
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(statusTool, nullptr);
    ASSERT_NE(checkTool, nullptr);

    // 1. POST /api/ota/check discovers v1.2.0 without starting install
    enqueueSignedManifest(buildTestManifestJson("v1.2.0", 2, 654321));
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "ok");
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v1.2.0");
        EXPECT_STREQ(doc["channel"] | "", "stable");
        EXPECT_EQ(doc["security_version"].as<uint32_t>(), 2u);
        EXPECT_EQ(doc["size"].as<uint32_t>(), 654321u);
        EXPECT_STREQ(doc["release_notes_url"] | "", "https://example.com/releases/tag/v1.2.0");
        EXPECT_EQ(manager.getState(), OTAState::Idle);
    }

    // 2. GET /api/ota exposes available_* fields
    {
        MockOtaHttpRequest req("/api/ota", HTTP_GET);
        PsychicResponse res;
        EXPECT_EQ(getRoute->handler(&req, &res), ESP_OK);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v1.2.0");
        EXPECT_STREQ(doc["available_channel"] | "", "stable");
        EXPECT_EQ(doc["available_security_version"].as<uint32_t>(), 2u);
        EXPECT_EQ(doc["available_size"].as<uint32_t>(), 654321u);
        EXPECT_STREQ(doc["available_release_notes_url"] | "", "https://example.com/releases/tag/v1.2.0");
    }

    // 3. POST /api/ota {action:"status"} exposes available_* fields
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["state"] | "", "idle");
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v1.2.0");
        EXPECT_STREQ(doc["available_channel"] | "", "stable");
        EXPECT_EQ(doc["available_security_version"].as<uint32_t>(), 2u);
        EXPECT_EQ(doc["available_size"].as<uint32_t>(), 654321u);
        EXPECT_STREQ(doc["available_release_notes_url"] | "", "https://example.com/releases/tag/v1.2.0");
    }

    // 4. MCP ota_get_status exposes available_* fields
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        statusTool->handler(statusTool->context, pObj, rObj);
        EXPECT_TRUE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["available_version"] | "", "v1.2.0");
        EXPECT_STREQ(rObj["available_channel"] | "", "stable");
        EXPECT_EQ(rObj["available_security_version"].as<uint32_t>(), 2u);
        EXPECT_EQ(rObj["available_size"].as<uint32_t>(), 654321u);
        EXPECT_STREQ(rObj["available_release_notes_url"] | "", "https://example.com/releases/tag/v1.2.0");
    }

    // 5. MCP ota_check_now executes non-flashing check and returns metadata
    enqueueSignedManifest(buildTestManifestJson("v1.4.0", 3, 777777));
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_TRUE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["latest_version"] | "", "v1.4.0");
        EXPECT_STREQ(rObj["channel"] | "", "stable");
        EXPECT_EQ(rObj["security_version"].as<uint32_t>(), 3u);
        EXPECT_EQ(rObj["size"].as<uint32_t>(), 777777u);
        EXPECT_STREQ(rObj["release_notes_url"] | "", "https://example.com/releases/tag/v1.4.0");
        EXPECT_EQ(manager.getState(), OTAState::Idle);
    }

    // 6. POST /api/ota {action:"check"} handles up-to-date response cleanly
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"check\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_FALSE(doc["update_available"].as<bool>());
    }

    // 7. POST /api/ota/check returns 500 when manifest fetch fails
    HTTPClient::enqueueMockResponse("https://example.com/manifest.json", {500, "", "", -1, true});
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 500);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "error");
        EXPECT_FALSE(doc["update_available"].as<bool>());
    }

    // 8. POST /api/ota {action:"install"} starts pipeline; busy check returns 409
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"install\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(manager.getState(), OTAState::Checking);

        MockOtaHttpRequest busyReq("/api/ota/check", HTTP_POST);
        PsychicResponse busyRes;
        EXPECT_EQ(checkRoute->handler(&busyReq, &busyRes), ESP_OK);
        ASSERT_EQ(busyRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(busyRes.sentResponses[0]), 409);
    }
}

TEST_F(OtaUpdateManagerTest, DeferralCheck_BootAndDailyDefersThenProceedsAndManualBypasses) {
    struct DeferCtx {
        bool shouldDefer = true;
        int calls = 0;
        void* lastCtx = nullptr;
    };
    auto deferCb = [](void* rawCtx) -> bool {
        auto* c = static_cast<DeferCtx*>(rawCtx);
        c->calls++;
        c->lastCtx = rawCtx;
        return c->shouldDefer;
    };

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    // 1. Boot check defers cleanly when callback returns true, then proceeds once false
    {
        OTAUpdateManager bootMgr;
        bootMgr.begin(app);
        DeferCtx ctx;
        bootMgr.setDeferralCheck(deferCb, &ctx);

        bootMgr.tick(10);
        EXPECT_EQ(ctx.calls, 1);
        EXPECT_EQ(ctx.lastCtx, &ctx);
        EXPECT_EQ(bootMgr.getState(), OTAState::Idle);
        EXPECT_EQ(bootMgr.getLastOtaError(), nullptr);

        ctx.shouldDefer = false;
        bootMgr.tick(20);
        EXPECT_EQ(ctx.calls, 2);
        EXPECT_EQ(bootMgr.getState(), OTAState::Checking);
    }

    // 2. Daily scheduled check at _checkHour defers cleanly then proceeds once false
    {
        time_t now = time(nullptr);
        struct tm localTm{};
        localtime_r(&now, &localTm);

        OTAUpdateManager dailyMgr;
        dailyMgr.begin(app);
        JsonDocument cfgDoc;
        cfgDoc["checkOnBoot"] = false;
        cfgDoc["checkHour"] = localTm.tm_hour;
        dailyMgr.applyConfig(cfgDoc.as<JsonObject>());

        DeferCtx ctx;
        dailyMgr.setDeferralCheck(deferCb, &ctx);

        dailyMgr.tick(10);
        EXPECT_EQ(ctx.calls, 1);
        EXPECT_EQ(dailyMgr.getState(), OTAState::Idle);
        EXPECT_EQ(dailyMgr.getLastOtaError(), nullptr);

        ctx.shouldDefer = false;
        dailyMgr.tick(20);
        EXPECT_EQ(ctx.calls, 2);
        EXPECT_EQ(dailyMgr.getState(), OTAState::Checking);
    }

    // 3. Manual triggers bypass deferral callback even when it returns true
    {
        OTAUpdateManager manualMgr;
        manualMgr.begin(app);
        PsychicHttpServer server(80);
        manualMgr.registerRoutes(server);
        const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
        const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
        ASSERT_NE(checkRoute, nullptr);
        ASSERT_NE(postRoute, nullptr);

        MCPToolRegistry mcp;
        manualMgr.registerMCPTools(mcp);
        const MCPToolEntry* checkTool = mcp.findTool("ota_check_now");
        const MCPToolEntry* triggerTool = mcp.findTool("ota_trigger_update");
        ASSERT_NE(checkTool, nullptr);
        ASSERT_NE(triggerTool, nullptr);

        DeferCtx ctx;
        ctx.shouldDefer = true;
        manualMgr.setDeferralCheck(deferCb, &ctx);

        enqueueSignedManifest(buildTestManifestJson("v1.2.0"));
        EXPECT_TRUE(manualMgr.checkForUpdate());
        EXPECT_EQ(ctx.calls, 0);

        enqueueSignedManifest(buildTestManifestJson("v1.2.0"));
        MockOtaHttpRequest checkReq("/api/ota/check", HTTP_POST);
        PsychicResponse checkRes;
        EXPECT_EQ(checkRoute->handler(&checkReq, &checkRes), ESP_OK);
        EXPECT_EQ(std::get<0>(checkRes.sentResponses[0]), 200);
        EXPECT_EQ(ctx.calls, 0);

        enqueueSignedManifest(buildTestManifestJson("v1.2.0"));
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_TRUE(rObj["update_available"].as<bool>());
        EXPECT_EQ(ctx.calls, 0);

        // Manual signed upload executes in UploadWindow maintenance boot and bypasses deferral
        {
            enterMaintenanceUploadWindowForTest();
            Application maintApp;
            ASSERT_TRUE(maintApp.begin(cfg));
            OTAUpdateManager uploadMgr;
            uploadMgr.begin(maintApp);
            uploadMgr.setDeferralCheck(deferCb, &ctx);

            MockOtaHttpRequest upReq("/api/ota/upload", HTTP_POST, "", 64);
            uint8_t sig[256];
            std::memset(sig, 0xEE, sizeof(sig));
            uint8_t bin[16] = {0xE9, 0x01, 0x02};
            EXPECT_EQ(uploadMgr.handleSignedUpload(&upReq, String("f.sig"), 0, sig, sizeof(sig), true), ESP_OK);
            EXPECT_EQ(uploadMgr.handleSignedUpload(&upReq, String("f.bin"), 0, bin, sizeof(bin), true), ESP_OK);
            PsychicResponse upRes;
            EXPECT_EQ(uploadMgr.finaliseSignedUpload(&upRes), ESP_OK);
            EXPECT_EQ(std::get<0>(upRes.sentResponses[0]), 200);
            EXPECT_EQ(ctx.calls, 0);

            OtaBootState::resetForTesting();
            stub_set_reset_reason(ESP_RST_POWERON);
        }

        // performUpdate(), POST checkGithub, POST install, and MCP ota_trigger_update all bypass deferral
        OTAUpdateManager mPerform;
        mPerform.begin(app);
        mPerform.setDeferralCheck(deferCb, &ctx);
        mPerform.performUpdate();
        EXPECT_EQ(mPerform.getState(), OTAState::Checking);
        EXPECT_EQ(ctx.calls, 0);

        OTAUpdateManager mCheckGithub;
        mCheckGithub.begin(app);
        mCheckGithub.setDeferralCheck(deferCb, &ctx);
        PsychicHttpServer srv2(80);
        mCheckGithub.registerRoutes(srv2);
        const auto* post2 = findRoute(srv2, "/api/ota", HTTP_POST);
        MockOtaHttpRequest cgReq("/api/ota", HTTP_POST, "{\"action\":\"checkGithub\"}");
        PsychicResponse cgRes;
        EXPECT_EQ(post2->handler(&cgReq, &cgRes), ESP_OK);
        EXPECT_EQ(mCheckGithub.getState(), OTAState::Checking);
        EXPECT_EQ(ctx.calls, 0);

        OTAUpdateManager mInstall;
        mInstall.begin(app);
        mInstall.setDeferralCheck(deferCb, &ctx);
        PsychicHttpServer srv3(80);
        mInstall.registerRoutes(srv3);
        const auto* post3 = findRoute(srv3, "/api/ota", HTTP_POST);
        MockOtaHttpRequest instReq("/api/ota", HTTP_POST, "{\"action\":\"install\"}");
        PsychicResponse instRes;
        EXPECT_EQ(post3->handler(&instReq, &instRes), ESP_OK);
        EXPECT_EQ(mInstall.getState(), OTAState::Checking);
        EXPECT_EQ(ctx.calls, 0);

        OTAUpdateManager mTrigger;
        mTrigger.begin(app);
        mTrigger.setDeferralCheck(deferCb, &ctx);
        MCPToolRegistry mcp2;
        mTrigger.registerMCPTools(mcp2);
        const MCPToolEntry* trig2 = mcp2.findTool("ota_trigger_update");
        JsonDocument tpDoc, trDoc;
        JsonObject tpObj = tpDoc.to<JsonObject>();
        JsonObject trObj = trDoc.to<JsonObject>();
        trig2->handler(trig2->context, tpObj, trObj);
        EXPECT_EQ(mTrigger.getState(), OTAState::Checking);
        EXPECT_EQ(ctx.calls, 0);
    }
}

TEST_F(OtaUpdateManagerTest, ConsumerDefaults_SetDefaultAutoCheckAndCheckOnBootHonoredAcrossLifecycle) {
    manager.setDefaultAutoCheck(false);
    manager.setDefaultCheckOnBoot(false);

    // Before applyConfig(), serializeConfig reflects consumer defaults immediately
    {
        JsonDocument outDoc;
        JsonObject out = outDoc.to<JsonObject>();
        manager.serializeConfig(out);
        EXPECT_FALSE(out["autoCheck"].as<bool>());
        EXPECT_FALSE(out["checkOnBoot"].as<bool>());
    }

    // applyDefaults() honors consumer defaults
    manager.applyDefaults();
    {
        JsonDocument outDoc;
        JsonObject out = outDoc.to<JsonObject>();
        manager.serializeConfig(out);
        EXPECT_FALSE(out["autoCheck"].as<bool>());
        EXPECT_FALSE(out["checkOnBoot"].as<bool>());
    }

    // applyConfig() with missing keys falls back to consumer defaults
    {
        JsonDocument inDoc;
        inDoc["channel"] = "beta";
        manager.applyConfig(inDoc.as<JsonObject>());

        JsonDocument outDoc;
        JsonObject out = outDoc.to<JsonObject>();
        manager.serializeConfig(out);
        EXPECT_STREQ(out["channel"] | "", "beta");
        EXPECT_FALSE(out["autoCheck"].as<bool>());
        EXPECT_FALSE(out["checkOnBoot"].as<bool>());
    }

    // Explicit JSON keys override consumer defaults
    {
        JsonDocument inDoc;
        inDoc["autoCheck"] = true;
        inDoc["checkOnBoot"] = true;
        manager.applyConfig(inDoc.as<JsonObject>());

        JsonDocument outDoc;
        JsonObject out = outDoc.to<JsonObject>();
        manager.serializeConfig(out);
        EXPECT_TRUE(out["autoCheck"].as<bool>());
        EXPECT_TRUE(out["checkOnBoot"].as<bool>());
    }

    // resetConfig() restores consumer defaults (not hardcoded true)
    manager.resetConfig();
    {
        JsonDocument outDoc;
        JsonObject out = outDoc.to<JsonObject>();
        manager.serializeConfig(out);
        EXPECT_STREQ(out["channel"] | "", "stable");
        EXPECT_FALSE(out["autoCheck"].as<bool>());
        EXPECT_FALSE(out["checkOnBoot"].as<bool>());
    }
}

TEST_F(OtaUpdateManagerTest, ScheduledCheck_RecoversFromErrorAtScheduledHour) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    time_t now = time(nullptr);
    struct tm localTm{};
    localtime_r(&now, &localTm);
    int otherHour = (localTm.tm_hour + 1) % 24;

    JsonDocument cfgDoc;
    cfgDoc["autoCheck"] = true;
    cfgDoc["checkOnBoot"] = false;
    cfgDoc["checkHour"] = otherHour;
    manager.applyConfig(cfgDoc.as<JsonObject>());

    // Force OTAState::Error with non-null _lastOtaError via failed checkForUpdate()
    HTTPClient::enqueueMockResponse("https://example.com/manifest.json", {500, "", "", -1, true});
    EXPECT_FALSE(manager.checkForUpdate());
    ASSERT_EQ(manager.getState(), OTAState::Error);
    ASSERT_NE(manager.getLastOtaError(), nullptr);

    // Not at scheduled hour -> error state and error string are preserved
    manager.tick(100);
    EXPECT_EQ(manager.getState(), OTAState::Error);
    EXPECT_NE(manager.getLastOtaError(), nullptr);

    // Advance/configure scheduled hour to current hour via API (does not clear error itself)
    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(postRoute, nullptr);
    std::string body = std::string("{\"action\":\"setCheckHour\",\"checkHour\":") + std::to_string(localTm.tm_hour) + "}";
    MockOtaHttpRequest req("/api/ota", HTTP_POST, body.c_str());
    PsychicResponse res;
    EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
    ASSERT_EQ(manager.getState(), OTAState::Error);

    // At scheduled check hour, tick() recovers from Error, clears _lastOtaError, and starts Checking
    manager.tick(200);
    EXPECT_EQ(manager.getState(), OTAState::Checking);
    EXPECT_EQ(manager.getLastOtaError(), nullptr);
}

TEST_F(OtaUpdateManagerTest, NormalBoot_DirectUploadRejectedWith409AndNoFlashWrite) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_FALSE(app.isOtaMaintenanceBoot());
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t sig[256];
    std::memset(sig, 0xCC, sizeof(sig));
    uint8_t goodBin[16] = {0xE9, 0x01, 0x02, 0x03};

    // Chunks reject immediately with ESP_FAIL without entering Downloading/Error or touching flash
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_FAIL);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, goodBin, sizeof(goodBin), true), ESP_FAIL);
    EXPECT_EQ(Update.beginCalls, 0);
    EXPECT_EQ(Update.writeCalls, 0);
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_EQ(manager.getLastOtaError(), nullptr);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_OK);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 409);

    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(resp.sentResponses[0])), DeserializationError::Ok);
    EXPECT_STREQ(doc["status"] | "", "error");
    EXPECT_STREQ(doc["code"] | "", "ota_boot_required");
    EXPECT_EQ(stub_esp_restart_count(), 0);
}

TEST_F(OtaUpdateManagerTest, PrepareUpload_ArmsUploadWindowWithSessionAndTriggersRestart) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    const uint8_t token[16] = {
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x10
    };
    app.getAuthManager().restoreSessionToken(token);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(postRoute, nullptr);

    // 1. Deferral veto blocks prepareUpload with 409 and no restart
    bool shouldDefer = true;
    manager.setDeferralCheck([](void* ctx) -> bool { return *static_cast<bool*>(ctx); }, &shouldDefer);
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"prepareUpload\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 409);
        EXPECT_EQ(stub_esp_restart_count(), 0);
    }

    // 2. Allowed prepareUpload arms UploadWindow with active session token and restarts
    shouldDefer = false;
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"prepareUpload\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 202);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "rebooting_for_upload");
        EXPECT_EQ(doc["timeoutSec"].as<uint32_t>(), 120u);
        EXPECT_EQ(stub_esp_restart_count(), 1);
    }

    // Simulate SW reboot and verify UploadWindow + session token latched
    OtaBootState::simulateRebootKeepRtcForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    const auto& latched = OtaBootState::latchEarly();
    EXPECT_TRUE(latched.isOtaMaintenance());
    EXPECT_EQ(latched.intent, OtaBootIntent::UploadWindow);
    EXPECT_TRUE(latched.hasSessionToken);
    EXPECT_EQ(std::memcmp(latched.sessionToken, token, 16), 0);

    // 3. Calling prepareUpload while already in UploadWindow returns 200 ready and refreshes window
    Application maintApp;
    ASSERT_TRUE(maintApp.begin(cfg));
    OTAUpdateManager maintMgr;
    setMockMillis(5000);
    maintMgr.begin(maintApp);
    PsychicHttpServer maintServer(80);
    maintMgr.registerRoutes(maintServer);
    const auto* maintPost = findRoute(maintServer, "/api/ota", HTTP_POST);
    ASSERT_NE(maintPost, nullptr);

    setMockMillis(65000);
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"prepareUpload\"}");
        PsychicResponse res;
        EXPECT_EQ(maintPost->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "ready");
        EXPECT_TRUE(doc["otaMaintenanceMode"].as<bool>());
        EXPECT_EQ(stub_esp_restart_count(), 1);
    }
}

TEST_F(OtaUpdateManagerTest, NormalBoot_PullOtaTaskAndCachedInstallHandoff) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // 1. Manifest up-to-date in Normal boot -> returns Idle with zero reboot
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    manager.runUpdateTaskForTesting();
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_EQ(stub_esp_restart_count(), 0);

    // 1b. Newer manifest vetoed by deferral callback on auto-check -> returns Idle with zero reboot
    bool shouldDefer = true;
    manager.setDeferralCheck([](void* ctx) -> bool { return *static_cast<bool*>(ctx); }, &shouldDefer);
    enqueueSignedManifest(buildTestManifestJson("v2.3.4", 2, 654321));
    // Simulate boot auto-check without deferral at tick() time, then deferral active in task
    shouldDefer = false;
    manager.tick(10);
    ASSERT_EQ(manager.getState(), OTAState::Checking);
    shouldDefer = true;
    manager.runUpdateTaskForTesting();
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_EQ(stub_esp_restart_count(), 0);
    manager.setDeferralCheck(nullptr, nullptr);

    // 2. Newer manifest available -> Normal boot arms PullUpdate and restarts (no flash write)
    enqueueSignedManifest(buildTestManifestJson("v2.3.4", 2, 654321));
    manager.runUpdateTaskForTesting();
    EXPECT_EQ(stub_esp_restart_count(), 1);

    OtaBootState::simulateRebootKeepRtcForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    const auto& latched1 = OtaBootState::latchEarly();
    EXPECT_TRUE(latched1.isOtaMaintenance());
    EXPECT_EQ(latched1.intent, OtaBootIntent::PullUpdate);
    EXPECT_STREQ(latched1.channel, "stable");
    EXPECT_STREQ(latched1.expectedVersion, "v2.3.4");

    // 3. Cached install via POST /api/ota {"action":"install"} after check returns 202 + restarts
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_POWERON);
    stub_reset_esp_restart_count();

    Application app2;
    ASSERT_TRUE(app2.begin(cfg));
    OTAUpdateManager mgr2;
    mgr2.begin(app2);
    PsychicHttpServer server(80);
    mgr2.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(checkRoute, nullptr);
    ASSERT_NE(postRoute, nullptr);

    enqueueSignedManifest(buildTestManifestJson("v3.0.0", 3, 700000));
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        ASSERT_TRUE(mgr2.hasUpdateAvailable());
    }
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"install\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 202);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "rebooting_for_ota");
        EXPECT_EQ(stub_esp_restart_count(), 1);
    }

    OtaBootState::simulateRebootKeepRtcForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    const auto& latched2 = OtaBootState::latchEarly();
    EXPECT_TRUE(latched2.isOtaMaintenance());
    EXPECT_EQ(latched2.intent, OtaBootIntent::PullUpdate);
    EXPECT_STREQ(latched2.expectedVersion, "v3.0.0");
}

TEST_F(OtaUpdateManagerTest, MaintenanceBoot_MarkAppValidSuppressedAndStatusExposed) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    // Seed Active schema and elevated stored sec_ver — markAppValid() in maintenance
    // must neither rollback nor snapshot Active -> Golden.
    app.getConfigManager().getManifest().updateActive("ota", 6);
    app.getConfigManager().getManifest().updateGolden("ota", 0);
    Preferences prefs;
    ASSERT_TRUE(prefs.begin("ota_security", false));
    prefs.putUInt("sec_ver", static_cast<uint32_t>(SECURITY_VERSION) + 5u);
    prefs.end();

    setMockMillis(1000);
    manager.begin(app);
    manager.markAppValid();
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
    EXPECT_EQ(app.getConfigManager().getManifest().getGoldenVersion("ota"), 0);
    EXPECT_EQ(stub_esp_restart_count(), 0);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
    ASSERT_NE(getRoute, nullptr);

    // At t = 21000 ms (20s elapsed since 1000 ms), 100 s remain in UploadWindow
    setMockMillis(21000);
    MockOtaHttpRequest req("/api/ota", HTTP_GET);
    PsychicResponse res;
    EXPECT_EQ(getRoute->handler(&req, &res), ESP_OK);
    ASSERT_EQ(res.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
    EXPECT_TRUE(doc["otaMaintenanceMode"].as<bool>());
    EXPECT_STREQ(doc["otaBootIntent"] | "", "upload");
    EXPECT_EQ(doc["uploadWindowRemainingSec"].as<uint32_t>(), 100u);
}

TEST_F(OtaUpdateManagerTest, MaintenanceBoot_WifiTimeoutUploadTimeoutAndPullErrorsPersistOutcome) {
    // 1. PullUpdate 45s Wi-Fi timeout -> writes WifiTimeout + esp_restart()
    {
        enterMaintenancePullUpdateForTest("stable", "v1.2.0");
        Application app;
        FrameworkConfig cfg;
        cfg.otaManifestUrl = "https://example.com/manifest.json";
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));

        OTAUpdateManager pullMgr;
        setMockMillis(1000);
        pullMgr.begin(app);
        pullMgr.setWifiConnectedOverrideForTesting(true, false);

        pullMgr.tick(45999);
        EXPECT_EQ(stub_esp_restart_count(), 0);

        pullMgr.tick(46000);
        EXPECT_EQ(stub_esp_restart_count(), 1);

        stub_set_reset_reason(ESP_RST_SW);
        OtaBootOutcome outcome = OtaBootOutcome::None;
        int16_t errCode = 0;
        char msg[80] = {};
        ASSERT_TRUE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
        EXPECT_EQ(outcome, OtaBootOutcome::WifiTimeout);
        EXPECT_STREQ(msg, "OTA boot: Wi-Fi connection timed out");
    }

    // 2. UploadWindow 120s idle timeout -> writes UploadTimeout + esp_restart()
    {
        stub_reset_esp_restart_count();
        enterMaintenanceUploadWindowForTest();
        Application app;
        FrameworkConfig cfg;
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));

        OTAUpdateManager uploadMgr;
        setMockMillis(2000);
        uploadMgr.begin(app);

        uploadMgr.tick(121999);
        EXPECT_EQ(stub_esp_restart_count(), 0);

        uploadMgr.tick(122000);
        EXPECT_EQ(stub_esp_restart_count(), 1);

        stub_set_reset_reason(ESP_RST_SW);
        OtaBootOutcome outcome = OtaBootOutcome::None;
        int16_t errCode = 0;
        char msg[80] = {};
        ASSERT_TRUE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
        EXPECT_EQ(outcome, OtaBootOutcome::UploadTimeout);
        EXPECT_STREQ(msg, "OTA upload window expired without upload");
    }

    // 3. PullUpdate error in performUpdateTask() -> writes Failed + esp_restart(), consumed in Normal begin()
    {
        stub_reset_esp_restart_count();
        enterMaintenancePullUpdateForTest("stable", "v1.2.0");
        Application app;
        FrameworkConfig cfg;
        cfg.otaManifestUrl = "https://example.com/manifest.json";
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));

        OTAUpdateManager pullErrMgr;
        pullErrMgr.begin(app);
        HTTPClient::enqueueMockResponse("https://example.com/manifest.json", {500, "", "", -1, true});
        pullErrMgr.runUpdateTaskForTesting();
        EXPECT_EQ(stub_esp_restart_count(), 1);

        // Simulate SW reboot back into Normal boot
        OtaBootState::simulateRebootKeepRtcForTesting();
        stub_set_reset_reason(ESP_RST_SW);
        Application normalApp;
        ASSERT_FALSE(normalApp.isOtaMaintenanceBoot());
        ASSERT_TRUE(normalApp.begin(cfg));

        OTAUpdateManager normalMgr;
        normalMgr.begin(normalApp);
        EXPECT_EQ(normalMgr.getState(), OTAState::Error);
        ASSERT_NE(normalMgr.getLastOtaError(), nullptr);
        EXPECT_STREQ(normalMgr.getLastOtaError(), "Manifest fetch/verify failed for all URLs");

        PsychicHttpServer server(80);
        normalMgr.registerRoutes(server);
        const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
        ASSERT_NE(getRoute, nullptr);
        MockOtaHttpRequest req("/api/ota", HTTP_GET);
        PsychicResponse res;
        EXPECT_EQ(getRoute->handler(&req, &res), ESP_OK);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_FALSE(doc["otaMaintenanceMode"].as<bool>());
        EXPECT_STREQ(doc["otaBootIntent"] | "", "none");
        EXPECT_EQ(doc["uploadWindowRemainingSec"].as<uint32_t>(), 0u);
        EXPECT_STREQ(doc["lastError"] | "", "Manifest fetch/verify failed for all URLs");

        // Outcome consumption is strictly one-shot: a subsequent begin() stays Idle
        OTAUpdateManager secondMgr;
        secondMgr.begin(normalApp);
        EXPECT_EQ(secondMgr.getState(), OTAState::Idle);
        EXPECT_EQ(secondMgr.getLastOtaError(), nullptr);
    }

    // 4. UploadWindow missing-signature failure writes Failed OtaBootResult + esp_restart()
    {
        stub_reset_esp_restart_count();
        enterMaintenanceUploadWindowForTest();
        Application app;
        FrameworkConfig cfg;
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));

        OTAUpdateManager upFailMgr;
        upFailMgr.begin(app);
        Update.resetMockState();
        MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 64);
        uint8_t bin[16] = {0xE9, 0x01, 0x02};
        EXPECT_EQ(upFailMgr.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
        EXPECT_EQ(Update.beginCalls, 0);
        EXPECT_EQ(Update.writeCalls, 0);
        PsychicResponse res;
        EXPECT_EQ(upFailMgr.finaliseSignedUpload(&res), ESP_FAIL);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);
        EXPECT_EQ(stub_esp_restart_count(), 1);

        stub_set_reset_reason(ESP_RST_SW);
        OtaBootOutcome outcome = OtaBootOutcome::None;
        int16_t errCode = 0;
        char msg[80] = {};
        ASSERT_TRUE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
        EXPECT_EQ(outcome, OtaBootOutcome::Failed);
        EXPECT_EQ(errCode, 400);
        EXPECT_STREQ(msg, "Signature file required");
    }
}

TEST_F(OtaUpdateManagerTest, RegisterMCPTools_UsesStaticRawSchemasAndValidTriggerSchema) {
    MCPToolRegistry mcpRegistry;
    manager.registerMCPTools(mcpRegistry);

    const MCPToolEntry* statusTool  = mcpRegistry.findTool("ota_get_status");
    const MCPToolEntry* checkTool   = mcpRegistry.findTool("ota_check_now");
    const MCPToolEntry* triggerTool = mcpRegistry.findTool("ota_trigger_update");

    ASSERT_NE(statusTool, nullptr);
    ASSERT_NE(checkTool, nullptr);
    ASSERT_NE(triggerTool, nullptr);

    EXPECT_FALSE(statusTool->mutatesState);
    EXPECT_TRUE(checkTool->mutatesState);
    EXPECT_TRUE(triggerTool->mutatesState);

    for (const MCPToolEntry* tool : {statusTool, checkTool, triggerTool}) {
        EXPECT_NE(tool->rawSchemaJson, nullptr);
        EXPECT_TRUE(tool->legacySchemaJson.empty());
        EXPECT_STREQ(tool->getSchemaJson(), tool->rawSchemaJson);

        JsonDocument schemaDoc;
        DeserializationError err = deserializeJson(schemaDoc, tool->rawSchemaJson);
        ASSERT_FALSE(err) << "Invalid JSON schema for " << tool->name;
        EXPECT_STREQ(schemaDoc["type"] | "", "object");
    }

    JsonDocument triggerSchemaDoc;
    DeserializationError trigErr = deserializeJson(triggerSchemaDoc, triggerTool->rawSchemaJson);
    ASSERT_FALSE(trigErr);
    EXPECT_STREQ(triggerSchemaDoc["type"] | "", "object");
    EXPECT_TRUE(triggerSchemaDoc["properties"]["version"].is<JsonObjectConst>());
    EXPECT_STREQ(triggerSchemaDoc["properties"]["version"]["type"] | "", "string");
}

TEST_F(OtaUpdateManagerTest, ManifestFetch_RedirectAndHttp10Close_DoesNotDangleClient) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    const std::string manifestJson = buildTestManifestJson("v9.9.9", 1, 500000);
    // All mock responses default to connected() == false (HTTP/1.0 Connection: close),
    // verifying both redirect client replacement and function return never dangle _client.
    HTTPClient::enqueueMockResponse(
        "https://example.com/manifest.json",
        {HTTP_CODE_FOUND, "", "https://cdn.example.com/manifest.json", -1, true});
    HTTPClient::enqueueMockResponse(
        "https://cdn.example.com/manifest.json",
        {HTTP_CODE_OK, manifestJson, "", -1, true});
    HTTPClient::enqueueMockResponse(
        "https://example.com/manifest.json.sig",
        {HTTP_CODE_OK, std::string(256, '\xAA'), "", -1, true});

    EXPECT_TRUE(manager.checkForUpdate());
    AvailableUpdateInfo info{};
    EXPECT_TRUE(manager.getAvailableUpdateInfo(info));
    EXPECT_TRUE(info.updateAvailable);
    EXPECT_STREQ(info.version, "v9.9.9");
    EXPECT_EQ(HTTPClient::mockRequestedUrls().size(), 3u);
}

TEST_F(OtaUpdateManagerTest, IsUploadStallTimedOut_SignedDiffAndWraparound) {
    // Concurrent httpd chunk strictly newer than tick() currentMillis must NOT underflow
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(930500u, 930752u));
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(1000u, 1001u));
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(1000u, 1000u));

    // Exact boundary at 30000 ms
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(30999u, 1000u));
    EXPECT_TRUE(OTAUpdateManager::isUploadStallTimedOut(31000u, 1000u));

    // uint32_t wraparound: lastChunkMs just after wrap, currentMillis just before wrap (ahead by 32 ms)
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(0xFFFFFFF0u, 0x00000010u));
    // uint32_t wraparound: currentMillis wrapped 29999 ms vs 30000 ms after lastChunkMs
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(20000u, 0xFFFFD8F1u)); // 20000 - (-9999) = 29999
    EXPECT_TRUE(OTAUpdateManager::isUploadStallTimedOut(20000u, 0xFFFFD8F0u));  // 20000 - (-10000) = 30000
    EXPECT_FALSE(OTAUpdateManager::isUploadStallTimedOut(0x00000100u, 0xFFFFFF00u)); // 512 ms elapsed
}

TEST_F(OtaUpdateManagerTest, ManualUpload_TickWithStaleCurrentMillis_DoesNotAbortUpload) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 2048,
                           "multipart/form-data; boundary=----Issue336Run3");
    uint8_t binChunk1[16] = {0xE9, 0x01, 0x02, 0x03};
    uint8_t binChunk2[16] = {0x10, 0x11, 0x12, 0x13};
    uint8_t sig[256];
    std::memset(sig, 0xAA, sizeof(sig));

    // Reproduce Issue #336 Run 3 tick() wraparound race with PR-360 .sig-first ordering
    setMockMillis(930500u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, binChunk1, sizeof(binChunk1), false), ESP_OK);

    setMockMillis(930752u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), sizeof(binChunk1), binChunk2, sizeof(binChunk2), true), ESP_OK);

    // tick() sampled currentMillis before httpd bumped _uploadLastChunkMs
    manager.tick(930700u);
    EXPECT_EQ(manager.getState(), OTAState::Downloading);
    EXPECT_EQ(manager.getLastOtaError(), nullptr);

    // Also verify wraparound race does not abort
    setMockMillis(0x00000010u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), sizeof(binChunk1) + sizeof(binChunk2),
                                         binChunk2, sizeof(binChunk2), true), ESP_OK);
    manager.tick(0xFFFFFFF0u);
    EXPECT_EQ(manager.getState(), OTAState::Downloading);

    // Finalise cleanly
    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_OK);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 200);
    EXPECT_EQ(manager.getState(), OTAState::Complete);
}

TEST_F(OtaUpdateManagerTest, ManualUpload_RealStallTimeout_TrailingSigDoesNotResetSessionOrWipeError) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 2048,
                           "multipart/form-data; boundary=----StallReq1");
    uint8_t binChunk1[16] = {0xE9, 0x01, 0x02, 0x03};
    uint8_t binChunk2[16] = {0xAA, 0xBB, 0xCC, 0xDD};
    uint8_t sig[256];
    std::memset(sig, 0x55, sizeof(sig));

    setMockMillis(1000u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, binChunk1, sizeof(binChunk1), false), ESP_OK);
    EXPECT_EQ(manager.getState(), OTAState::Downloading);

    // Real 30s stall timeout fires in tick()
    manager.tick(31000u);
    EXPECT_EQ(manager.getState(), OTAState::Error);
    ASSERT_NE(manager.getLastOtaError(), nullptr);
    EXPECT_STREQ(manager.getLastOtaError(), "Upload timed out");

    // Trailing .bin continuation and trailing .sig part (index == 0) arrive on the same request
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), sizeof(binChunk1), binChunk2, sizeof(binChunk2), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin.sig"), 0, sig, sizeof(sig), true), ESP_OK);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_FAIL);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 408);
    EXPECT_NE(std::get<2>(resp.sentResponses[0]).find("Upload timed out"), std::string::npos);
    EXPECT_EQ(std::get<2>(resp.sentResponses[0]).find("No firmware binary received"), std::string::npos);
    EXPECT_EQ(manager.getState(), OTAState::Error);
}

TEST_F(OtaUpdateManagerTest, ManualUpload_AbandonedDeadTcpTimeout_NewUploadWithSigFirstSucceeds) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // 1. First upload stalls and TCP drops (finaliseSignedUpload is NEVER called)
    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 2048,
                           "multipart/form-data; boundary=----DeadTcpA");
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};
    uint8_t sig[256];
    std::memset(sig, 0x77, sizeof(sig));

    setMockMillis(5000u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), false), ESP_OK);
    manager.tick(35000u);
    EXPECT_EQ(manager.getState(), OTAState::Error);

    // 2a. Retry reusing the same stack PsychicRequest address with a new multipart boundary (.sig first, like ota.js)
    req.setContentType("multipart/form-data; boundary=----FreshUploadB");
    setMockMillis(36000u);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);

    PsychicResponse respA;
    EXPECT_EQ(manager.finaliseSignedUpload(&respA), ESP_OK);
    ASSERT_EQ(respA.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(respA.sentResponses[0]), 200);
    EXPECT_EQ(manager.getState(), OTAState::Complete);

    // 2b. Also verify a distinct PsychicRequest instance after an abandoned timeout
    OTAUpdateManager manager2;
    manager2.begin(app);
    MockOtaHttpRequest reqOld("/api/ota/upload", HTTP_POST, "", 2048,
                              "multipart/form-data; boundary=----DeadTcpC");
    setMockMillis(1000u);
    EXPECT_EQ(manager2.handleSignedUpload(&reqOld, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager2.handleSignedUpload(&reqOld, String("firmware.bin"), 0, bin, sizeof(bin), false), ESP_OK);
    manager2.tick(31000u);
    EXPECT_EQ(manager2.getState(), OTAState::Error);

    MockOtaHttpRequest reqNew("/api/ota/upload", HTTP_POST, "", 2048,
                              "multipart/form-data; boundary=----FreshUploadD");
    setMockMillis(32000u);
    EXPECT_EQ(manager2.handleSignedUpload(&reqNew, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager2.handleSignedUpload(&reqNew, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);

    PsychicResponse respB;
    EXPECT_EQ(manager2.finaliseSignedUpload(&respB), ESP_OK);
    ASSERT_EQ(respB.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(respB.sentResponses[0]), 200);
    EXPECT_EQ(manager2.getState(), OTAState::Complete);
}

TEST_F(OtaUpdateManagerTest, NormalBoot_CachedInstallRejected403_PreservesAvailableUpdate) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    const auto* postRoute  = findRoute(server, "/api/ota", HTTP_POST);
    const auto* getRoute   = findRoute(server, "/api/ota", HTTP_GET);
    ASSERT_NE(checkRoute, nullptr);
    ASSERT_NE(postRoute, nullptr);
    ASSERT_NE(getRoute, nullptr);

    // 1. Seed cached _availableUpdate via POST /api/ota/check
    enqueueSignedManifest(buildTestManifestJson("v3.1.0", 3, 700000));
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        ASSERT_TRUE(manager.hasUpdateAvailable());
    }

    // 2. Disable updates
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST,
                               "{\"action\":\"setUpdatesEnabled\",\"updatesEnabled\":false}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
    }

    // 3. Invoke POST /api/ota {"action":"install"} -> 403, zero esp_restart(), availability preserved
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"install\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 403);
        EXPECT_NE(std::get<2>(res.sentResponses[0]).find("Firmware updates disabled"), std::string::npos);
        EXPECT_EQ(stub_esp_restart_count(), 0);
    }

    EXPECT_TRUE(manager.hasUpdateAvailable());
    AvailableUpdateInfo info{};
    EXPECT_TRUE(manager.getAvailableUpdateInfo(info));
    EXPECT_TRUE(info.updateAvailable);
    EXPECT_STREQ(info.version, "v3.1.0");
    EXPECT_STREQ(info.channel, "stable");

    // 4. GET /api/ota still reports update_available == true
    {
        MockOtaHttpRequest req("/api/ota", HTTP_GET);
        PsychicResponse res;
        EXPECT_EQ(getRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v3.1.0");
    }
}

// ---------------------------------------------------------------------------
// Issue #344 Tests: Offload checkForUpdate() to 16 KB DRAM ota_worker task
// ---------------------------------------------------------------------------

namespace {

/// Enables real FreeRTOS worker threads and blocking binary semaphores strictly
/// around OTAUpdateManager::begin(), exercising the production otaTaskLoop() and
/// _checkDoneSem paths without #ifdef UNIT_TEST wait/notify shims.
struct ScopedRealOtaWorker {
    OTAUpdateManager& mgr;
    ScopedRealOtaWorker(OTAUpdateManager& managerRef,
                        Application& app,
                        uint32_t checkTimeoutMs = OTA_CHECK_TIMEOUT_MS)
        : mgr(managerRef) {
        struct FlagReset {
            ~FlagReset() {
                stub_set_blocking_binary_semaphores(false);
                stub_set_real_worker_tasks(false);
            }
        } resetFlags;
        stub_set_real_worker_tasks(true);
        stub_set_blocking_binary_semaphores(true);
        mgr.begin(app);
        mgr.setInlineCheckForTesting(false);
        mgr.setCheckTimeoutMsForTesting(checkTimeoutMs);
    }
    ~ScopedRealOtaWorker() {
        mgr.setInlineCheckForTesting(true);
    }
};

struct ScopedMockResponderReset {
    ~ScopedMockResponderReset() {
        HTTPClient::setMockResponder(nullptr, nullptr);
    }
};

struct ScopedCurrentTaskHandle {
    explicit ScopedCurrentTaskHandle(TaskHandle_t handle) {
        stub_set_current_task_handle(handle);
    }
    ~ScopedCurrentTaskHandle() {
        stub_set_current_task_handle(nullptr);
    }
};

template <typename ResponderStateT>
struct ScopedResponderRelease {
    ResponderStateT& state;
    explicit ScopedResponderRelease(ResponderStateT& s) : state(s) {}
    ~ScopedResponderRelease() {
        std::lock_guard<std::mutex> lock(state.mtx);
        state.hold = false;
        state.cv.notify_all();
    }
};

struct ScopedFlagSet {
    std::atomic<bool>& flag;
    explicit ScopedFlagSet(std::atomic<bool>& f) : flag(f) {}
    ~ScopedFlagSet() {
        flag.store(true);
    }
};

struct ScopedThreadJoiner {
    std::vector<std::thread> threads;
    template <typename Fn>
    void spawn(Fn&& fn) {
        threads.emplace_back(std::forward<Fn>(fn));
    }
    void joinAll() {
        for (auto& t : threads) {
            if (t.joinable()) {
                t.join();
            }
        }
        threads.clear();
    }
    ~ScopedThreadJoiner() {
        joinAll();
    }
};

} // namespace

TEST_F(OtaUpdateManagerTest, CheckForUpdate_NullWorker_FailsClosedForDirectRestAndMcp) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // Simulate ota_worker creation failure in begin()
    manager.setTaskHandleForTesting(nullptr);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    ASSERT_NE(checkRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    manager.registerMCPTools(mcpRegistry);
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(checkTool, nullptr);

    enqueueSignedManifest(buildTestManifestJson("v9.9.9", 1, 500000));

    // 1. Direct C++ call fails closed without issuing HTTP/TLS requests
    EXPECT_FALSE(manager.checkForUpdate());
    EXPECT_EQ(manager.getState(), OTAState::Error);
    ASSERT_NE(manager.getLastOtaError(), nullptr);
    EXPECT_STREQ(manager.getLastOtaError(), "OTA worker task unavailable");
    EXPECT_FALSE(manager.isWorkerBusyForTesting());
    EXPECT_TRUE(HTTPClient::mockRequestedUrls().empty());

    // 2. REST POST /api/ota/check returns HTTP 500 and never runs TLS on httpd
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 500);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "error");
        EXPECT_FALSE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["error"] | "", "OTA worker task unavailable");
        EXPECT_TRUE(HTTPClient::mockRequestedUrls().empty());
    }

    // 3. MCP ota_check_now returns structured error and never runs TLS on httpd/loopTask
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_FALSE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["error"] | "", "OTA worker task unavailable");
        EXPECT_TRUE(rObj["isError"].as<bool>());
        EXPECT_TRUE(HTTPClient::mockRequestedUrls().empty());
    }
}

TEST_F(OtaUpdateManagerTest, CheckForUpdate_OffloadsToWorkerThread_ForDirectRestAndMcp) {
    struct ResponderState {
        std::mutex mtx;
        std::string version = "v2.1.0";
        std::vector<std::thread::id> callerThreadIds;
        std::vector<TaskHandle_t> callerTaskHandles;
    } rState;
    ScopedMockResponderReset responderReset;

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl     = "https://example.com/manifest.json";
    cfg.otaPublicKey       = kTestPemKey;
    cfg.otaReleaseNotesUrl = "https://example.com/releases/tag/{version}";
    ASSERT_TRUE(app.begin(cfg));

    OTAUpdateManager workerMgr;
    ScopedRealOtaWorker realWorker(workerMgr, app, 5000);

    // Verify manual checks on ota_worker still bypass consumer deferral veto callback
    int deferralCalls = 0;
    workerMgr.setDeferralCheck([](void* ctx) -> bool {
        (*static_cast<int*>(ctx))++;
        return true;
    }, &deferralCalls);

    PsychicHttpServer server(80);
    workerMgr.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    ASSERT_NE(checkRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    workerMgr.registerMCPTools(mcpRegistry);
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(checkTool, nullptr);

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* st = static_cast<ResponderState*>(ctx);
        std::lock_guard<std::mutex> lock(st->mtx);
        st->callerThreadIds.push_back(std::this_thread::get_id());
        st->callerTaskHandles.push_back(xTaskGetCurrentTaskHandle());
        if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".sig") == 0) {
            return {200, std::string(256, '\xAA'), "", -1, true};
        }
        return {200, buildTestManifestJson(st->version.c_str(), 2, 654321), "", -1, true};
    }, &rState);

    const std::thread::id mainThreadId = std::this_thread::get_id();
    const TaskHandle_t expectedWorkerHandle = workerMgr.getTaskHandleForTesting();
    ASSERT_NE(expectedWorkerHandle, nullptr);

    // 1. Direct checkForUpdate() dispatches to real ota_worker thread
    EXPECT_TRUE(workerMgr.checkForUpdate());
    AvailableUpdateInfo info{};
    EXPECT_TRUE(workerMgr.getAvailableUpdateInfo(info));
    EXPECT_STREQ(info.version, "v2.1.0");
    EXPECT_EQ(workerMgr.getState(), OTAState::Idle);
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());

    // 2. REST POST /api/ota/check dispatches to real ota_worker thread
    {
        std::lock_guard<std::mutex> lock(rState.mtx);
        rState.version = "v2.2.0";
    }
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v2.2.0");
    }

    // 3. MCP ota_check_now dispatches to real ota_worker thread
    {
        std::lock_guard<std::mutex> lock(rState.mtx);
        rState.version = "v2.3.0";
    }
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_TRUE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["latest_version"] | "", "v2.3.0");
        EXPECT_TRUE(rObj["error"].isNull());
        EXPECT_TRUE(rObj["isError"].isNull());
    }

    {
        std::lock_guard<std::mutex> lock(rState.mtx);
        ASSERT_EQ(rState.callerThreadIds.size(), 6u);
        const std::thread::id workerThreadId = rState.callerThreadIds[0];
        EXPECT_NE(workerThreadId, mainThreadId);
        for (size_t i = 0; i < rState.callerThreadIds.size(); ++i) {
            EXPECT_EQ(rState.callerThreadIds[i], workerThreadId);
            EXPECT_NE(rState.callerThreadIds[i], mainThreadId);
            EXPECT_EQ(rState.callerTaskHandles[i], expectedWorkerHandle);
        }
    }

    // 4. Calling checkForUpdate() while already on ota_worker executes inline without self-deadlock
    {
        std::lock_guard<std::mutex> lock(rState.mtx);
        rState.version = "v2.4.0";
        rState.callerThreadIds.clear();
        rState.callerTaskHandles.clear();
    }
    {
        ScopedCurrentTaskHandle currentWorker(expectedWorkerHandle);
        EXPECT_TRUE(workerMgr.checkForUpdate());
    }
    EXPECT_TRUE(workerMgr.getAvailableUpdateInfo(info));
    EXPECT_STREQ(info.version, "v2.4.0");
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());
    EXPECT_EQ(deferralCalls, 0);
}

TEST_F(OtaUpdateManagerTest, CheckForUpdate_ConcurrentBusyAndToctou_MapsTo409AndMcpBusy) {
    struct BlockingResponder {
        std::mutex mtx;
        std::condition_variable cv;
        bool hold = true;
        bool entered = false;
        uint32_t delayMs = 0;
    } blk;
    ScopedMockResponderReset responderReset;

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    OTAUpdateManager workerMgr;
    ScopedRealOtaWorker realWorker(workerMgr, app, 5000);

    PsychicHttpServer server(80);
    workerMgr.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    ASSERT_NE(checkRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    workerMgr.registerMCPTools(mcpRegistry);
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(checkTool, nullptr);

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* b = static_cast<BlockingResponder*>(ctx);
        if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".sig") == 0) {
            return {200, std::string(256, '\xAA'), "", -1, true};
        }
        uint32_t sleepMs = 0;
        {
            std::unique_lock<std::mutex> lock(b->mtx);
            b->entered = true;
            b->cv.notify_all();
            b->cv.wait(lock, [b] { return !b->hold; });
            sleepMs = b->delayMs;
        }
        if (sleepMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }
        return {200, buildTestManifestJson("v2.5.0", 2, 654321), "", -1, true};
    }, &blk);

    // 1. Launch first check and wait until ota_worker is actively in fetchAndVerifyManifest_()
    int firstStatusCode = 0;
    std::string firstBody;
    {
        ScopedThreadJoiner firstCaller;
        ScopedResponderRelease<BlockingResponder> releaseGuard(blk);

        firstCaller.spawn([&]() {
            MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
            PsychicResponse res;
            checkRoute->handler(&req, &res);
            if (!res.sentResponses.empty()) {
                firstStatusCode = std::get<0>(res.sentResponses[0]);
                firstBody       = std::get<2>(res.sentResponses[0]);
            }
        });

        {
            std::unique_lock<std::mutex> lock(blk.mtx);
            ASSERT_TRUE(blk.cv.wait_for(lock, std::chrono::milliseconds(2000), [&] { return blk.entered; }));
        }

        // While first check is running on ota_worker:
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());
        EXPECT_EQ(workerMgr.getState(), OTAState::Checking);

        // Concurrent REST /api/ota/check -> HTTP 409
        {
            MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
            PsychicResponse res;
            EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
            ASSERT_EQ(res.sentResponses.size(), 1u);
            EXPECT_EQ(std::get<0>(res.sentResponses[0]), 409);
        }

        // Concurrent MCP ota_check_now -> busy error JSON
        {
            JsonDocument pDoc, rDoc;
            JsonObject pObj = pDoc.to<JsonObject>();
            JsonObject rObj = rDoc.to<JsonObject>();
            checkTool->handler(checkTool->context, pObj, rObj);
            EXPECT_FALSE(rObj["update_available"].as<bool>());
            EXPECT_STREQ(rObj["latest_version"] | "", "");
            EXPECT_STREQ(rObj["error"] | "", "OTA pipeline is busy");
            EXPECT_TRUE(rObj["isError"].as<bool>());
        }

        // Concurrent direct checkForUpdate() and performUpdate() -> rejected without clobbering
        EXPECT_FALSE(workerMgr.checkForUpdate());
        workerMgr.performUpdate();
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());
        EXPECT_EQ(workerMgr.getState(), OTAState::Checking);
    }

    EXPECT_EQ(firstStatusCode, 200);
    JsonDocument firstDoc;
    ASSERT_EQ(deserializeJson(firstDoc, firstBody), DeserializationError::Ok);
    EXPECT_TRUE(firstDoc["update_available"].as<bool>());
    EXPECT_STREQ(firstDoc["available_version"] | "", "v2.5.0");
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());
    EXPECT_EQ(workerMgr.getState(), OTAState::Idle);

    // 2. TOCTOU race stress test: simultaneous HTTP /api/ota/check + MCP ota_check_now
    //    must NEVER produce a false-negative HTTP 200 {update_available: false}.
    {
        std::lock_guard<std::mutex> lock(blk.mtx);
        blk.hold    = false;
        blk.delayMs = 5;
        blk.cv.notify_all();
    }
    std::atomic<bool> raceInvariantOk{true};
    for (int iter = 0; iter < 12; ++iter) {
        ScopedThreadJoiner raceThreads;
        raceThreads.spawn([&]() {
            MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
            PsychicResponse res;
            if (checkRoute->handler(&req, &res) != ESP_OK || res.sentResponses.size() != 1u) {
                raceInvariantOk.store(false);
                return;
            }
            int code = std::get<0>(res.sentResponses[0]);
            JsonDocument d;
            if (deserializeJson(d, std::get<2>(res.sentResponses[0])) != DeserializationError::Ok) {
                raceInvariantOk.store(false);
                return;
            }
            if (code == 200) {
                if (!d["update_available"].as<bool>()) {
                    raceInvariantOk.store(false);
                }
            } else if (code != 409) {
                raceInvariantOk.store(false);
            }
        });
        raceThreads.spawn([&]() {
            JsonDocument pDoc, rDoc;
            JsonObject pObj = pDoc.to<JsonObject>();
            JsonObject rObj = rDoc.to<JsonObject>();
            checkTool->handler(checkTool->context, pObj, rObj);
            if (!rObj["update_available"].as<bool>()) {
                if (std::string(rObj["error"] | "") != "OTA pipeline is busy" ||
                    !rObj["isError"].as<bool>()) {
                    raceInvariantOk.store(false);
                }
            }
        });
    }
    EXPECT_TRUE(raceInvariantOk.load());
}

TEST_F(OtaUpdateManagerTest, CheckForUpdate_TimeoutLatchesBusyAndChecking_LateCompletionUpdatesState) {
    struct TimeoutResponder {
        std::mutex mtx;
        std::condition_variable cv;
        bool hold = true;
        bool entered = false;
        int statusCode = 200;
        std::string version = "v0.0.0";
    } tState;
    ScopedMockResponderReset responderReset;

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    OTAUpdateManager workerMgr;
    ScopedRealOtaWorker realWorker(workerMgr, app, 40);
    ScopedResponderRelease<TimeoutResponder> releaseGuard(tState);

    PsychicHttpServer server(80);
    workerMgr.registerRoutes(server);
    const auto* checkRoute = findRoute(server, "/api/ota/check", HTTP_POST);
    ASSERT_NE(checkRoute, nullptr);

    MCPToolRegistry mcpRegistry;
    workerMgr.registerMCPTools(mcpRegistry);
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(checkTool, nullptr);

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* s = static_cast<TimeoutResponder*>(ctx);
        if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".sig") == 0) {
            return {200, std::string(256, '\xAA'), "", -1, true};
        }
        int code = 200;
        std::string ver;
        {
            std::unique_lock<std::mutex> lock(s->mtx);
            s->entered = true;
            s->cv.notify_all();
            s->cv.wait(lock, [s] { return !s->hold; });
            code = s->statusCode;
            ver  = s->version;
        }
        if (code != 200) {
            return {code, "", "", -1, true};
        }
        return {200, buildTestManifestJson(ver.c_str(), 2, 654321), "", -1, true};
    }, &tState);

    auto waitWorkerIdle = [&]() -> bool {
        for (int i = 0; i < 400 && workerMgr.isWorkerBusyForTesting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return !workerMgr.isWorkerBusyForTesting();
    };

    // Subcase A: POST /api/ota/check times out -> HTTP 500, busy + Checking latched,
    //            then late up-to-date completion clears timeout error and returns to Idle.
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 500);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["status"] | "", "error");
        EXPECT_FALSE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["error"] | "", "OTA update check timed out");

        // While worker is still blocked: _workerBusy and Checking remain latched
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());
        EXPECT_EQ(workerMgr.getState(), OTAState::Checking);
        ASSERT_NE(workerMgr.getLastOtaError(), nullptr);
        EXPECT_STREQ(workerMgr.getLastOtaError(), "OTA update check timed out");

        // Subsequent checks must reject as busy (409 / MCP busy), never touch manifestBuf concurrently
        MockOtaHttpRequest busyReq("/api/ota/check", HTTP_POST);
        PsychicResponse busyRes;
        EXPECT_EQ(checkRoute->handler(&busyReq, &busyRes), ESP_OK);
        ASSERT_EQ(busyRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(busyRes.sentResponses[0]), 409);

        // Release worker with up-to-date manifest -> clears stale timeout error
        {
            std::lock_guard<std::mutex> lock(tState.mtx);
            tState.hold = false;
            tState.cv.notify_all();
        }
        ASSERT_TRUE(waitWorkerIdle());
        EXPECT_EQ(workerMgr.getState(), OTAState::Idle);
        EXPECT_EQ(workerMgr.getLastOtaError(), nullptr);
        EXPECT_FALSE(workerMgr.hasUpdateAvailable());
    }

    // Subcase B: MCP ota_check_now times out, then late completion discovers v3.2.0 and clears error.
    {
        std::lock_guard<std::mutex> lock(tState.mtx);
        tState.hold       = true;
        tState.entered    = false;
        tState.statusCode = 200;
        tState.version    = "v3.2.0";
    }
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_FALSE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["error"] | "", "OTA update check timed out");
        EXPECT_TRUE(rObj["isError"].as<bool>());
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());
        EXPECT_EQ(workerMgr.getState(), OTAState::Checking);

        {
            std::lock_guard<std::mutex> lock(tState.mtx);
            tState.hold = false;
            tState.cv.notify_all();
        }
        ASSERT_TRUE(waitWorkerIdle());
        EXPECT_EQ(workerMgr.getState(), OTAState::Idle);
        EXPECT_EQ(workerMgr.getLastOtaError(), nullptr);
        AvailableUpdateInfo info{};
        EXPECT_TRUE(workerMgr.getAvailableUpdateInfo(info));
        EXPECT_STREQ(info.version, "v3.2.0");
    }

    // Subcase C: Timeout followed by late HTTP 500 -> transitions to Error with fetch failure message,
    //            then subsequent check recovers cleanly.
    {
        std::lock_guard<std::mutex> lock(tState.mtx);
        tState.hold       = true;
        tState.entered    = false;
        tState.statusCode = 500;
    }
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 500);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["error"] | "", "OTA update check timed out");

        {
            std::lock_guard<std::mutex> lock(tState.mtx);
            tState.hold = false;
            tState.cv.notify_all();
        }
        ASSERT_TRUE(waitWorkerIdle());
        EXPECT_EQ(workerMgr.getState(), OTAState::Error);
        ASSERT_NE(workerMgr.getLastOtaError(), nullptr);
        EXPECT_STREQ(workerMgr.getLastOtaError(), "Manifest fetch/verify failed for all URLs");
    }

    // Recover cleanly with valid check
    {
        std::lock_guard<std::mutex> lock(tState.mtx);
        tState.hold       = false;
        tState.statusCode = 200;
        tState.version    = "v3.3.0";
    }
    {
        MockOtaHttpRequest req("/api/ota/check", HTTP_POST);
        PsychicResponse res;
        EXPECT_EQ(checkRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_TRUE(doc["update_available"].as<bool>());
        EXPECT_STREQ(doc["available_version"] | "", "v3.3.0");
    }
}

TEST_F(OtaUpdateManagerTest, CheckForUpdate_AtomicStateCommit_NeverExposesHalfCommittedState) {
    struct FailureResponder {
        std::mutex mtx;
        std::condition_variable cv;
        bool hold = true;
        bool entered = false;
    } fState;
    ScopedMockResponderReset responderReset;

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    OTAUpdateManager workerMgr;
    ScopedRealOtaWorker realWorker(workerMgr, app, 5000);

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* s = static_cast<FailureResponder*>(ctx);
        if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".sig") == 0) {
            return {200, std::string(256, '\xAA'), "", -1, true};
        }
        {
            std::unique_lock<std::mutex> lock(s->mtx);
            s->entered = true;
            s->cv.notify_all();
            s->cv.wait(lock, [s] { return !s->hold; });
        }
        return {500, "", "", -1, true};
    }, &fState);

    std::atomic<bool> stopObserver{false};
    std::atomic<bool> invariantViolated{false};
    std::atomic<bool> checkResult{true};

    {
        ScopedThreadJoiner threads;
        ScopedResponderRelease<FailureResponder> releaseGuard(fState);
        ScopedFlagSet stopGuard(stopObserver);

        threads.spawn([&]() {
            checkResult.store(workerMgr.checkForUpdate());
        });

        {
            std::unique_lock<std::mutex> lock(fState.mtx);
            ASSERT_TRUE(fState.cv.wait_for(lock, std::chrono::milliseconds(2000), [&] { return fState.entered; }));
        }

        // Inside fetchAndVerifyManifest_() before returning: _state must remain Checking
        // with _lastOtaError == nullptr and no update exposed.
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());
        EXPECT_EQ(workerMgr.getState(), OTAState::Checking);
        EXPECT_EQ(workerMgr.getLastOtaError(), nullptr);
        EXPECT_FALSE(workerMgr.hasUpdateAvailable());

        threads.spawn([&]() {
            while (!stopObserver.load()) {
                // Read _state before _lastOtaError: commitCheckOutcomeLocked_() stores
                // _lastOtaError BEFORE _state, so observing Error must never see null error.
                const OTAState st = workerMgr.getState();
                if (st == OTAState::Error) {
                    const char* err = workerMgr.getLastOtaError();
                    if (err == nullptr || workerMgr.hasUpdateAvailable()) {
                        invariantViolated.store(true);
                    }
                }
            }
        });

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        {
            std::lock_guard<std::mutex> lock(fState.mtx);
            fState.hold = false;
            fState.cv.notify_all();
        }
        for (int i = 0; i < 400 && workerMgr.isWorkerBusyForTesting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        stopObserver.store(true);
    }

    EXPECT_FALSE(invariantViolated.load());
    EXPECT_FALSE(checkResult.load());
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());
    EXPECT_EQ(workerMgr.getState(), OTAState::Error);
    ASSERT_NE(workerMgr.getLastOtaError(), nullptr);
    EXPECT_STREQ(workerMgr.getLastOtaError(), "Manifest fetch/verify failed for all URLs");
}

TEST_F(OtaUpdateManagerTest, CheckForUpdate_SubTickTimeoutClampsWaitTicks_AndWorkerUpdateWorksOnRealThread) {
    struct SubTickResponder {
        std::mutex mtx;
        std::condition_variable cv;
        bool hold = true;
        int statusCode = 200;
        std::string version = "v4.1.0";
    } sState;
    ScopedMockResponderReset responderReset;

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    // Sub-10ms timeout exercises pdMS_TO_TICKS(5) == 0 -> waitTicks = 1 clamping.
    OTAUpdateManager workerMgr;
    ScopedRealOtaWorker realWorker(workerMgr, app, 5);
    ScopedResponderRelease<SubTickResponder> releaseGuard(sState);

    MCPToolRegistry mcpRegistry;
    workerMgr.registerMCPTools(mcpRegistry);
    const MCPToolEntry* checkTool = mcpRegistry.findTool("ota_check_now");
    ASSERT_NE(checkTool, nullptr);

    HTTPClient::setMockResponder([](const std::string& url, void* ctx) -> HTTPClient::MockHttpResponse {
        auto* s = static_cast<SubTickResponder*>(ctx);
        if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".sig") == 0) {
            return {200, std::string(256, '\xAA'), "", -1, true};
        }
        int code = 200;
        std::string ver;
        {
            std::unique_lock<std::mutex> lock(s->mtx);
            s->cv.wait(lock, [s] { return !s->hold; });
            code = s->statusCode;
            ver  = s->version;
        }
        if (code != 200) {
            return {code, "", "", -1, true};
        }
        return {200, buildTestManifestJson(ver.c_str(), 2, 654321), "", -1, true};
    }, &sState);

    auto waitWorkerIdle = [&]() -> bool {
        for (int i = 0; i < 400 && workerMgr.isWorkerBusyForTesting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return !workerMgr.isWorkerBusyForTesting();
    };

    // 1. Sub-10ms timeout cleanly returns TimedOut and keeps _workerBusy latched until released.
    {
        JsonDocument pDoc, rDoc;
        JsonObject pObj = pDoc.to<JsonObject>();
        JsonObject rObj = rDoc.to<JsonObject>();
        checkTool->handler(checkTool->context, pObj, rObj);
        EXPECT_FALSE(rObj["update_available"].as<bool>());
        EXPECT_STREQ(rObj["error"] | "", "OTA update check timed out");
        EXPECT_TRUE(rObj["isError"].as<bool>());
        EXPECT_TRUE(workerMgr.isWorkerBusyForTesting());

        {
            std::lock_guard<std::mutex> lock(sState.mtx);
            sState.hold = false;
            sState.cv.notify_all();
        }
        ASSERT_TRUE(waitWorkerIdle());
        AvailableUpdateInfo info{};
        EXPECT_TRUE(workerMgr.getAvailableUpdateInfo(info));
        EXPECT_STREQ(info.version, "v4.1.0");
    }

    // 2. performUpdate() executes WorkerOp::Update on the real ota_worker thread and clears _workerBusy.
    {
        std::lock_guard<std::mutex> lock(sState.mtx);
        sState.statusCode = 500;
    }
    workerMgr.performUpdate();
    ASSERT_TRUE(waitWorkerIdle());
    EXPECT_EQ(workerMgr.getState(), OTAState::Error);
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());

    // 3. Subsequent checkForUpdate() recovers cleanly on the same persistent worker thread.
    workerMgr.setCheckTimeoutMsForTesting(5000);
    {
        std::lock_guard<std::mutex> lock(sState.mtx);
        sState.statusCode = 200;
        sState.version    = "v4.2.0";
    }
    EXPECT_TRUE(workerMgr.checkForUpdate());
    EXPECT_EQ(workerMgr.getState(), OTAState::Idle);
    EXPECT_FALSE(workerMgr.isWorkerBusyForTesting());
    AvailableUpdateInfo info{};
    EXPECT_TRUE(workerMgr.getAvailableUpdateInfo(info));
    EXPECT_STREQ(info.version, "v4.2.0");
}

TEST_F(OtaUpdateManagerTest, WorkerOpUpdate_ClearsWorkerBusyOnEarlyAndErrorExits) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey   = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    // 1. updatesEnabled = false early return in performUpdateTask() clears _workerBusy
    {
        JsonDocument cfgDoc;
        cfgDoc["updatesEnabled"] = false;
        manager.applyConfig(cfgDoc.as<JsonObject>());

        manager.performUpdate();
        EXPECT_TRUE(manager.isWorkerBusyForTesting());
        manager.runPendingWorkerOpForTesting();
        EXPECT_EQ(manager.getState(), OTAState::Error);
        EXPECT_FALSE(manager.isWorkerBusyForTesting());
    }

    // 2. Manifest fetch failure in performUpdateTask() clears _workerBusy
    {
        JsonDocument cfgDoc;
        cfgDoc["updatesEnabled"] = true;
        manager.applyConfig(cfgDoc.as<JsonObject>());

        HTTPClient::enqueueMockResponse("https://example.com/manifest.json", {500, "", "", -1, true});
        manager.performUpdate();
        EXPECT_TRUE(manager.isWorkerBusyForTesting());
        manager.runPendingWorkerOpForTesting();
        EXPECT_EQ(manager.getState(), OTAState::Error);
        EXPECT_FALSE(manager.isWorkerBusyForTesting());
    }

    // 3. Subsequent checkForUpdate() works cleanly without busy deadlock
    enqueueSignedManifest(buildTestManifestJson("v3.4.0", 2, 654321));
    EXPECT_TRUE(manager.checkForUpdate());
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_FALSE(manager.isWorkerBusyForTesting());
    AvailableUpdateInfo info{};
    EXPECT_TRUE(manager.getAvailableUpdateInfo(info));
    EXPECT_STREQ(info.version, "v3.4.0");
}

// ---------------------------------------------------------------------------
// PR-355 Tests: Predecessor-verified rollback, sync 409/500 ordering,
//               abort scrub, and preserved maintenance-boot error (Option A)
// ---------------------------------------------------------------------------

namespace {

void seedMatchingRollbackPredecessor(OTAUpdateManager& mgr,
                                     const char* projectName = "esp32-app-foundation",
                                     const char* version = "1.0.0",
                                     uint8_t shaByte = 0x5A) {
    _mockOtaOpsState().returnNullUpdatePartition = false;
    _mockOtaOpsState().updatePartition.address = 0x190000u;
    _mockOtaOpsState().updatePartition.size = 0x180000u;
    _mockOtaOpsState().getPartitionDescResult = ESP_OK;
    _mockOtaOpsState().getRunningPartitionDescResult = ESP_OK;
    _mockOtaOpsState().partitionDesc = esp_app_desc_t{};
    _mockOtaOpsState().runningPartitionDesc = esp_app_desc_t{};
    _mockOtaOpsState().partitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    _mockOtaOpsState().runningPartitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    std::strncpy(_mockOtaOpsState().partitionDesc.project_name, projectName,
                 sizeof(_mockOtaOpsState().partitionDesc.project_name) - 1);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.project_name, projectName,
                 sizeof(_mockOtaOpsState().runningPartitionDesc.project_name) - 1);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.version, version,
                 sizeof(_mockOtaOpsState().runningPartitionDesc.version) - 1);
    std::memset(_mockPartitionState().runningSha256, shaByte, 32);
    std::memset(_mockPartitionState().updateSha256, shaByte, 32);
    _mockPartitionState().firstByte = ESP_IMAGE_HEADER_MAGIC;
    _mockPartitionState().readResult = ESP_OK;
    _mockPartitionState().getSha256Result = ESP_OK;
    _mockImageFormatState().verifyResult = ESP_OK;
    ASSERT_TRUE(mgr.recordPredecessorSnapshot());
}

RollbackCandidate makeValidRollbackCandidate() {
    RollbackCandidate c{};
    c.hasTargetPartition = true;
    c.targetAppDescValid = true;
    c.targetHeaderMagicValid = true;
    c.targetImageVerified = true;
    c.hasPredecessorRecord = true;
    c.hasTargetSha256 = true;
    c.hasRunningProjectName = true;
    c.hasRecordedSecurityVersion = true;
    std::strncpy(c.targetProjectName, "esp32-app", sizeof(c.targetProjectName) - 1);
    std::strncpy(c.runningProjectName, "esp32-app", sizeof(c.runningProjectName) - 1);
    std::strncpy(c.recordedProjectName, "esp32-app", sizeof(c.recordedProjectName) - 1);
    std::memset(c.targetSha256, 0x33, 32);
    std::memset(c.recordedSha256, 0x33, 32);
    c.targetSecureVersion = 0;
    c.recordedSecurityVersion = 2;
    c.storedSecurityVersion = 2;
    return c;
}

} // namespace

TEST_F(OtaUpdateManagerTest, EvaluateRollbackEligibility_AllChecksAndSecurityBypass) {
    // 1. Valid candidate passes
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::None);
    }

    // 2. Missing target partition
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.hasTargetPartition = false;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::NoTargetPartition);
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, true),
                  RollbackCheckError::NoTargetPartition);
    }

    // 3. Invalid header magic / image verify failure rejected even with securityBypass == true
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.targetHeaderMagicValid = false;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::InvalidTargetImage);
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, true),
                  RollbackCheckError::InvalidTargetImage);
    }
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.targetImageVerified = false;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::InvalidTargetImage);
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, true),
                  RollbackCheckError::InvalidTargetImage);
    }

    // 4. Missing predecessor record rejected normally, bypassed when securityBypass == true
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.hasPredecessorRecord = false;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::NoPredecessorRecord);
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, true),
                  RollbackCheckError::None);
    }

    // 5. Wrong project_name (vs running or vs recorded)
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        std::strncpy(c.targetProjectName, "other-firmware", sizeof(c.targetProjectName) - 1);
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::ProjectMismatch);
    }

    // 6. Hardware targetSecureVersion regression (> 0 and < stored)
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.targetSecureVersion = 1;
        c.storedSecurityVersion = 3;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::SecurityVersionRegression);
        c.targetSecureVersion = 3;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::None);
    }

    // 7. Software recordedSecurityVersion regression (when targetSecureVersion == 0)
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.targetSecureVersion = 0;
        c.recordedSecurityVersion = 1;
        c.storedSecurityVersion = 2;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::SecurityVersionRegression);

        c.hasRecordedSecurityVersion = false;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::SecurityVersionRegression);
    }

    // 8. SHA-256 mismatch
    {
        RollbackCandidate c = makeValidRollbackCandidate();
        c.targetSha256[31] ^= 0xFF;
        EXPECT_EQ(OTAUpdateManager::evaluateRollbackEligibility(c, false),
                  RollbackCheckError::PredecessorShaMismatch);
    }
}

TEST_F(OtaUpdateManagerTest, Rollback_RestApi_Returns409And500Before200_AndClearsRecordOnSuccess) {
    Application app;
    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(postRoute, nullptr);

    // 1. No predecessor record -> HTTP 409, no set_boot_partition, no restart
    _mockOtaOpsState().partitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"rollback\",\"confirm\":\"ROLLBACK\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 409);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
        EXPECT_EQ(stub_esp_restart_count(), 0);
    }

    // 2. Valid predecessor, esp_ota_set_boot_partition fails -> HTTP 500, no restart, NVS NOT cleared
    seedMatchingRollbackPredecessor(manager);
    _mockOtaOpsState().setBootPartitionResult = ESP_FAIL;
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"rollback\",\"confirm\":\"ROLLBACK\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 500);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
        EXPECT_EQ(stub_esp_restart_count(), 0);
        EXPECT_TRUE(manager.canRollback());
    }

    // 3. Valid predecessor, esp_ota_set_boot_partition succeeds -> HTTP 200, restart called once,
    //    "ota_rollback" cleared so immediate repeat returns 409.
    _mockOtaOpsState().setBootPartitionCalls = 0;
    _mockOtaOpsState().setBootPartitionResult = ESP_OK;
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"rollback\",\"confirm\":\"ROLLBACK\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
        EXPECT_EQ(stub_esp_restart_count(), 1);
    }
    {
        MockOtaHttpRequest req("/api/ota", HTTP_POST, "{\"action\":\"rollback\",\"confirm\":\"ROLLBACK\"}");
        PsychicResponse res;
        EXPECT_EQ(postRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 409);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
        EXPECT_EQ(stub_esp_restart_count(), 1);
    }
}

TEST_F(OtaUpdateManagerTest, Rollback_RejectsInvalidImageHeaderMagicAndVerifyFailure) {
    seedMatchingRollbackPredecessor(manager);

    // 1. Valid candidate passes and passes non-null esp_image_metadata_t* to esp_image_verify()
    EXPECT_TRUE(manager.canRollback());
    EXPECT_GT(_mockImageFormatState().verifyCalls, 0);
    EXPECT_TRUE(_mockImageFormatState().lastDataWasNonNull);
    EXPECT_EQ(_mockImageFormatState().lastOffset, _mockOtaOpsState().updatePartition.address);
    EXPECT_EQ(_mockImageFormatState().lastSize, _mockOtaOpsState().updatePartition.size);

    // 2. Half-written slot with valid esp_app_desc_t.magic_word but bad byte 0 (!= 0xE9)
    _mockPartitionState().firstByte = 0xFF;
    const char* err = nullptr;
    uint16_t status = 0;
    EXPECT_FALSE(manager.canRollback());
    EXPECT_FALSE(manager.selectRollbackPartition(&err, &status, false));
    EXPECT_EQ(status, 409u);
    ASSERT_NE(err, nullptr);
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);

    // 3. Valid byte 0 (0xE9) but esp_image_verify() fails
    _mockPartitionState().firstByte = ESP_IMAGE_HEADER_MAGIC;
    _mockImageFormatState().verifyResult = ESP_FAIL;
    err = nullptr;
    status = 0;
    EXPECT_FALSE(manager.canRollback());
    EXPECT_FALSE(manager.selectRollbackPartition(&err, &status, false));
    EXPECT_EQ(status, 409u);
    ASSERT_NE(err, nullptr);
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
    EXPECT_TRUE(_mockImageFormatState().lastDataWasNonNull);
}

TEST_F(OtaUpdateManagerTest, Rollback_SelectPartition_EnforcesSoftwareSecurityVersionAcrossNvs) {
    auto setSecurityVersion = [](const char* ns, uint32_t value) {
        Preferences prefs;
        ASSERT_TRUE(prefs.begin(ns, false));
        EXPECT_EQ(prefs.putUInt("sec_ver", value), sizeof(uint32_t));
        prefs.end();
    };

    // 1. targetDesc.secure_version == 0 with ota_rollback/sec_ver < ota_security/sec_ver
    //    must fail closed with HTTP 409 and never update the boot partition.
    seedMatchingRollbackPredecessor(manager);
    _mockOtaOpsState().partitionDesc.secure_version = 0;
    _mockOtaOpsState().setBootPartitionCalls = 0;
    setSecurityVersion("ota_security", 3u);
    setSecurityVersion("ota_rollback", 2u);
    {
        const char* err = nullptr;
        uint16_t status = 0;
        EXPECT_FALSE(manager.canRollback());
        EXPECT_FALSE(manager.selectRollbackPartition(&err, &status, false));
        EXPECT_EQ(status, 409u);
        ASSERT_NE(err, nullptr);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 0);
    }

    // 2. targetDesc.secure_version == 0 with ota_rollback/sec_ver == ota_security/sec_ver
    //    must be accepted and update the boot partition.
    setSecurityVersion("ota_rollback", 3u);
    {
        const char* err = nullptr;
        uint16_t status = 0;
        EXPECT_TRUE(manager.canRollback());
        EXPECT_TRUE(manager.selectRollbackPartition(&err, &status, false));
        EXPECT_EQ(err, nullptr);
        EXPECT_EQ(status, 0u);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
    }

    // 3. targetDesc.secure_version == 0 with ota_rollback/sec_ver > ota_security/sec_ver
    //    must also be accepted (re-seed because successful rollback clears "ota_rollback").
    seedMatchingRollbackPredecessor(manager);
    _mockOtaOpsState().partitionDesc.secure_version = 0;
    _mockOtaOpsState().setBootPartitionCalls = 0;
    setSecurityVersion("ota_security", 3u);
    setSecurityVersion("ota_rollback", 4u);
    {
        const char* err = nullptr;
        uint16_t status = 0;
        EXPECT_TRUE(manager.canRollback());
        EXPECT_TRUE(manager.selectRollbackPartition(&err, &status, false));
        EXPECT_EQ(err, nullptr);
        EXPECT_EQ(status, 0u);
        EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
    }
}

TEST_F(OtaUpdateManagerTest, UploadAbort_ErasesFirstSectorOfInactiveSlot) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    _mockOtaOpsState().updatePartition.address = 0x190000u;
    _mockOtaOpsState().updatePartition.size = 0x180000u;

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t sig[256];
    std::memset(sig, 0xFF, sizeof(sig));
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};
    _mockMbedtlsPkVerifyResult() = -1;
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    EXPECT_EQ(Update.beginCalls, 1);

    // Failed signature verification triggers cleanupUpload(true) -> abortAndScrubInactiveSlot_()
    PsychicResponse res;
    EXPECT_EQ(manager.finaliseSignedUpload(&res), ESP_FAIL);
    ASSERT_EQ(res.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(res.sentResponses[0]), 403);

    EXPECT_EQ(_mockPartitionState().eraseCalls, 1);
    EXPECT_EQ(_mockPartitionState().lastErasedPartition, &_mockOtaOpsState().updatePartition);
    EXPECT_EQ(_mockPartitionState().lastEraseOffset, 0u);
    EXPECT_EQ(_mockPartitionState().lastEraseSize, 4096u);
}

TEST_F(OtaUpdateManagerTest, RecordPredecessorSnapshot_ViaEndUpdateAndFinaliseSignedUpload) {
    // 1. Direct upload helper endUpdate() records "ota_rollback" snapshot
    std::memset(_mockPartitionState().runningSha256, 0xA1, 32);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.project_name, "proj-direct",
                 sizeof(_mockOtaOpsState().runningPartitionDesc.project_name) - 1);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.version, "1.2.3",
                 sizeof(_mockOtaOpsState().runningPartitionDesc.version) - 1);

    EXPECT_TRUE(manager.endUpdate());
    {
        Preferences prefs;
        ASSERT_TRUE(prefs.begin("ota_rollback", true));
        EXPECT_EQ(prefs.getUInt("valid", 0u), 1u);
        EXPECT_EQ(prefs.getUInt("sec_ver", 0u), static_cast<uint32_t>(SECURITY_VERSION));
        uint8_t storedSha[32] = {};
        EXPECT_EQ(prefs.getBytes("sha256", storedSha, sizeof(storedSha)), 32u);
        EXPECT_EQ(std::memcmp(storedSha, _mockPartitionState().runningSha256, 32), 0);
        char proj[33] = {};
        char ver[33] = {};
        prefs.getString("proj", proj, sizeof(proj));
        prefs.getString("ver", ver, sizeof(ver));
        EXPECT_STREQ(proj, "proj-direct");
        EXPECT_STREQ(ver, "1.2.3");
        prefs.end();
    }

    // 2. Signed upload finaliseSignedUpload() records "ota_rollback" snapshot before Update.end(true)
    Preferences::resetMockStorage();
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    std::memset(_mockPartitionState().runningSha256, 0xB2, 32);
    _mockOtaOpsState().runningPartitionDesc = esp_app_desc_t{};
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.project_name, "proj-upload",
                 sizeof(_mockOtaOpsState().runningPartitionDesc.project_name) - 1);
    std::strncpy(_mockOtaOpsState().runningPartitionDesc.version, "2.0.0",
                 sizeof(_mockOtaOpsState().runningPartitionDesc.version) - 1);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t sig[256];
    std::memset(sig, 0xCC, sizeof(sig));
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    PsychicResponse res;
    EXPECT_EQ(manager.finaliseSignedUpload(&res), ESP_OK);
    ASSERT_EQ(res.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

    {
        Preferences prefs;
        ASSERT_TRUE(prefs.begin("ota_rollback", true));
        EXPECT_EQ(prefs.getUInt("valid", 0u), 1u);
        EXPECT_EQ(prefs.getUInt("sec_ver", 0u), static_cast<uint32_t>(SECURITY_VERSION));
        uint8_t storedSha[32] = {};
        EXPECT_EQ(prefs.getBytes("sha256", storedSha, sizeof(storedSha)), 32u);
        EXPECT_EQ(std::memcmp(storedSha, _mockPartitionState().runningSha256, 32), 0);
        char proj[33] = {};
        char ver[33] = {};
        prefs.getString("proj", proj, sizeof(proj));
        prefs.getString("ver", ver, sizeof(ver));
        EXPECT_STREQ(proj, "proj-upload");
        EXPECT_STREQ(ver, "2.0.0");
        prefs.end();
    }
}

TEST_F(OtaUpdateManagerTest, MaintenanceBootError_SurvivesCheckOnBootAndDailyCheck_ClearedByUserAction) {
    // 1. Seed a consumed maintenance-boot failure (OtaBootOutcome::Failed, 403, "Signature verification failed")
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    OtaBootState::writeResult(OtaBootOutcome::Failed, 403, "Signature verification failed");
    OtaBootState::simulateRebootKeepRtcForTesting();

    Application app;
    FrameworkConfig cfg;
    cfg.otaManifestUrl = "https://example.com/manifest.json";
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));

    manager.begin(app);
    manager.setWifiConnectedOverrideForTesting(true, true);
    EXPECT_EQ(manager.getState(), OTAState::Error);
    EXPECT_STREQ(manager.getLastOtaError(), "Signature verification failed");

    time_t now = time(nullptr);
    struct tm localTm{};
    localtime_r(&now, &localTm);
    int otherHour = (localTm.tm_hour + 1) % 24;

    JsonDocument cfgDoc;
    cfgDoc["autoCheck"] = true;
    cfgDoc["checkOnBoot"] = true;
    cfgDoc["checkHour"] = otherHour;
    manager.applyConfig(cfgDoc.as<JsonObject>());

    PsychicHttpServer server(80);
    manager.registerRoutes(server);
    const auto* getRoute = findRoute(server, "/api/ota", HTTP_GET);
    const auto* postRoute = findRoute(server, "/api/ota", HTTP_POST);
    ASSERT_NE(getRoute, nullptr);
    ASSERT_NE(postRoute, nullptr);

    auto assertErrorFields = [&](bool expectPresent) {
        MockOtaHttpRequest getReq("/api/ota", HTTP_GET);
        PsychicResponse getRes;
        EXPECT_EQ(getRoute->handler(&getReq, &getRes), ESP_OK);
        ASSERT_EQ(getRes.sentResponses.size(), 1u);
        const std::string& getBody = std::get<2>(getRes.sentResponses[0]);
        JsonDocument getDoc;
        ASSERT_EQ(deserializeJson(getDoc, getBody), DeserializationError::Ok);

        MockOtaHttpRequest statusReq("/api/ota", HTTP_POST, "{\"action\":\"status\"}");
        PsychicResponse statusRes;
        EXPECT_EQ(postRoute->handler(&statusReq, &statusRes), ESP_OK);
        ASSERT_EQ(statusRes.sentResponses.size(), 1u);
        const std::string& statusBody = std::get<2>(statusRes.sentResponses[0]);
        JsonDocument statusDoc;
        ASSERT_EQ(deserializeJson(statusDoc, statusBody), DeserializationError::Ok);

        if (expectPresent) {
            EXPECT_STREQ(getDoc["lastBootError"] | "", "Signature verification failed");
            EXPECT_STREQ(getDoc["lastBootOutcome"] | "", "failed");
            EXPECT_STREQ(getDoc["lastError"] | "", "Signature verification failed");
            EXPECT_STREQ(statusDoc["lastBootError"] | "", "Signature verification failed");
            EXPECT_STREQ(statusDoc["lastBootOutcome"] | "", "failed");
            EXPECT_STREQ(statusDoc["lastError"] | "", "Signature verification failed");
        } else {
            EXPECT_EQ(getBody.find("lastBootError"), std::string::npos);
            EXPECT_EQ(getBody.find("lastBootOutcome"), std::string::npos);
            EXPECT_EQ(getBody.find("lastError"), std::string::npos);
            EXPECT_EQ(statusBody.find("lastBootError"), std::string::npos);
            EXPECT_EQ(statusBody.find("lastBootOutcome"), std::string::npos);
            EXPECT_EQ(statusBody.find("lastError"), std::string::npos);
        }
    };

    // 2. Run checkOnBoot via tick() + worker task returning up-to-date (clears _lastOtaError -> Idle)
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    manager.tick(100);
    ASSERT_EQ(manager.getState(), OTAState::Checking);
    manager.runPendingWorkerOpForTesting();
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    EXPECT_STREQ(manager.getLastOtaError(), "Signature verification failed");
    assertErrorFields(true);

    // 3. Drive daily auto-check at configured checkHour -> still preserved
    cfgDoc["checkHour"] = localTm.tm_hour;
    manager.applyConfig(cfgDoc.as<JsonObject>());
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    manager.tick(200);
    ASSERT_EQ(manager.getState(), OTAState::Checking);

    // Busy 409 check while auto-check is running must NOT clear the preserved boot error
    {
        MockOtaHttpRequest busyReq("/api/ota", HTTP_POST, "{\"action\":\"check\"}");
        PsychicResponse busyRes;
        EXPECT_EQ(postRoute->handler(&busyReq, &busyRes), ESP_OK);
        ASSERT_EQ(busyRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(busyRes.sentResponses[0]), 409);
        assertErrorFields(true);
    }

    manager.runPendingWorkerOpForTesting();
    EXPECT_EQ(manager.getState(), OTAState::Idle);
    assertErrorFields(true);

    // 4. Explicit user-triggered POST /api/ota {"action":"check"} clears all three fields
    enqueueSignedManifest(buildTestManifestJson("v0.0.0", 1, 500000));
    {
        MockOtaHttpRequest checkReq("/api/ota", HTTP_POST, "{\"action\":\"check\"}");
        PsychicResponse checkRes;
        EXPECT_EQ(postRoute->handler(&checkReq, &checkRes), ESP_OK);
        ASSERT_EQ(checkRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(checkRes.sentResponses[0]), 200);
    }
    EXPECT_EQ(manager.getLastOtaError(), nullptr);
    assertErrorFields(false);
}

// ---------------------------------------------------------------------------
// PR-360: Early Normal-boot rejection, 256B .sig before .bin, single snapshot
// ---------------------------------------------------------------------------

TEST_F(OtaUpdateManagerTest, NormalBoot_HandleSignedUploadReturnsEspFailImmediately) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_FALSE(app.isOtaMaintenanceBoot());
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};

    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), false), ESP_FAIL);
    EXPECT_EQ(Update.beginCalls, 0);
    EXPECT_EQ(Update.writeCalls, 0);
    EXPECT_EQ(manager.getState(), OTAState::Idle);
}

TEST_F(OtaUpdateManagerTest, NormalBoot_RegisterRoutesRejectsUploadPreBody409) {
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_FALSE(app.isOtaMaintenanceBoot());
    manager.begin(app);

    PsychicHttpServer server;
    manager.registerRoutes(server);

    const PsychicHttpServer::HandlerRoute* uploadRoute = nullptr;
    for (const auto& r : server.handlerRoutes) {
        if (r.uri == "/api/ota/upload" && r.method == HTTP_POST) {
            uploadRoute = &r;
            break;
        }
    }
    ASSERT_NE(uploadRoute, nullptr);
    ASSERT_NE(uploadRoute->handler, nullptr);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1400000);
    PsychicResponse resp;
    EXPECT_TRUE(uploadRoute->handler->canHandle(&req));
    EXPECT_EQ(uploadRoute->handler->handleRequest(&req, &resp), ESP_FAIL);

    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 409);
    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(resp.sentResponses[0])), DeserializationError::Ok);
    EXPECT_STREQ(doc["status"] | "", "error");
    EXPECT_STREQ(doc["code"] | "", "ota_boot_required");

    bool hasConnClose = false;
    for (const auto& h : resp.headers) {
        if (h.first == "Connection" && h.second == "close") {
            hasConnClose = true;
            break;
        }
    }
    EXPECT_TRUE(hasConnClose);

    delete uploadRoute->handler;
}

TEST_F(OtaUpdateManagerTest, ManualUpload_MissingSigRejectedBeforeUpdateBegin) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    std::vector<RecordedProgress> events;
    app.getEventBus().subscribe(ApplicationEvents::OTA_PROGRESS,
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* list = static_cast<std::vector<RecordedProgress>*>(ctx);
            const auto* ev = static_cast<const OTAProgressEvent*>(payload);
            list->push_back({ev->progress, ev->status ? ev->status : "", ev->complete, ev->success});
        }, &events);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};

    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    EXPECT_EQ(Update.beginCalls, 0);
    EXPECT_EQ(Update.writeCalls, 0);
    EXPECT_EQ(_mockPartitionState().eraseCalls, 0);

    // Must not emit a misleading non-terminal "Uploading firmware..." event before failing
    ASSERT_EQ(events.size(), 1u);
    EXPECT_TRUE(events[0].complete);
    EXPECT_FALSE(events[0].success);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_FAIL);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 400);
    EXPECT_NE(std::get<2>(resp.sentResponses[0]).find("Signature file required"), std::string::npos);
}

TEST_F(OtaUpdateManagerTest, ManualUpload_BadSigLengthRejectedBeforeUpdateBegin) {
    const size_t kBadLengths[] = {128u, 255u, 257u, 600u};
    for (size_t sigLen : kBadLengths) {
        SCOPED_TRACE(sigLen);
        OtaBootState::resetForTesting();
        Update.resetMockState();
        _mockPartitionState() = MockPartitionState{};
        enterMaintenanceUploadWindowForTest();

        Application app;
        FrameworkConfig cfg;
        cfg.otaPublicKey = kTestPemKey;
        ASSERT_TRUE(app.begin(cfg));
        OTAUpdateManager mgr;
        mgr.begin(app);

        std::vector<RecordedProgress> events;
        app.getEventBus().subscribe(ApplicationEvents::OTA_PROGRESS,
            [](const char* /*topic*/, const void* payload, void* ctx) {
                auto* list = static_cast<std::vector<RecordedProgress>*>(ctx);
                const auto* ev = static_cast<const OTAProgressEvent*>(payload);
                list->push_back({ev->progress, ev->status ? ev->status : "", ev->complete, ev->success});
            }, &events);

        MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
        std::vector<uint8_t> sig(sigLen, 0xAB);
        uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};

        EXPECT_EQ(mgr.handleSignedUpload(&req, String("firmware.sig"), 0, sig.data(), sig.size(), true), ESP_OK);
        EXPECT_EQ(mgr.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
        EXPECT_EQ(Update.beginCalls, 0);
        EXPECT_EQ(Update.writeCalls, 0);
        EXPECT_EQ(_mockPartitionState().eraseCalls, 0);

        ASSERT_EQ(events.size(), 1u);
        EXPECT_TRUE(events[0].complete);
        EXPECT_FALSE(events[0].success);

        PsychicResponse resp;
        EXPECT_EQ(mgr.finaliseSignedUpload(&resp), ESP_FAIL);
        ASSERT_EQ(resp.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 400);
        EXPECT_NE(std::get<2>(resp.sentResponses[0]).find("Invalid signature length"), std::string::npos);
    }
}

TEST_F(OtaUpdateManagerTest, ManualUpload_ValidSigFirstFlow_SnapshotsOnlyOnCommit) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = kTestPemKey;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    app.getConfigManager().getManifest().updateActive("ota", 6);
    app.getConfigManager().getManifest().updatePrevious("ota", 0);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t sig[256];
    std::memset(sig, 0x42, sizeof(sig));
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};

    // 1. Upload valid .sig + .bin with verification forced to fail; manifest must NOT snapshot before or on failed finalise
    _mockMbedtlsPkVerifyResult() = -1;
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    EXPECT_EQ(app.getConfigManager().getManifest().getPreviousVersion("ota"), 0);

    PsychicResponse failResp;
    EXPECT_EQ(manager.finaliseSignedUpload(&failResp), ESP_FAIL);
    ASSERT_EQ(failResp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(failResp.sentResponses[0]), 403);
    EXPECT_EQ(app.getConfigManager().getManifest().getPreviousVersion("ota"), 0);

    // 2. Retry with valid verification; manifest must still be 0 before finalise and snapshot to 6 on commit
    _mockMbedtlsPkVerifyResult() = 0;
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.sig"), 0, sig, sizeof(sig), true), ESP_OK);
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    EXPECT_EQ(app.getConfigManager().getManifest().getPreviousVersion("ota"), 0);

    PsychicResponse okResp;
    EXPECT_EQ(manager.finaliseSignedUpload(&okResp), ESP_OK);
    ASSERT_EQ(okResp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(okResp.sentResponses[0]), 200);
    EXPECT_EQ(app.getConfigManager().getManifest().getPreviousVersion("ota"), 6);
}

#ifdef OTA_ALLOW_UNSIGNED
TEST_F(OtaUpdateManagerTest, ManualUpload_UnsignedAllowedWhenPublicKeyNull) {
    enterMaintenanceUploadWindowForTest();
    Application app;
    FrameworkConfig cfg;
    cfg.otaPublicKey = nullptr;
    ASSERT_TRUE(app.begin(cfg));
    manager.begin(app);

    MockOtaHttpRequest req("/api/ota/upload", HTTP_POST, "", 1024);
    uint8_t bin[16] = {0xE9, 0x01, 0x02, 0x03};

    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, bin, sizeof(bin), true), ESP_OK);
    EXPECT_EQ(Update.beginCalls, 1);
    EXPECT_EQ(Update.writeCalls, 1);

    PsychicResponse resp;
    EXPECT_EQ(manager.finaliseSignedUpload(&resp), ESP_OK);
    ASSERT_EQ(resp.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(resp.sentResponses[0]), 200);
}
#endif

#endif // WITH_OTA

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
