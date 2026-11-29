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
#include "interfaces/IPreconditionRegistry.hpp"
#include "../test_helpers/MockTabRegistry.hpp"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <cstring>
#include <string>
#include <vector>

#include "WebServer.hpp"

class OtaUpdateManagerTest : public ::testing::Test {
protected:
    OTAUpdateManager manager;

    void SetUp() override {
        Preferences::resetMockStorage();
        _mockOtaOpsState() = MockOtaOpsState{};
    }

    void TearDown() override {
        Preferences::resetMockStorage();
        _mockOtaOpsState() = MockOtaOpsState{};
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
    JsonDocument inDoc;
    inDoc["checkOnBoot"] = false;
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
                       size_t contentLen = 0)
        : _uri(uri), _method(method), _body(body ? body : ""), _contentLen(contentLen) {}

    String uri() override { return String(_uri); }
    int method() override { return _method; }
    const char* bodyCStr() override { return _body.c_str(); }
    std::string body() override { return _body; }
    size_t contentLength() override { return _contentLen > 0 ? _contentLen : _body.size(); }

    void setBody(const std::string& b) { _body = b; }

private:
    const char* _uri;
    int _method;
    std::string _body;
    size_t _contentLen;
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

} // namespace

TEST_F(OtaUpdateManagerTest, ManualUpload_ResetAbortedOnRetry_AndClearsStaleSig) {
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
    uint8_t goodBin[16] = {0xE9, 0x01, 0x02, 0x03};
    EXPECT_EQ(manager.handleSignedUpload(&req, String("firmware.bin"), 0, goodBin, sizeof(goodBin), true), ESP_OK);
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

    // 3. Valid bootable partition -> sets boot partition and executes pre-reboot hook
    _mockOtaOpsState().partitionDesc.magic_word = ESP_APP_DESC_MAGIC_WORD;
    EXPECT_TRUE(manager.canRollback());
    EXPECT_TRUE(manager.rollbackFirmware());
    EXPECT_EQ(_mockOtaOpsState().setBootPartitionCalls, 1);
    EXPECT_TRUE(hookCalled);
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

#endif // WITH_OTA

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
