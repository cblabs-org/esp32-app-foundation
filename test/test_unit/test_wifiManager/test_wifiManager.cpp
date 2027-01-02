/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * Test: test/test_unit/test_wifiManager/test_wifiManager.cpp
 * Description: Implementation of WifiManagerTest class.
 */

#include <gtest/gtest.h>
#include <ArduinoJson.h>
#include <PsychicHttp.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_event.h>
#include <esp_wifi.h>
#include <esp_rrm.h>
#include <esp_wnm.h>
#include <filesystem>
#include <functional>
#include "../../../modules/WifiManager/WifiManager.hpp"
#include "ConfigManager.hpp"
#include "ConfigRoot.hpp"
#include "DeviceCrypto.hpp"
#include "KeyManager.hpp"
#include "MCPToolRegistry.hpp"
#include "../test_helpers/MockTabRegistry.hpp"

class WifiManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        WiFi.resetTestStubs();
    }
    WifiManager wifiManager;
};

// Construction defaults
TEST_F(WifiManagerTest, ConstructionDefaults) {
    EXPECT_STREQ("", wifiManager.getSSID());
    EXPECT_FALSE(wifiManager.hasPassword());
    EXPECT_FALSE(wifiManager.getAPMode());
    EXPECT_FALSE(wifiManager.isReady());
    EXPECT_STREQ(WifiManager::DEFAULT_AP_SSID, wifiManager.getAPSSID());
    EXPECT_STREQ(WifiManager::DEFAULT_HOSTNAME, wifiManager.getHostname());
}

// begin() initializes state machine
TEST_F(WifiManagerTest, BeginInitializesStateMachine) {
    wifiManager.begin();
    EXPECT_FALSE(wifiManager.isReady()); // In WIFI_INIT state
}

// setDefaultHostname() seeds resetConfig()'s factory default
TEST_F(WifiManagerTest, SetDefaultHostnameSeedsResetConfig) {
    wifiManager.setDefaultHostname("my-app-default");
    wifiManager.resetConfig();
    EXPECT_STREQ("my-app-default", wifiManager.getHostname());
}

// getDefaultHostname() returns framework default or app-set default
TEST_F(WifiManagerTest, GetDefaultHostnameReturnsExpectedValue) {
    EXPECT_STREQ(WifiManager::DEFAULT_HOSTNAME, wifiManager.getDefaultHostname());
    wifiManager.setDefaultHostname("my-app-default");
    EXPECT_STREQ("my-app-default", wifiManager.getDefaultHostname());
}

// resetConfig() falls back to the framework default when no app default was set
TEST_F(WifiManagerTest, ResetConfigUsesFrameworkDefaultHostname) {
    wifiManager.resetConfig();
    EXPECT_STREQ("esp32-device", wifiManager.getHostname());
}

// getHostname() reflects the persisted/applied hostname
TEST_F(WifiManagerTest, GetHostnameReflectsAppliedConfig) {
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["hostname"] = "applied-host";
    wifiManager.applyConfig(section);
    EXPECT_STREQ("applied-host", wifiManager.getHostname());
}

// setDefaultHostname() immediately updates getHostname() and getAPSSID() (issue #294)
TEST_F(WifiManagerTest, SetDefaultHostnameImmediatelyUpdatesHostnameAndAPSSID) {
    wifiManager.setDefaultHostname("my-device");
    EXPECT_STREQ("my-device", wifiManager.getHostname());
    EXPECT_STREQ("my-device", wifiManager.getAPSSID());
}

// setDefaultHostname() called multiple times updates both default and current hostname (issue #294)
TEST_F(WifiManagerTest, SetDefaultHostnameMultipleTimesUpdatesCurrentHostname) {
    wifiManager.setDefaultHostname("first-default");
    EXPECT_STREQ("first-default", wifiManager.getHostname());
    EXPECT_STREQ("first-default", wifiManager.getAPSSID());

    wifiManager.setDefaultHostname("second-default");
    EXPECT_STREQ("second-default", wifiManager.getDefaultHostname());
    EXPECT_STREQ("second-default", wifiManager.getHostname());
    EXPECT_STREQ("second-default", wifiManager.getAPSSID());
}

// setDefaultHostname() does not overwrite user-configured hostname from applyConfig() (issue #294)
TEST_F(WifiManagerTest, SetDefaultHostnameDoesNotOverwriteUserConfiguredHostname) {
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["hostname"] = "user-configured";
    wifiManager.applyConfig(section);
    EXPECT_STREQ("user-configured", wifiManager.getHostname());

    wifiManager.setDefaultHostname("new-default");
    EXPECT_STREQ("new-default", wifiManager.getDefaultHostname());
    EXPECT_STREQ("user-configured", wifiManager.getHostname());
    EXPECT_STREQ("user-configured", wifiManager.getAPSSID());
}

// applyConfig() with generic "esp32-device" does not overwrite app-supplied default (issue #294)
TEST_F(WifiManagerTest, ApplyConfigWithGenericDefaultDoesNotOverwriteAppDefault) {
    wifiManager.setDefaultHostname("my-device");
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["hostname"] = "esp32-device";
    wifiManager.applyConfig(section);
    EXPECT_STREQ("my-device", wifiManager.getHostname());
    EXPECT_STREQ("my-device", wifiManager.getAPSSID());
}

// SoftAP uses default AP SSID ("ESP32-Setup") when unconfigured (issue #294)
TEST(WifiSetupModeTest, SoftAPUsesDefaultAPSSIDWhenUnconfigured) {
    WiFi.resetTestStubs();
    WifiManager wifi;
    EXPECT_STREQ(WifiManager::DEFAULT_AP_SSID, wifi.getAPSSID());
    wifi.begin();
    wifi.tick(2000);   // Init -> ApStarting
    wifi.tick(2001);   // ApStarting -> Ready (AP up)
    EXPECT_TRUE(wifi.getAPMode());
    EXPECT_STREQ("ESP32-Setup", wifi.getAPSSID());
    EXPECT_EQ("ESP32-Setup", WiFi.last_softAP_ssid);
}

// SoftAP uses app-supplied hostname as SSID (issue #294)
TEST(WifiSetupModeTest, SoftAPUsesAppSuppliedHostname) {
    WiFi.resetTestStubs();
    WifiManager wifi;
    wifi.setDefaultHostname("weather-station");
    wifi.begin();
    wifi.tick(2000);   // Init -> ApStarting
    wifi.tick(2001);   // ApStarting -> Ready (AP up)
    EXPECT_TRUE(wifi.getAPMode());
    EXPECT_STREQ("weather-station", wifi.getAPSSID());
    EXPECT_EQ("weather-station", WiFi.last_softAP_ssid);
}

// onStaConnected initialises mDNS with the effective hostname (issue #232)
TEST_F(WifiManagerTest, OnStaConnectedInitialisesMDNS) {
    MDNS.end();
    wifiManager.setDefaultHostname("sensor-node");
    wifiManager.resetConfig();
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["ssid"] = "HomeNet";
    wifiManager.applyConfig(section);
    wifiManager.begin();
    wifiManager.tick(2000); // Init -> StaConnecting
    wifiManager.tick(2001); // StaConnecting -> connected -> onStaConnected
    EXPECT_TRUE(MDNS.began);
    EXPECT_EQ("sensor-node", MDNS.hostname);
    EXPECT_EQ("http", MDNS.service);
    EXPECT_EQ("tcp", MDNS.proto);
    EXPECT_EQ(80, MDNS.port);
}

// updateWiFi() stores SSID
TEST_F(WifiManagerTest, UpdateWiFiStoresSSID) {
    wifiManager.updateWiFi("MySSID", "MyPass");
    EXPECT_STREQ("MySSID", wifiManager.getSSID());
    EXPECT_TRUE(wifiManager.hasPassword());
}

// updateWiFi() with empty pass
TEST_F(WifiManagerTest, UpdateWiFiEmptyPass) {
    wifiManager.updateWiFi("MySSID", "MyPass");
    wifiManager.updateWiFi("NewSSID", "");
    EXPECT_STREQ("NewSSID", wifiManager.getSSID());
    EXPECT_TRUE(wifiManager.hasPassword());
}

// updateWiFi() with nullptr pass
TEST_F(WifiManagerTest, UpdateWiFiNullptrPass) {
    wifiManager.updateWiFi("MySSID", "MyPass");
    wifiManager.updateWiFi("NewSSID", nullptr);
    EXPECT_STREQ("NewSSID", wifiManager.getSSID());
    EXPECT_TRUE(wifiManager.hasPassword());
}

// resetConfig()
TEST_F(WifiManagerTest, ResetConfig) {
    wifiManager.updateWiFi("MySSID", "MyPass");
    wifiManager.resetConfig();
    EXPECT_STREQ("", wifiManager.getSSID());
    EXPECT_FALSE(wifiManager.hasPassword());
}

// testConnection()
TEST_F(WifiManagerTest, TestConnection) {
    std::string ipOut;
    bool result = wifiManager.testConnection("MySSID", "MyPass", ipOut);
    EXPECT_TRUE(result);
    EXPECT_STREQ("192.168.1.100", ipOut.c_str());
}

// getMyUrl default
TEST_F(WifiManagerTest, GetMyUrlDefault) {
    EXPECT_STREQ("http://0.0.0.0", wifiManager.getMyUrl());
}

// isWifiPersistentError()
TEST_F(WifiManagerTest, IsWifiPersistentError) {
    EXPECT_FALSE(wifiManager.isWifiPersistentError());
}

// notifyApiActivity()
TEST_F(WifiManagerTest, NotifyApiActivity) {
    wifiManager.notifyApiActivity();
    SUCCEED();
}

// Multiple begin() calls
TEST_F(WifiManagerTest, MultipleBeginCalls) {
    wifiManager.begin();
    wifiManager.begin();
    SUCCEED();
}

// SSID boundary
TEST_F(WifiManagerTest, SSIDBoundary) {
    wifiManager.updateWiFi("12345678901234567890123456789012", "pass");
    EXPECT_STREQ("12345678901234567890123456789012", wifiManager.getSSID());
}

// Password boundary
TEST_F(WifiManagerTest, PasswordBoundary) {
    wifiManager.updateWiFi("ssid", "1234567890123456789012345678901234567890123456789012345678901234");
    EXPECT_TRUE(wifiManager.hasPassword());
}

// SSID overflow
TEST_F(WifiManagerTest, SSIDOverflow) {
    wifiManager.updateWiFi("12345678901234567890123456789012345", "pass");
    EXPECT_STREQ("12345678901234567890123456789012", wifiManager.getSSID());
}

// registerTabs()
TEST_F(WifiManagerTest, RegisterTabs_WiFiTopLevel) {
    MockTabRegistry collector;
    wifiManager.registerTabs(collector);
    ASSERT_EQ(collector.entries.size(), 1u);
    EXPECT_EQ(collector.entries[0].name, "WiFi");
    EXPECT_EQ(collector.entries[0].parent, "");
    EXPECT_EQ(collector.entries[0].order, 10);
}

// getConfigNamespace()
TEST_F(WifiManagerTest, GetConfigNamespace) {
    EXPECT_STREQ("wifi", wifiManager.getConfigNamespace());
}

// getSchemaVersion()
TEST_F(WifiManagerTest, GetSchemaVersion) {
    EXPECT_EQ(1, wifiManager.getSchemaVersion());
}

// applyConfig with valid JSON
TEST_F(WifiManagerTest, ApplyConfig_SetsSSIDAndHostname) {
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["ssid"] = "TestNetwork";
    section["hostname"] = "test-device";

    wifiManager.applyConfig(section);
    EXPECT_STREQ("TestNetwork", wifiManager.getSSID());
}

// applyConfig with empty JSON
TEST_F(WifiManagerTest, ApplyConfig_EmptySection_DoesNotCrash) {
    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    EXPECT_NO_FATAL_FAILURE(wifiManager.applyConfig(section));
}

// serializeConfig produces expected keys
TEST_F(WifiManagerTest, SerializeConfig_ProducesExpectedKeys) {
    wifiManager.updateWiFi("MySSID", "MyPass");

    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    wifiManager.serializeConfig(section);

    EXPECT_TRUE(section["ssid"].is<JsonVariant>());
    EXPECT_TRUE(section["hostname"].is<JsonVariant>());
    EXPECT_STREQ("MySSID", section["ssid"].as<const char*>());
}

// serializeConfig roundtrip
TEST_F(WifiManagerTest, SerializeApplyRoundtrip_Consistent) {
    wifiManager.updateWiFi("RoundtripSSID", "pass");

    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    wifiManager.serializeConfig(section);

    WifiManager wm2;
    wm2.applyConfig(section);
    EXPECT_STREQ("RoundtripSSID", wm2.getSSID());
}

// ---------------------------------------------------------------------------
// STA resilience / setup-mode policy (issue #236)
//
// Stub limitations: test/stubs/platform/WiFi.h reports WL_CONNECTED
// unconditionally and WiFi.mode() is a no-op without a getter, so the native
// suite cannot drive a real STA failure through tick() nor observe the radio
// mode. The failure-path decisions are therefore factored into the pure
// policy helpers staRetryDelayMs() / shouldStartFallbackAp(), which tick()
// uses directly and which are tested here; tick() itself is driven through
// the setup and credentials paths the stub can express.
// ---------------------------------------------------------------------------

#include "EventBus.hpp"

namespace {
struct EventCounter {
    int connected = 0;
    int apStarted = 0;
    static void onConnected(const char*, const void*, void* ctx) { static_cast<EventCounter*>(ctx)->connected++; }
    static void onApStarted(const char*, const void*, void* ctx) { static_cast<EventCounter*>(ctx)->apStarted++; }
};
} // namespace

// Backoff between STA attempts: 5 s, 10 s, 30 s, then every 60 s.
TEST(WifiReconnectPolicyTest, StaRetryBackoffSchedule) {
    EXPECT_EQ(5000u,  WifiManager::staRetryDelayMs(1));
    EXPECT_EQ(10000u, WifiManager::staRetryDelayMs(2));
    EXPECT_EQ(30000u, WifiManager::staRetryDelayMs(3));
    EXPECT_EQ(60000u, WifiManager::staRetryDelayMs(4));
    EXPECT_EQ(60000u, WifiManager::staRetryDelayMs(5));
    EXPECT_EQ(60000u, WifiManager::staRetryDelayMs(1000));
}

// Fallback AP (AP+STA) starts only after > 3 min of continuous STA downtime,
// only when credentials exist, and not while an AP is up or it was dropped for idleness.
TEST(WifiReconnectPolicyTest, FallbackApStartsOnlyAfterThreeMinutesWithCredentials) {
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(true, false, false, 0));
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(true, false, false, 60000));   // 60 s router reboot
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(true, false, false, 180000));  // exactly 3 min
    EXPECT_TRUE (WifiManager::shouldStartFallbackAp(true, false, false, 180001));  // > 3 min
    EXPECT_TRUE (WifiManager::shouldStartFallbackAp(true, false, false, 600000));  // 10 min outage
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(false, false, false, 600000)); // no creds: setup path owns the AP
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(true, true, false, 600000));   // already up
    EXPECT_FALSE(WifiManager::shouldStartFallbackAp(true, false, true, 600000));   // dropped after 1 h idle
}

// Cumulative timeline for a 60 s outage under the schedule: the fallback AP
// cannot start before STA has had several attempts, and never within 3 min.
TEST(WifiReconnectPolicyTest, BackoffScheduleReachesFallbackAfterAboutThreeMinutes) {
    const uint32_t graceMs = 10000, attemptMs = 15000;
    uint32_t t = graceMs;  // first attempt after link-loss grace
    int attempts = 0;
    bool apStarted = false;
    uint32_t apAt = 0;
    while (t < 600000 && !apStarted) {
        t += attemptMs;                      // attempt times out
        attempts++;
        uint32_t backoffEnd = t + WifiManager::staRetryDelayMs(attempts);
        // fallback AP is evaluated during backoff
        if (WifiManager::shouldStartFallbackAp(true, false, false, backoffEnd)) {
            apStarted = true;
            apAt = (t > 180000) ? t : 180001;
        }
        t = backoffEnd;
    }
    EXPECT_TRUE(apStarted);
    EXPECT_GE(attempts, 4);
    EXPECT_GT(apAt, 180000u);
    EXPECT_LT(apAt, 250000u);  // "about 3 min"
}

// First boot, no credentials: setup AP with auth bypass (unchanged behaviour).
TEST(WifiSetupModeTest, NoCredentialsStartsSetupAp) {
    WifiManager wifi;
    EventBus bus;
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_AP_STARTED, &EventCounter::onApStarted, &counter);
    wifi.setEventBus(&bus);

    wifi.begin();
    wifi.tick(2000);   // Init -> ApStarting
    wifi.tick(2001);   // ApStarting -> Ready (AP up)
    EXPECT_TRUE(wifi.getAPMode());
    EXPECT_TRUE(wifi.isSetupMode());
    EXPECT_TRUE(wifi.isReady());
    EXPECT_EQ(1, counter.apStarted);
}

// Credentials arriving while in setup mode end the bypass immediately and
// the device leaves AP mode for STA.
TEST(WifiSetupModeTest, CredentialsEndSetupMode) {
    WifiManager wifi;
    EventBus bus;
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &EventCounter::onConnected, &counter);
    wifi.setEventBus(&bus);

    wifi.begin();
    wifi.tick(2000);
    wifi.tick(2001);
    ASSERT_TRUE(wifi.isSetupMode());

    wifi.updateWiFi("HomeNet", "secret");
    EXPECT_FALSE(wifi.isSetupMode());   // AP still up, but credentials exist: no bypass

    wifi.tick(3000);                    // deferred reconnect: AP torn down -> Init
    EXPECT_FALSE(wifi.getAPMode());
    wifi.tick(5000);                    // Init -> STA attempt
    wifi.tick(5001);                    // StaConnecting -> connected (stub)
    EXPECT_TRUE(wifi.isReady());
    EXPECT_FALSE(wifi.getAPMode());
    EXPECT_FALSE(wifi.isSetupMode());
    EXPECT_EQ(1, counter.connected);
}

// With credentials the device goes STA, never AP, and isSetupMode() is never true.
TEST(WifiSetupModeTest, WithCredentialsNeverEntersApOrSetupMode) {
    WifiManager wifi;
    EventBus bus;
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_AP_STARTED, &EventCounter::onApStarted, &counter);
    wifi.setEventBus(&bus);

    JsonDocument doc;
    JsonObject section = doc.to<JsonObject>();
    section["ssid"] = "HomeNet";
    wifi.applyConfig(section);
    EXPECT_FALSE(wifi.isSetupMode());

    wifi.begin();
    for (uint32_t t = 0; t <= 600000; t += 500) {
        wifi.tick(t);
        EXPECT_FALSE(wifi.getAPMode());
        EXPECT_FALSE(wifi.isSetupMode());
    }
    EXPECT_TRUE(wifi.isReady());
    EXPECT_EQ(0, counter.apStarted);
}

#include "PreconditionEngine.hpp"
#include "WifiPreconditionContributor.hpp"

// ---------------------------------------------------------------------------
// WifiPreconditionContributor Tests
// ---------------------------------------------------------------------------

TEST(WifiPreconditionContributorTest, RegistersSingleStartupPrecondition) {
    WifiManager wifi;
    WifiPreconditionContributor contributor(wifi);
    PreconditionEngine engine;

    contributor.registerPreconditions(engine);

    EXPECT_EQ(engine.getPreconditionCount(), 1);
    const PreconditionState* state = engine.getStateByName(PreconditionNames::WIFI_STATION);
    EXPECT_NE(state, nullptr);
    EXPECT_EQ(state->role, PreconditionRole::Both);
    EXPECT_EQ(state->resolvedEdgeCount, 0);

    // Operational role & disabled mode
    PreconditionEngine opEngine;
    contributor.setRole(PreconditionRole::Operational);
    contributor.setDisabled(true);
    contributor.registerPreconditions(opEngine);
    EXPECT_TRUE(opEngine.resolveEdges());
    opEngine.tick(1000);
    const PreconditionState* opState = opEngine.getStateByName(PreconditionNames::WIFI_STATION);
    ASSERT_NE(opState, nullptr);
    EXPECT_EQ(opState->role, PreconditionRole::Operational);
    EXPECT_FALSE(opState->rawStatus.met);
    EXPECT_EQ(opState->rawStatus.cause, Cause::Unavailable);
    EXPECT_EQ(opState->severity, Severity::Inactive);
}

TEST(WifiPreconditionContributorTest, EvaluationAndDescriptions) {
    WifiManager wifi;
    WifiPreconditionContributor contributor(wifi);
    PreconditionEngine engine;
    contributor.registerPreconditions(engine);
    EXPECT_TRUE(engine.resolveEdges());

    // 1. Initial / unconfigured state -> NotConfigured -> NeedsUser
    engine.tick(1000);
    const PreconditionState* state = engine.getStateByName(PreconditionNames::WIFI_STATION);
    EXPECT_NE(state, nullptr);
    EXPECT_FALSE(state->rawStatus.met);
    EXPECT_EQ(state->rawStatus.cause, Cause::NotConfigured);
    EXPECT_EQ(state->severity, Severity::NeedsUser);

    char desc[128] = {};
    state->describe(Cause::NotConfigured, desc, sizeof(desc), state->context);
    EXPECT_STREQ("Connect to the device WiFi to configure", desc);

    // 2. Connecting with configured credentials
    wifi.updateWiFi("MyNetwork", "secret");
    engine.tick(2000);
    state = engine.getStateByName(PreconditionNames::WIFI_STATION);
    EXPECT_NE(state, nullptr);
    EXPECT_FALSE(state->rawStatus.met);
    EXPECT_EQ(state->rawStatus.cause, Cause::Connecting);
    EXPECT_EQ(state->severity, Severity::Transient);

    state->describe(Cause::Connecting, desc, sizeof(desc), state->context);
    EXPECT_STREQ("Connecting to MyNetwork...", desc);

    // 3. Fallback / Rejected / default describe messages
    state->describe(Cause::FallbackEngaged, desc, sizeof(desc), state->context);
    EXPECT_TRUE(strstr(desc, "Can't reach your network") != nullptr);

    state->describe(Cause::Rejected, desc, sizeof(desc), state->context);
    EXPECT_STREQ("WiFi password was refused", desc);

    state->describe(Cause::Unreachable, desc, sizeof(desc), state->context);
    EXPECT_STREQ("WiFi unavailable", desc);

    // 4. Severity derivation for FallbackEngaged (AP mode)
    EXPECT_EQ(deriveSeverity(Cause::FallbackEngaged, false), Severity::Degraded);
    EXPECT_EQ(deriveSeverity(Cause::FallbackEngaged, true), Severity::Degraded);
}

// ---------------------------------------------------------------------------
// SoftAP provisioning race & HTTP route tests (issue #332)
//
// Note: test/stubs/platform/WiFi.h stubs WL_CONNECTED and WiFi.mode() as
// no-ops, and FreeRTOSMutex is a no-op stub on native. These tests exercise
// the cross-core flag/staging sequencing deterministically by pumping
// WifiManager::tick() mid-KeyManager encryption and mid-response->send()
// during POST /api/wifi/connect, POST /api/wifi/forget, and updateWiFi().
// ---------------------------------------------------------------------------

namespace {

class MockWifiHttpRequest : public PsychicRequest {
public:
    explicit MockWifiHttpRequest(std::string bodyStr = "", size_t overrideLen = 0)
        : _body(std::move(bodyStr)), _overrideLen(overrideLen) {}
    const char* bodyCStr() override { return _body.c_str(); }
    size_t contentLength() override { return _overrideLen > 0 ? _overrideLen : _body.size(); }
private:
    std::string _body;
    size_t _overrideLen;
};

class MockWifiHttpResponse : public PsychicResponse {
public:
    std::function<void()> onSend;
    int lastCode = 0;
    std::string lastContentType;
    std::string lastBody;

    esp_err_t send(int code, const char* contentType, const char* content) override {
        lastCode = code;
        lastContentType = contentType ? contentType : "";
        lastBody = content ? content : "";
        if (onSend) {
            onSend();
        }
        return ESP_OK;
    }
};

class EncryptHookDeviceCrypto : public DeviceCrypto {
public:
    std::function<void()> onEncrypt;
    bool failEncrypt = false;

    std::unique_ptr<char[]> encrypt(const char* plaintext, size_t inputLen, size_t* outLen) override {
        if (onEncrypt) {
            onEncrypt();
        }
        if (failEncrypt || !plaintext || inputLen == 0) {
            if (outLen) *outLen = 0;
            return nullptr;
        }
        std::string enc = "ENC:" + std::string(plaintext, inputLen);
        if (outLen) *outLen = enc.length();
        char* buf = new char[enc.length() + 1];
        strcpy(buf, enc.c_str());
        return std::unique_ptr<char[]>(buf);
    }

    std::unique_ptr<char[]> decrypt(const char* ciphertext, size_t inputLen, size_t* outLen) override {
        if (!ciphertext || inputLen == 0) {
            if (outLen) *outLen = 0;
            return nullptr;
        }
        std::string ct(ciphertext, inputLen);
        if (ct.rfind("ENC:", 0) == 0) {
            std::string pt = ct.substr(4);
            if (outLen) *outLen = pt.length();
            char* buf = new char[pt.length() + 1];
            strcpy(buf, pt.c_str());
            return std::unique_ptr<char[]>(buf);
        }
        if (outLen) *outLen = 0;
        return nullptr;
    }
};

class WifiProvisioningTest : public ::testing::Test {
protected:
    void SetUp() override {
        WiFi.resetTestStubs();
        std::error_code ec;
        std::filesystem::create_directories(ConfigRoot::getEtcPath(), ec);
        std::filesystem::create_directories(ConfigRoot::getModPath(), ec);
        std::filesystem::remove(ConfigRoot::getEtcFilePath("keys.json").c_str(), ec);
        std::filesystem::remove(ConfigRoot::getModFilePath("wifi").c_str(), ec);
        std::filesystem::remove(ConfigRoot::getEtcFilePath("manifest.json").c_str(), ec);
        std::filesystem::remove(ConfigRoot::getModFilePath("manifest.json").c_str(), ec);

        keyManager.begin(&crypto);
        wifi.setKeyManager(&keyManager);
        wifi.setConfigManager(&configManager);
        wifi.setEventBus(&bus);
        configManager.registerModule(&wifi);
        configManager.beginAll();
        wifi.registerRoutes(server);
    }

    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(ConfigRoot::getEtcFilePath("keys.json").c_str(), ec);
        std::filesystem::remove_all(ConfigRoot::getModFilePath("wifi").c_str(), ec);
        std::filesystem::remove(ConfigRoot::getEtcFilePath("manifest.json").c_str(), ec);
        std::filesystem::remove(ConfigRoot::getModFilePath("manifest.json").c_str(), ec);
    }

    PsychicHttpRequestCallback findRoute(const char* uri, int method) {
        for (const auto& r : server.routes) {
            if (r.uri == uri && r.method == method) {
                return r.handler;
            }
        }
        return nullptr;
    }

    EncryptHookDeviceCrypto crypto;
    KeyManager keyManager;
    ConfigManager configManager;
    EventBus bus;
    PsychicHttpServer server;
    WifiManager wifi;
};

} // namespace

TEST_F(WifiProvisioningTest, PostConnectDoesNotTearDownSoftApMidSaveOrMidResponse) {
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &EventCounter::onConnected, &counter);

    wifi.begin();
    wifi.tick(2000);   // Init -> ApStarting
    wifi.tick(2001);   // ApStarting -> Ready (first-boot setup AP active)
    ASSERT_TRUE(wifi.getAPMode());
    ASSERT_TRUE(wifi.isSetupMode());

    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);

    bool encryptHookRan = false;
    bool apAliveDuringEncrypt = false;
    bool credsHiddenDuringEncrypt = false;
    bool setupModeDuringEncrypt = false;

    crypto.onEncrypt = [&]() {
        encryptHookRan = true;
        // Simulate Core 1 tick() running while Core 0 is inside KeyManager flash I/O
        wifi.tick(2500);
        wifi.tick(2501);
        apAliveDuringEncrypt = wifi.getAPMode();
        credsHiddenDuringEncrypt = !wifi.hasCredentials();
        setupModeDuringEncrypt = wifi.isSetupMode();
    };

    bool sendHookRan = false;
    bool apAliveDuringSend = false;
    bool credsHiddenDuringSend = false;

    MockWifiHttpRequest req("{\"ssid\":\"HomeNet\",\"pass\":\"secret123\"}");
    MockWifiHttpResponse resp;
    resp.onSend = [&]() {
        sendHookRan = true;
        // Simulate Core 1 tick() running while Core 0 sends HTTP 200 over SoftAP
        wifi.tick(2600);
        wifi.tick(2601);
        apAliveDuringSend = wifi.getAPMode();
        credsHiddenDuringSend = !wifi.hasCredentials();
    };

    esp_err_t err = connectHandler(&req, &resp);
    EXPECT_EQ(ESP_OK, err);
    EXPECT_EQ(200, resp.lastCode);
    EXPECT_NE(resp.lastBody.find("Credentials saved. Restarting..."), std::string::npos);

    EXPECT_TRUE(encryptHookRan);
    EXPECT_TRUE(apAliveDuringEncrypt);
    EXPECT_TRUE(credsHiddenDuringEncrypt);
    EXPECT_TRUE(setupModeDuringEncrypt);

    EXPECT_TRUE(sendHookRan);
    EXPECT_TRUE(apAliveDuringSend);
    EXPECT_TRUE(credsHiddenDuringSend);

    // Credentials are now committed in RAM and persisted on disk
    EXPECT_STREQ("HomeNet", wifi.getSSID());
    EXPECT_TRUE(wifi.hasCredentials());
    EXPECT_TRUE(wifi.hasPassword());
    EXPECT_FALSE(wifi.isSetupMode());
    EXPECT_TRUE(wifi.getAPMode());
    EXPECT_EQ("secret123", keyManager.getKeyById("wifi_password"));

    // Verify a fresh WifiManager loading from persisted ConfigManager sees HomeNet
    WifiManager reloaded;
    ConfigManager reloadCm;
    reloaded.setKeyManager(&keyManager);
    reloaded.setConfigManager(&reloadCm);
    reloadCm.registerModule(&reloaded);
    reloadCm.beginAll();
    EXPECT_STREQ("HomeNet", reloaded.getSSID());
    EXPECT_TRUE(reloaded.hasPassword());

    // Next tick() executes deferred restart (without tearing down SoftAP via _reconnectRequested)
    wifi.tick(2700);
    EXPECT_TRUE(wifi.getAPMode());
    EXPECT_EQ(0, counter.connected);
}

TEST_F(WifiProvisioningTest, PostConnectEmptyPasswordPreservesStoredPasswordAndSchedulesRestart) {
    wifi.updateWiFi("OldNet", "oldpass123");
    wifi.tick(2000); // consume _reconnectRequested from updateWiFi

    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);

    MockWifiHttpRequest req("{\"ssid\":\"NewNet\",\"pass\":\"\"}");
    MockWifiHttpResponse resp;
    bool ssidWasOldDuringSend = false;
    resp.onSend = [&]() {
        ssidWasOldDuringSend = (std::string(wifi.getSSID()) == "OldNet");
    };

    esp_err_t err = connectHandler(&req, &resp);
    EXPECT_EQ(ESP_OK, err);
    EXPECT_EQ(200, resp.lastCode);
    EXPECT_TRUE(ssidWasOldDuringSend);
    EXPECT_STREQ("NewNet", wifi.getSSID());
    EXPECT_TRUE(wifi.hasPassword());
    EXPECT_EQ("oldpass123", keyManager.getKeyById("wifi_password"));
}

TEST_F(WifiProvisioningTest, PostConnectRejectsInvalidPayloadsWithoutMutatingState) {
    wifi.begin();
    wifi.tick(2000);
    wifi.tick(2001);
    ASSERT_TRUE(wifi.isSetupMode());

    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);

    {
        MockWifiHttpRequest req("{\"ssid\":\"HomeNet\"}", 2048);
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(413, resp.lastCode);
    }
    {
        MockWifiHttpRequest req("");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(400, resp.lastCode);
    }
    {
        MockWifiHttpRequest req("{not-json");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(400, resp.lastCode);
    }
    {
        MockWifiHttpRequest req("{\"ssid\":\"\",\"pass\":\"secret\"}");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(400, resp.lastCode);
    }

    EXPECT_FALSE(wifi.hasCredentials());
    EXPECT_TRUE(wifi.isSetupMode());
    wifi.tick(2500);
    EXPECT_TRUE(wifi.getAPMode());
}

TEST_F(WifiProvisioningTest, PostForgetStagesErasureUntilHttpResponseCompletes) {
    wifi.updateWiFi("HomeNet", "secret123");
    wifi.tick(2000); // consume _reconnectRequested

    auto forgetHandler = findRoute("/api/wifi/forget", HTTP_POST);
    ASSERT_NE(forgetHandler, nullptr);

    bool credsStillPresentDuringSend = false;
    bool persistedEmptyDuringSend = false;
    bool keyDeletedDuringSend = false;

    MockWifiHttpRequest req("{}");
    MockWifiHttpResponse resp;
    resp.onSend = [&]() {
        wifi.tick(2500);
        credsStillPresentDuringSend = wifi.hasCredentials();
        keyDeletedDuringSend = keyManager.getKeyById("wifi_password").empty();

        WifiManager probe;
        ConfigManager probeCm;
        probe.setKeyManager(&keyManager);
        probe.setConfigManager(&probeCm);
        probeCm.registerModule(&probe);
        probeCm.beginAll();
        persistedEmptyDuringSend = !probe.hasCredentials();
    };

    esp_err_t err = forgetHandler(&req, &resp);
    EXPECT_EQ(ESP_OK, err);
    EXPECT_EQ(200, resp.lastCode);
    EXPECT_TRUE(credsStillPresentDuringSend);
    EXPECT_TRUE(persistedEmptyDuringSend);
    EXPECT_TRUE(keyDeletedDuringSend);
    EXPECT_FALSE(wifi.hasCredentials());
    EXPECT_FALSE(wifi.hasPassword());

    // Subsequent tick() executes deferred restart rather than emitting AP_STARTED
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_AP_STARTED, &EventCounter::onApStarted, &counter);
    wifi.tick(3000);
    EXPECT_EQ(0, counter.apStarted);
}

TEST_F(WifiProvisioningTest, UpdateWiFiPreservesDeferredReconnectWithoutMidSaveApTeardown) {
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &EventCounter::onConnected, &counter);

    wifi.begin();
    wifi.tick(2000);
    wifi.tick(2001);
    ASSERT_TRUE(wifi.isSetupMode());

    bool encryptHookRan = false;
    bool apAliveMidSave = false;
    crypto.onEncrypt = [&]() {
        encryptHookRan = true;
        wifi.tick(2500);
        wifi.tick(2501);
        apAliveMidSave = wifi.getAPMode();
    };

    wifi.updateWiFi("HomeNet", "secret123");
    EXPECT_TRUE(encryptHookRan);
    EXPECT_TRUE(apAliveMidSave);
    EXPECT_STREQ("HomeNet", wifi.getSSID());
    EXPECT_FALSE(wifi.isSetupMode());
    EXPECT_TRUE(wifi.getAPMode());

    wifi.tick(3000); // deferred reconnect now executes cleanly
    EXPECT_FALSE(wifi.getAPMode());
    wifi.tick(5000); // Init -> STA attempt
    wifi.tick(5001); // StaConnecting -> connected (stub)
    EXPECT_TRUE(wifi.isReady());
    EXPECT_EQ(1, counter.connected);
}

TEST_F(WifiProvisioningTest, StaConnectingGuardSkipsConnectAndInactivityDuringProvisioning) {
    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &EventCounter::onConnected, &counter);

    wifi.updateWiFi("OldNet", "oldpass123");
    wifi.tick(1000); // consume _reconnectRequested -> Init
    wifi.begin();
    wifi.tick(2000); // Init -> StaConnecting

    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);

    int connectedDuringEncrypt = -1;
    bool ssidOldDuringEncrypt = false;
    crypto.onEncrypt = [&]() {
        // WiFi.status() == WL_CONNECTED in native stub, but StaConnecting must
        // skip onStaConnected while provisioning is in flight.
        wifi.tick(2500);
        connectedDuringEncrypt = counter.connected;
        ssidOldDuringEncrypt = (std::string(wifi.getSSID()) == "OldNet");
    };

    int connectedDuringSend = -1;
    MockWifiHttpRequest req("{\"ssid\":\"NewNet\",\"pass\":\"newpass123\"}");
    MockWifiHttpResponse resp;
    resp.onSend = [&]() {
        wifi.tick(2600);
        connectedDuringSend = counter.connected;
    };

    EXPECT_EQ(ESP_OK, connectHandler(&req, &resp));
    EXPECT_EQ(200, resp.lastCode);
    EXPECT_EQ(0, connectedDuringEncrypt);
    EXPECT_TRUE(ssidOldDuringEncrypt);
    EXPECT_EQ(0, connectedDuringSend);
    EXPECT_STREQ("NewNet", wifi.getSSID());

    // Next tick() executes deferred restart, not onStaConnected
    wifi.tick(2700);
    EXPECT_EQ(0, counter.connected);
}

TEST_F(WifiProvisioningTest, FallbackApInactivityGuardSkippedWhileProvisioning) {
    wifi.begin();
    wifi.tick(2000);
    wifi.tick(2001); // Setup AP ready at t=2001 (_lastApiRequestTime = 2001)
    ASSERT_TRUE(wifi.getAPMode());

    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);

    bool apAlivePastTimeout = false;
    crypto.onEncrypt = [&]() {
        // Advance beyond 1h inactivity timeout while provisioning is in progress
        wifi.tick(4000000);
        wifi.tick(4000001);
        apAlivePastTimeout = wifi.getAPMode();
    };

    MockWifiHttpRequest req("{\"ssid\":\"HomeNet\",\"pass\":\"secret123\"}");
    MockWifiHttpResponse resp;
    EXPECT_EQ(ESP_OK, connectHandler(&req, &resp));
    EXPECT_TRUE(apAlivePastTimeout);
}

TEST_F(WifiProvisioningTest, McpWifiForgetErasesCredentialsAndDefersRestart) {
    MCPToolRegistry registry;
    wifi.registerMCPTools(registry);
    const MCPToolEntry* forgetTool = registry.findTool("wifi_forget");
    ASSERT_NE(forgetTool, nullptr);

    wifi.updateWiFi("HomeNet", "secret123");
    wifi.tick(2000); // consume _reconnectRequested

    EventCounter counter;
    bus.subscribe(WifiEvents::WIFI_AP_STARTED, &EventCounter::onApStarted, &counter);

    JsonDocument argsDoc;
    JsonObject args = argsDoc.to<JsonObject>();
    JsonDocument resDoc;
    JsonObject res = resDoc.to<JsonObject>();
    forgetTool->handler(forgetTool->context, args, res);

    EXPECT_TRUE(res["success"].as<bool>());
    EXPECT_TRUE(res["isError"].isNull());
    EXPECT_FALSE(wifi.hasCredentials());
    EXPECT_FALSE(wifi.hasPassword());
    EXPECT_TRUE(keyManager.getKeyById("wifi_password").empty());

    // Subsequent tick runs deferred restart rather than ApStarting
    wifi.tick(3000);
    EXPECT_EQ(0, counter.apStarted);
}

TEST_F(WifiProvisioningTest, PersistenceFailureFailsClosedWithoutRamCommitOrReboot) {
    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    auto forgetHandler = findRoute("/api/wifi/forget", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);
    ASSERT_NE(forgetHandler, nullptr);

    // 1. KeyManager encryption failure during handleConnect
    crypto.failEncrypt = true;
    {
        MockWifiHttpRequest req("{\"ssid\":\"HomeNet\",\"pass\":\"secret123\"}");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(500, resp.lastCode);
    }
    crypto.failEncrypt = false;
    EXPECT_FALSE(wifi.hasCredentials());
    EXPECT_FALSE(wifi.hasPassword());
    {
        JsonDocument secDoc;
        JsonObject sec = secDoc.to<JsonObject>();
        wifi.serializeConfig(sec);
        EXPECT_STREQ("", sec["ssid"].as<const char*>());
    }

    // 2. ConfigManager save failure during handleConnect (replace wifi.json with directory)
    {
        std::error_code ec;
        std::filesystem::remove(ConfigRoot::getModFilePath("wifi").c_str(), ec);
        std::filesystem::create_directory(ConfigRoot::getModFilePath("wifi").c_str(), ec);
        MockWifiHttpRequest req("{\"ssid\":\"HomeNet\",\"pass\":\"secret123\"}");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req, &resp));
        EXPECT_EQ(500, resp.lastCode);
        EXPECT_FALSE(wifi.hasCredentials());
        std::filesystem::remove_all(ConfigRoot::getModFilePath("wifi").c_str(), ec);
    }

    // 3. Seed valid credentials, then fail ConfigManager during handleForget & MCP wifi_forget
    wifi.updateWiFi("StableNet", "stablepass");
    wifi.tick(2000);
    ASSERT_TRUE(wifi.hasCredentials());

    {
        std::error_code ec;
        std::filesystem::remove(ConfigRoot::getModFilePath("wifi").c_str(), ec);
        std::filesystem::create_directory(ConfigRoot::getModFilePath("wifi").c_str(), ec);

        MockWifiHttpRequest req("{}");
        MockWifiHttpResponse resp;
        EXPECT_EQ(ESP_FAIL, forgetHandler(&req, &resp));
        EXPECT_EQ(500, resp.lastCode);
        EXPECT_STREQ("StableNet", wifi.getSSID());
        EXPECT_TRUE(wifi.hasCredentials());

        MCPToolRegistry registry;
        wifi.registerMCPTools(registry);
        const MCPToolEntry* forgetTool = registry.findTool("wifi_forget");
        ASSERT_NE(forgetTool, nullptr);
        JsonDocument argsDoc, resDoc;
        JsonObject args = argsDoc.to<JsonObject>();
        JsonObject res = resDoc.to<JsonObject>();
        forgetTool->handler(forgetTool->context, args, res);
        EXPECT_FALSE(res["success"].as<bool>());
        EXPECT_TRUE(res["isError"].as<bool>());
        EXPECT_STREQ("StableNet", wifi.getSSID());

        std::filesystem::remove_all(ConfigRoot::getModFilePath("wifi").c_str(), ec);
    }
}

TEST_F(WifiProvisioningTest, PostForgetSucceedsForOpenNetworkWithoutPasswordKey) {
    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    auto forgetHandler = findRoute("/api/wifi/forget", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);
    ASSERT_NE(forgetHandler, nullptr);

    MockWifiHttpRequest connReq("{\"ssid\":\"OpenCafe\",\"pass\":\"\"}");
    MockWifiHttpResponse connResp;
    EXPECT_EQ(ESP_OK, connectHandler(&connReq, &connResp));
    EXPECT_EQ(200, connResp.lastCode);
    wifi.tick(2500); // clear _restartRequested

    MockWifiHttpRequest forgetReq("{}");
    MockWifiHttpResponse forgetResp;
    EXPECT_EQ(ESP_OK, forgetHandler(&forgetReq, &forgetResp));
    EXPECT_EQ(200, forgetResp.lastCode);
    EXPECT_FALSE(wifi.hasCredentials());
}

TEST_F(WifiProvisioningTest, ConcurrentRequestsRejectedWhileRestartPendingAndOversizedPasswordBounded) {
    auto connectHandler = findRoute("/api/wifi/connect", HTTP_POST);
    auto forgetHandler = findRoute("/api/wifi/forget", HTTP_POST);
    ASSERT_NE(connectHandler, nullptr);
    ASSERT_NE(forgetHandler, nullptr);

    // 70-char password exceeds char _wifiPass[65] (64 chars max); KeyManager must store
    // the exact 64-char truncated value matching _wifiPass.
    std::string longPass(70, 'A');
    std::string expectedPass(64, 'A');
    MockWifiHttpRequest req(std::string("{\"ssid\":\"HomeNet\",\"pass\":\"") + longPass + "\"}");
    MockWifiHttpResponse resp;
    EXPECT_EQ(ESP_OK, connectHandler(&req, &resp));
    EXPECT_EQ(200, resp.lastCode);
    EXPECT_EQ(expectedPass, keyManager.getKeyById("wifi_password"));

    // While _restartRequested is still pending (before tick() runs), follow-up
    // connect/forget/MCP/updateWiFi calls are rejected cleanly.
    {
        MockWifiHttpRequest req2("{\"ssid\":\"OtherNet\",\"pass\":\"pass1234\"}");
        MockWifiHttpResponse resp2;
        EXPECT_EQ(ESP_FAIL, connectHandler(&req2, &resp2));
        EXPECT_EQ(503, resp2.lastCode);
    }
    {
        MockWifiHttpRequest fReq("{}");
        MockWifiHttpResponse fResp;
        EXPECT_EQ(ESP_FAIL, forgetHandler(&fReq, &fResp));
        EXPECT_EQ(503, fResp.lastCode);
    }
    {
        MCPToolRegistry registry;
        wifi.registerMCPTools(registry);
        const MCPToolEntry* forgetTool = registry.findTool("wifi_forget");
        ASSERT_NE(forgetTool, nullptr);
        JsonDocument argsDoc, resDoc;
        JsonObject args = argsDoc.to<JsonObject>();
        JsonObject res = resDoc.to<JsonObject>();
        forgetTool->handler(forgetTool->context, args, res);
        EXPECT_TRUE(res["isError"].as<bool>());
    }
    wifi.updateWiFi("IgnoredNet", "ignored123");
    EXPECT_STREQ("HomeNet", wifi.getSSID());
}

TEST_F(WifiProvisioningTest, CopyAccessorsAndTestConnectionNullGuard) {
    wifi.setDefaultHostname("my-sensor");
    wifi.updateWiFi("MyLongNetworkName", "secret123");
    wifi.tick(2000);

    char buf[33] = {};
    wifi.copySSID(buf, sizeof(buf));
    EXPECT_STREQ("MyLongNetworkName", buf);
    wifi.copyHostname(buf, sizeof(buf));
    EXPECT_STREQ("my-sensor", buf);
    wifi.copyDefaultHostname(buf, sizeof(buf));
    EXPECT_STREQ("my-sensor", buf);
    wifi.copyAPSSID(buf, sizeof(buf));
    EXPECT_STREQ("my-sensor", buf);

    char tiny[5] = {};
    wifi.copySSID(tiny, sizeof(tiny));
    EXPECT_STREQ("MyLo", tiny);

    // Null/zero-length buffer guards must not crash
    wifi.copySSID(nullptr, 10);
    wifi.copyHostname(buf, 0);
    wifi.copyDefaultHostname(nullptr, 0);
    wifi.copyAPSSID(buf, 0);

    std::string ipOut;
    EXPECT_FALSE(wifi.testConnection(nullptr, "pass", ipOut));
    EXPECT_FALSE(wifi.testConnection("", "pass", ipOut));
}

// ---------------------------------------------------------------------------
// Issue #238: Silent Link-Loss Gateway Ping Watchdog & Issue #345 Coexistence
// ---------------------------------------------------------------------------

struct LinkLossCounter {
    int connected = 0;
    int disconnected = 0;
    int linkLoss = 0;
    static void onConn(const char*, const void*, void* ctx) { static_cast<LinkLossCounter*>(ctx)->connected++; }
    static void onDisc(const char*, const void*, void* ctx) { static_cast<LinkLossCounter*>(ctx)->disconnected++; }
    static void onLoss(const char*, const void*, void* ctx) { static_cast<LinkLossCounter*>(ctx)->linkLoss++; }
};

class WifiLinkLossTest : public ::testing::Test {
protected:
    void SetUp() override {
        WiFi.resetTestStubs();
    }
    void TearDown() override {
        WiFi.resetTestStubs();
    }
};

TEST_F(WifiLinkLossTest, HealthyIcmpAndTransientRecoveryStayReady) {
    WifiManager wifi;
    EventBus bus;
    LinkLossCounter counts;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &LinkLossCounter::onConn, &counts);
    bus.subscribe(WifiEvents::WIFI_DISCONNECTED, &LinkLossCounter::onDisc, &counts);
    bus.subscribe(WifiEvents::WIFI_LINK_LOSS, &LinkLossCounter::onLoss, &counts);
    wifi.setEventBus(&bus);

    JsonDocument doc;
    JsonObject sec = doc.to<JsonObject>();
    sec["ssid"] = "HomeNet";
    wifi.applyConfig(sec);

    wifi.begin();
    wifi.tick(0);
    wifi.tick(2500); // Init -> StaConnecting -> Ready on first StaConnecting tick (stub WL_CONNECTED)
    wifi.tick(3000);
    EXPECT_TRUE(wifi.isReady());
    EXPECT_EQ(counts.connected, 1);

    // Initial probe fires at 3000 + LINK_PROBE_INITIAL_DELAY_MS (2000) = 5000
    wifi.tick(5000);
    ASSERT_TRUE(wifi.isPingInFlightForTesting());
    wifi.simulatePingSuccessForTesting();
    wifi.tick(5100);
    EXPECT_TRUE(wifi.isGatewayIcmpSupportedForTesting());
    EXPECT_EQ(wifi.getPingConsecutiveFailuresForTesting(), 0);
    EXPECT_EQ(counts.linkLoss, 0);

    // Two transient failures followed by recovery must reset failures and stay Ready
    uint32_t t = 5100 + WifiManager::LINK_PROBE_INTERVAL_MS;
    wifi.tick(t);
    ASSERT_TRUE(wifi.isPingInFlightForTesting());
    wifi.simulatePingTimeoutForTesting();
    wifi.tick(t + 100);
    EXPECT_EQ(wifi.getPingConsecutiveFailuresForTesting(), 1);

    t += 100 + WifiManager::LINK_PROBE_RETRY_DELAY_MS;
    wifi.tick(t);
    ASSERT_TRUE(wifi.isPingInFlightForTesting());
    wifi.simulatePingTimeoutForTesting();
    wifi.tick(t + 100);
    EXPECT_EQ(wifi.getPingConsecutiveFailuresForTesting(), 2);

    t += 100 + WifiManager::LINK_PROBE_RETRY_DELAY_MS;
    wifi.tick(t);
    ASSERT_TRUE(wifi.isPingInFlightForTesting());
    wifi.simulatePingSuccessForTesting();
    wifi.tick(t + 100);
    EXPECT_EQ(wifi.getPingConsecutiveFailuresForTesting(), 0);
    EXPECT_EQ(counts.linkLoss, 0);
    EXPECT_TRUE(wifi.isReady());
}

TEST_F(WifiLinkLossTest, ThreeConsecutiveTimeoutsTriggerLinkLossAndSettleGuard) {
    WifiManager wifi;
    EventBus bus;
    LinkLossCounter counts;
    bus.subscribe(WifiEvents::WIFI_CONNECTED, &LinkLossCounter::onConn, &counts);
    bus.subscribe(WifiEvents::WIFI_DISCONNECTED, &LinkLossCounter::onDisc, &counts);
    bus.subscribe(WifiEvents::WIFI_LINK_LOSS, &LinkLossCounter::onLoss, &counts);
    wifi.setEventBus(&bus);

    JsonDocument doc;
    JsonObject sec = doc.to<JsonObject>();
    sec["ssid"] = "HomeNet";
    wifi.applyConfig(sec);

    wifi.begin();
    wifi.tick(0);
    wifi.tick(2500);
    wifi.tick(3000);
    // Establish ICMP works on this association
    wifi.tick(5000);
    wifi.simulatePingSuccessForTesting();
    wifi.tick(5100);
    EXPECT_TRUE(wifi.isGatewayIcmpSupportedForTesting());

    // Now simulate router silently dropping client (3 consecutive timeouts)
    uint32_t t = 5100 + WifiManager::LINK_PROBE_INTERVAL_MS;
    for (int i = 0; i < 3; ++i) {
        wifi.tick(t);
        ASSERT_TRUE(wifi.isPingInFlightForTesting());
        wifi.simulatePingTimeoutForTesting();
        t += 100;
        wifi.tick(t);
        t += WifiManager::LINK_PROBE_RETRY_DELAY_MS;
    }

    EXPECT_EQ(counts.linkLoss, 1);
    EXPECT_EQ(counts.disconnected, 1);
    EXPECT_EQ(WiFi.disconnect_call_count, 2); // 1 in begin() + 1 in triggerSilentLinkLoss_
    EXPECT_FALSE(wifi.isReady());
    EXPECT_FALSE(wifi.isGatewayPingSessionActiveForTesting());

    // Even if WL_CONNECTED stays stale for a tick right after async disconnect,
    // StaBackoff settle guard must NOT immediately bounce back to Ready!
    wifi.tick(t - WifiManager::LINK_PROBE_RETRY_DELAY_MS + 100);
    EXPECT_FALSE(wifi.isReady());
    EXPECT_EQ(counts.connected, 1);

    // Driver processes disconnect, then re-associates after settle window
    WiFi.stub_status = WL_DISCONNECTED;
    wifi.tick(t - WifiManager::LINK_PROBE_RETRY_DELAY_MS + 200);
    EXPECT_FALSE(wifi.isReady());

    WiFi.stub_status = WL_CONNECTED;
    wifi.tick(t - WifiManager::LINK_PROBE_RETRY_DELAY_MS + 1500);
    EXPECT_TRUE(wifi.isReady());
    EXPECT_EQ(counts.connected, 2);
}

TEST_F(WifiLinkLossTest, IcmpBlockingGatewayDisablesProbeWithoutFalseReconnect) {
    WifiManager wifi;
    EventBus bus;
    LinkLossCounter counts;
    bus.subscribe(WifiEvents::WIFI_DISCONNECTED, &LinkLossCounter::onDisc, &counts);
    bus.subscribe(WifiEvents::WIFI_LINK_LOSS, &LinkLossCounter::onLoss, &counts);
    wifi.setEventBus(&bus);

    JsonDocument doc;
    JsonObject sec = doc.to<JsonObject>();
    sec["ssid"] = "CorpNet";
    wifi.applyConfig(sec);

    wifi.begin();
    wifi.tick(0);
    wifi.tick(2500);
    wifi.tick(3000);

    // Gateway never answers ICMP from the very start of the association
    uint32_t t = 5000;
    for (int i = 0; i < 3; ++i) {
        wifi.tick(t);
        ASSERT_TRUE(wifi.isPingInFlightForTesting());
        wifi.simulatePingTimeoutForTesting();
        t += 100;
        wifi.tick(t);
        t += WifiManager::LINK_PROBE_RETRY_DELAY_MS;
    }

    EXPECT_TRUE(wifi.isPingDisabledForSessionForTesting());
    EXPECT_FALSE(wifi.isGatewayPingSessionActiveForTesting());
    EXPECT_EQ(counts.linkLoss, 0);
    EXPECT_EQ(counts.disconnected, 0);
    EXPECT_TRUE(wifi.isReady());
}

TEST_F(WifiLinkLossTest, AuthExpireIsConnectedDesyncAndOtaMaintenanceMode) {
    // 1. AuthExpire Arduino bug: WiFi.status() == WL_CONNECTED but isConnected() == false
    {
        WifiManager wifi;
        EventBus bus;
        LinkLossCounter counts;
        bus.subscribe(WifiEvents::WIFI_DISCONNECTED, &LinkLossCounter::onDisc, &counts);
        wifi.setEventBus(&bus);

        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = "HomeNet";
        wifi.applyConfig(sec);

        wifi.begin();
        wifi.tick(0);
        wifi.tick(2500);
        wifi.tick(3000);
        EXPECT_TRUE(wifi.isReady());

        WiFi.stub_is_connected = false; // Simulate esp_netif cleared bits while status() stays WL_CONNECTED
        wifi.tick(4000);
        EXPECT_EQ(counts.disconnected, 1);
        wifi.tick(15000); // > STA_LINK_LOSS_GRACE_MS -> leaves Ready to retry
        EXPECT_FALSE(wifi.isReady());
    }

    // 2. OtaMaintenance mode suppresses gateway ping entirely
    {
        WiFi.resetTestStubs();
        WifiManager wifi;
        wifi.setOtaMaintenanceMode(true);

        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = "HomeNet";
        wifi.applyConfig(sec);

        wifi.begin();
        wifi.tick(0);
        wifi.tick(2500);
        wifi.tick(3000);
        wifi.tick(5000);
        wifi.tick(70000);
        EXPECT_FALSE(wifi.isGatewayPingSessionActiveForTesting());
        EXPECT_FALSE(wifi.isPingInFlightForTesting());
    }
}

TEST_F(WifiLinkLossTest, RadioCoexistenceWindowAndAsyncScanSelfHeal) {
    WifiManager wifi;
    JsonDocument doc;
    JsonObject sec = doc.to<JsonObject>();
    sec["ssid"] = "HomeNet";
    wifi.applyConfig(sec);

    WiFi.stub_status = WL_DISCONNECTED;
    wifi.begin();
    wifi.tick(0);
    wifi.tick(2500); // Starts StaConnecting (attempt 1 -> 15 s coex cap)
    EXPECT_TRUE(wifi.isRadioContending());

    wifi.tick(10000);
    EXPECT_TRUE(wifi.isRadioContending());

    wifi.tick(18000); // Past 15 s cap, still within 30 s StaConnecting
    EXPECT_FALSE(wifi.isRadioContending());

    wifi.tick(33000); // Timed out -> StaBackoff
    EXPECT_FALSE(wifi.isRadioContending());

    // Advance past 5 s backoff -> attempt 2 (retry -> 10 s coex cap)
    wifi.tick(39000);
    EXPECT_TRUE(wifi.isRadioContending());
    wifi.tick(50000); // Past 10 s cap
    EXPECT_FALSE(wifi.isRadioContending());

    // Connected -> Ready, not contending
    WiFi.stub_status = WL_CONNECTED;
    wifi.tick(51000);
    EXPECT_TRUE(wifi.isReady());
    EXPECT_FALSE(wifi.isRadioContending());

    // Active WiFi scan stops ping and marks radio contending until scanComplete != WIFI_SCAN_RUNNING
    wifi.tick(53000);
    EXPECT_TRUE(wifi.isPingInFlightForTesting());

    WiFi.stub_scan_complete = WIFI_SCAN_FAILED;
    PsychicHttpServer server;
    wifi.registerRoutes(server);
    PsychicHttpRequestCallback scanHandler = nullptr;
    for (const auto& r : server.routes) {
        if (r.uri == "/api/wifi/scan") scanHandler = r.handler;
    }
    ASSERT_NE(scanHandler, nullptr);
    class DummyReq : public PsychicRequest {};
    class DummyResp : public PsychicResponse {
    public:
        esp_err_t send(int, const char*, const char*) override { return ESP_OK; }
    };
    DummyReq req;
    DummyResp resp;
    WiFi.stub_scan_complete = WIFI_SCAN_FAILED;
    scanHandler(&req, &resp);
    WiFi.stub_scan_complete = WIFI_SCAN_RUNNING;
    wifi.tick(53100);
    EXPECT_TRUE(wifi.isRadioContending());
    EXPECT_FALSE(wifi.isGatewayPingSessionActiveForTesting());

    // Simulate browser tab closed before polling results -> tick self-heals when scanComplete != RUNNING
    WiFi.stub_scan_complete = 0;
    wifi.tick(54000);
    EXPECT_FALSE(wifi.isRadioContending());
}

// ---------------------------------------------------------------------------
// Issue #200: 802.11k/v Active Roaming Tests
// ---------------------------------------------------------------------------

namespace {

void dispatchStaConnected(const char* ssid, const uint8_t bssid[6], uint8_t channel = 6) {
    wifi_event_sta_connected_t ev{};
    const size_t len = strlen(ssid);
    ev.ssid_len = static_cast<uint8_t>(len > 32 ? 32 : len);
    memcpy(ev.ssid, ssid, ev.ssid_len);
    memcpy(ev.bssid, bssid, 6);
    ev.channel = channel;
    esp_event_stub_dispatch(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, &ev);
}

void dispatchRssiLow(int32_t rssi) {
    wifi_event_bss_rssi_low_t ev{};
    ev.rssi = rssi;
    esp_event_stub_dispatch(WIFI_EVENT, WIFI_EVENT_STA_BSS_RSSI_LOW, &ev);
}

class WifiRoamingTest : public ::testing::Test {
protected:
    void SetUp() override {
        WiFi.resetTestStubs();
        esp_event_stub().reset();
        esp_wifi_stub().reset();
        esp_rrm_stub().reset();
        esp_wnm_stub().reset();
    }
    void TearDown() override {
        WiFi.resetTestStubs();
        esp_event_stub().reset();
        esp_wifi_stub().reset();
        esp_rrm_stub().reset();
        esp_wnm_stub().reset();
    }

    void connectReady(WifiManager& wifi, const char* ssid = "MeshNet", uint32_t startMs = 0) {
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = ssid;
        wifi.applyConfig(sec);
        wifi.begin();
        wifi.tick(startMs);
        wifi.tick(startMs + 2500); // Init -> StaConnecting
        wifi.tick(startMs + 2600); // StaConnecting -> Ready (stub WL_CONNECTED)
        ASSERT_TRUE(wifi.isReady());
    }
};

} // namespace

TEST_F(WifiRoamingTest, ConfigDefaultsClampingRoundTripAndReset) {
    WifiManager wifi;
    EXPECT_TRUE(wifi.isRoamEnabled());
    EXPECT_EQ(WifiManager::RSSI_THRESHOLD_DEFAULT, wifi.getRssiThreshold());
    EXPECT_EQ(0u, wifi.getRoamCount());
    EXPECT_FALSE(wifi.isRrmSupported());
    EXPECT_FALSE(wifi.isBtmSupported());

    // Clamp bounds [-95, -50]
    EXPECT_EQ(-95, WifiManager::clampRssiThreshold(-120));
    EXPECT_EQ(-95, WifiManager::clampRssiThreshold(-95));
    EXPECT_EQ(-72, WifiManager::clampRssiThreshold(-72));
    EXPECT_EQ(-50, WifiManager::clampRssiThreshold(-50));
    EXPECT_EQ(-50, WifiManager::clampRssiThreshold(-10));
    EXPECT_EQ(-50, WifiManager::clampRssiThreshold(0));

    // Apply out-of-range low + disable roaming
    {
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["roamEnabled"] = false;
        sec["rssiThreshold"] = -120;
        wifi.applyConfig(sec);
        EXPECT_FALSE(wifi.isRoamEnabled());
        EXPECT_EQ(-95, wifi.getRssiThreshold());
    }

    // Apply out-of-range high + enable roaming
    {
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["roamEnabled"] = true;
        sec["rssiThreshold"] = -20;
        wifi.applyConfig(sec);
        EXPECT_TRUE(wifi.isRoamEnabled());
        EXPECT_EQ(-50, wifi.getRssiThreshold());
    }

    // Round-trip serialization
    {
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = "MeshNet";
        sec["roamEnabled"] = false;
        sec["rssiThreshold"] = -82;
        wifi.applyConfig(sec);

        JsonDocument outDoc;
        JsonObject outSec = outDoc.to<JsonObject>();
        wifi.serializeConfig(outSec);
        ASSERT_TRUE(outSec["roamEnabled"].is<bool>());
        ASSERT_TRUE(outSec["rssiThreshold"].is<int>());
        EXPECT_FALSE(outSec["roamEnabled"].as<bool>());
        EXPECT_EQ(-82, outSec["rssiThreshold"].as<int>());

        WifiManager restored;
        restored.applyConfig(outSec);
        EXPECT_FALSE(restored.isRoamEnabled());
        EXPECT_EQ(-82, restored.getRssiThreshold());
    }

    // resetConfig restores roaming defaults
    wifi.resetConfig();
    EXPECT_TRUE(wifi.isRoamEnabled());
    EXPECT_EQ(WifiManager::RSSI_THRESHOLD_DEFAULT, wifi.getRssiThreshold());
    EXPECT_EQ(0u, wifi.getRoamCount());
}

TEST_F(WifiRoamingTest, ConnectStationSets11kvFlagsAndKeeps11rOff) {
    // Default (roamEnabled = true): rm_enabled=1, btm_enabled=1, ft_enabled=0
    {
        WifiManager wifi;
        esp_wifi_stub().config.sta.ft_enabled = 1; // Ensure ft_enabled is explicitly cleared
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = "MeshNet";
        wifi.applyConfig(sec);
        wifi.begin();
        wifi.tick(0);
        wifi.tick(2500); // Init -> StaConnecting -> connectStation()

        EXPECT_EQ(1, esp_wifi_stub().getConfigCalls);
        EXPECT_EQ(1, esp_wifi_stub().setConfigCalls);
        EXPECT_EQ(1, esp_wifi_stub().connectCalls);
        EXPECT_EQ(WIFI_ALL_CHANNEL_SCAN, esp_wifi_stub().config.sta.scan_method);
        EXPECT_EQ(WIFI_CONNECT_AP_BY_SIGNAL, esp_wifi_stub().config.sta.sort_method);
        EXPECT_EQ(1u, esp_wifi_stub().config.sta.rm_enabled);
        EXPECT_EQ(1u, esp_wifi_stub().config.sta.btm_enabled);
        EXPECT_EQ(0u, esp_wifi_stub().config.sta.ft_enabled);
    }

    // Disabled (roamEnabled = false): rm_enabled=0, btm_enabled=0, ft_enabled=0
    {
        esp_wifi_stub().reset();
        esp_event_stub().reset();
        WifiManager wifi;
        esp_wifi_stub().config.sta.rm_enabled = 1;
        esp_wifi_stub().config.sta.btm_enabled = 1;
        esp_wifi_stub().config.sta.ft_enabled = 1;
        JsonDocument doc;
        JsonObject sec = doc.to<JsonObject>();
        sec["ssid"] = "MeshNet";
        sec["roamEnabled"] = false;
        wifi.applyConfig(sec);
        wifi.begin();
        wifi.tick(0);
        wifi.tick(2500);

        EXPECT_EQ(0u, esp_wifi_stub().config.sta.rm_enabled);
        EXPECT_EQ(0u, esp_wifi_stub().config.sta.btm_enabled);
        EXPECT_EQ(0u, esp_wifi_stub().config.sta.ft_enabled);
    }
}

TEST_F(WifiRoamingTest, EventHandlersRegisterIdempotentlyAndUnregisterOnDestroy) {
    {
        WifiManager wifi;
        wifi.begin();
        EXPECT_EQ(2, esp_event_stub().activeHandlerCount());
        wifi.begin(); // Must not double-register
        EXPECT_EQ(2, esp_event_stub().activeHandlerCount());
        EXPECT_EQ(2, esp_event_stub().registerCalls);
    }
    EXPECT_EQ(0, esp_event_stub().activeHandlerCount());
    EXPECT_EQ(2, esp_event_stub().unregisterCalls);
}

TEST_F(WifiRoamingTest, RssiLowDeferredToTickWithRrmAndBtmQueries) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = true;
    esp_wnm_stub().btmSupported = true;
    connectReady(wifi);

    const uint8_t bssid1[6] = {0xAA, 0xBB, 0xCC, 0x00, 0x00, 0x01};
    dispatchStaConnected("MeshNet", bssid1, 6);
    EXPECT_TRUE(wifi.isRrmSupported());
    EXPECT_TRUE(wifi.isBtmSupported());
    EXPECT_EQ(0u, wifi.getRoamCount());
    EXPECT_EQ(1, esp_wifi_stub().setRssiThresholdCalls);
    EXPECT_EQ(-75, esp_wifi_stub().lastRssiThreshold);

    // Event callback must ONLY set the atomic flag — zero RRM/WNM/WiFi calls inside handler
    dispatchRssiLow(-78);
    EXPECT_TRUE(wifi.isPendingRssiLowForTesting());
    EXPECT_EQ(0, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(0, esp_wnm_stub().btmQueryCalls);
    EXPECT_EQ(1, esp_wifi_stub().setRssiThresholdCalls);

    // tick() services the pending flag, sends both queries, and steps threshold down by 5 dB
    wifi.tick(3000);
    EXPECT_FALSE(wifi.isPendingRssiLowForTesting());
    EXPECT_EQ(1, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(1, esp_wnm_stub().btmQueryCalls);
    EXPECT_EQ(REASON_RSSI, esp_wnm_stub().lastQueryReason);
    EXPECT_EQ(nullptr, esp_wnm_stub().lastBtmCandidates);
    EXPECT_EQ(0, esp_wnm_stub().lastCandList);
    EXPECT_EQ(-80, wifi.getActiveRssiThresholdForTesting());
    EXPECT_EQ(-80, esp_wifi_stub().lastRssiThreshold);
    EXPECT_EQ(2, esp_wifi_stub().setRssiThresholdCalls);
    EXPECT_TRUE(wifi.isRoamCooldownActiveForTesting());
}

TEST_F(WifiRoamingTest, UnsupportedApIsPureNoOpWithNoFallbackReconnect) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = false;
    esp_wnm_stub().btmSupported = false;
    connectReady(wifi);

    const uint8_t bssid1[6] = {0xAA, 0xBB, 0xCC, 0x00, 0x00, 0x01};
    dispatchStaConnected("LegacyAP", bssid1, 1);
    EXPECT_FALSE(wifi.isRrmSupported());
    EXPECT_FALSE(wifi.isBtmSupported());

    const int disconnectsBefore = WiFi.disconnect_call_count;
    const int connectsBefore = esp_wifi_stub().connectCalls;
    dispatchRssiLow(-80);
    wifi.tick(3000);

    EXPECT_EQ(0, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(0, esp_wnm_stub().btmQueryCalls);
    EXPECT_EQ(disconnectsBefore, WiFi.disconnect_call_count);
    EXPECT_EQ(connectsBefore, esp_wifi_stub().connectCalls);
    EXPECT_EQ(-80, wifi.getActiveRssiThresholdForTesting());
    EXPECT_EQ(-80, esp_wifi_stub().lastRssiThreshold);
}

TEST_F(WifiRoamingTest, CooldownSuppressesThrashingAndHandlesMillisWrap) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = true;
    esp_wnm_stub().btmSupported = true;
    const uint32_t t0 = 0xFFFFFF00u - 3000u; // Next tick(t0 + 3000) == 0xFFFFFF00u (near 32-bit wrap)
    connectReady(wifi, "MeshNet", t0);

    const uint8_t bssid1[6] = {0xAA, 0xBB, 0xCC, 0x00, 0x00, 0x01};
    dispatchStaConnected("MeshNet", bssid1, 6);

    // First RSSI low at 0xFFFFFF00u fires queries and steps -75 -> -80
    dispatchRssiLow(-76);
    wifi.tick(0xFFFFFF00u);
    EXPECT_EQ(1, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(1, esp_wnm_stub().btmQueryCalls);
    EXPECT_EQ(-80, wifi.getActiveRssiThresholdForTesting());

    // After millis() wraps to 0x00001000u (elapsed = 4352 ms < 60000 ms), query must be suppressed
    // while threshold steps down to -85 -> -90 -> -95 -> -95 (clamped).
    dispatchRssiLow(-82);
    wifi.tick(0x00001000u);
    EXPECT_EQ(1, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(1, esp_wnm_stub().btmQueryCalls);
    EXPECT_EQ(-85, wifi.getActiveRssiThresholdForTesting());

    dispatchRssiLow(-86);
    wifi.tick(0x00002000u);
    EXPECT_EQ(-90, wifi.getActiveRssiThresholdForTesting());

    dispatchRssiLow(-92);
    wifi.tick(0x00003000u);
    EXPECT_EQ(-95, wifi.getActiveRssiThresholdForTesting());

    dispatchRssiLow(-96);
    wifi.tick(0x00004000u);
    EXPECT_EQ(-95, wifi.getActiveRssiThresholdForTesting());
    EXPECT_EQ(-95, esp_wifi_stub().lastRssiThreshold);
    EXPECT_EQ(1, esp_rrm_stub().neighborReportReqCalls);

    // Past 60000 ms after wrap: 0xFFFFFF00u + 60160 = 0x0000EA00u
    wifi.tick(0x0000EA00u);
    EXPECT_FALSE(wifi.isRoamCooldownActiveForTesting());
    EXPECT_EQ(-75, wifi.getActiveRssiThresholdForTesting());
    EXPECT_EQ(-75, esp_wifi_stub().lastRssiThreshold);

    // New RSSI low after cooldown expiry triggers queries again
    dispatchRssiLow(-77);
    wifi.tick(0x0000EB00u);
    EXPECT_EQ(2, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(2, esp_wnm_stub().btmQueryCalls);
}

TEST_F(WifiRoamingTest, RoamCountIncrementsOnlyOnSameSsidBssidChangeAndResetsThreshold) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = true;
    esp_wnm_stub().btmSupported = true;
    connectReady(wifi, "MeshNet");

    const uint8_t bssidA[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x01};
    const uint8_t bssidB[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x02};
    const uint8_t bssidC[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x03};

    // Initial connect: roamCount stays 0
    dispatchStaConnected("MeshNet", bssidA, 1);
    EXPECT_EQ(0u, wifi.getRoamCount());

    // Step threshold down via RSSI low
    dispatchRssiLow(-78);
    wifi.tick(3000);
    EXPECT_EQ(-80, wifi.getActiveRssiThresholdForTesting());

    // Same SSID, same BSSID (reconnect): roamCount stays 0
    dispatchStaConnected("MeshNet", bssidA, 1);
    EXPECT_EQ(0u, wifi.getRoamCount());
    EXPECT_EQ(-75, wifi.getActiveRssiThresholdForTesting());
    EXPECT_EQ(-75, esp_wifi_stub().lastRssiThreshold);

    // Same SSID, different BSSID (roam): roamCount increments to 1
    dispatchRssiLow(-78);
    wifi.tick(4000);
    dispatchStaConnected("MeshNet", bssidB, 11);
    EXPECT_EQ(1u, wifi.getRoamCount());
    EXPECT_EQ(-75, wifi.getActiveRssiThresholdForTesting());
    EXPECT_FALSE(wifi.isPendingRssiLowForTesting());

    // Different SSID, different BSSID: roamCount does NOT increment
    dispatchStaConnected("OtherNet", bssidC, 6);
    EXPECT_EQ(1u, wifi.getRoamCount());
}

TEST_F(WifiRoamingTest, OtaMaintenanceModeSuppressesRoamingQueries) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = true;
    esp_wnm_stub().btmSupported = true;
    connectReady(wifi);

    const uint8_t bssid1[6] = {0xAA, 0xBB, 0xCC, 0x00, 0x00, 0x01};
    dispatchStaConnected("MeshNet", bssid1, 6);

    // Trigger RSSI low then enter OTA maintenance mode before tick()
    dispatchRssiLow(-80);
    wifi.setOtaMaintenanceMode(true);
    EXPECT_FALSE(wifi.isPendingRssiLowForTesting());

    dispatchRssiLow(-82);
    wifi.tick(3000);
    EXPECT_FALSE(wifi.isPendingRssiLowForTesting());
    EXPECT_EQ(0, esp_rrm_stub().neighborReportReqCalls);
    EXPECT_EQ(0, esp_wnm_stub().btmQueryCalls);
}

TEST_F(WifiRoamingTest, StatusEndpointAndMcpToolExposeRoamingTelemetry) {
    WifiManager wifi;
    esp_rrm_stub().rrmSupported = true;
    esp_wnm_stub().btmSupported = true;

    WiFi.stub_rssi = -67;
    WiFi.stub_channel = 11;
    WiFi.stub_bssid = "12:34:56:78:9A:BC";

    JsonDocument cfgDoc;
    JsonObject cfgSec = cfgDoc.to<JsonObject>();
    cfgSec["ssid"] = "MeshNet";
    cfgSec["roamEnabled"] = true;
    cfgSec["rssiThreshold"] = -72;
    wifi.applyConfig(cfgSec);
    wifi.begin();
    wifi.tick(0);
    wifi.tick(2500);
    wifi.tick(2600);

    const uint8_t bssidA[6] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0x01};
    const uint8_t bssidB[6] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    dispatchStaConnected("MeshNet", bssidA, 1);
    dispatchStaConnected("MeshNet", bssidB, 11);

    // REST GET /api/wifi/status
    PsychicHttpServer server;
    wifi.registerRoutes(server);
    PsychicHttpRequestCallback statusHandler = nullptr;
    for (const auto& r : server.routes) {
        if (r.uri == "/api/wifi/status" && r.method == HTTP_GET) {
            statusHandler = r.handler;
            break;
        }
    }
    ASSERT_NE(statusHandler, nullptr);

    MockWifiHttpRequest req;
    MockWifiHttpResponse resp;
    EXPECT_EQ(ESP_OK, statusHandler(&req, &resp));
    EXPECT_EQ(200, resp.lastCode);

    JsonDocument parsed;
    ASSERT_EQ(DeserializationError::Ok, deserializeJson(parsed, resp.lastBody));
    EXPECT_STREQ("STA", parsed["mode"].as<const char*>());
    EXPECT_STREQ("MeshNet", parsed["ssid"].as<const char*>());
    EXPECT_STREQ("12:34:56:78:9A:BC", parsed["bssid"].as<const char*>());
    EXPECT_EQ(11, parsed["channel"].as<int>());
    EXPECT_EQ(-67, parsed["rssi"].as<int>());
    EXPECT_TRUE(parsed["rrmSupported"].as<bool>());
    EXPECT_TRUE(parsed["btmSupported"].as<bool>());
    EXPECT_TRUE(parsed["roamEnabled"].as<bool>());
    EXPECT_EQ(-72, parsed["rssiThreshold"].as<int>());
    EXPECT_EQ(1u, parsed["roamCount"].as<uint32_t>());

    // MCP wifi_get_status
    MCPToolRegistry registry;
    wifi.registerMCPTools(registry);
    const MCPToolEntry* statusTool = registry.findTool("wifi_get_status");
    ASSERT_NE(statusTool, nullptr);
    JsonDocument argsDoc, resDoc;
    JsonObject args = argsDoc.to<JsonObject>();
    JsonObject res = resDoc.to<JsonObject>();
    statusTool->handler(statusTool->context, args, res);
    EXPECT_TRUE(res["connected"].as<bool>());
    EXPECT_STREQ("12:34:56:78:9A:BC", res["bssid"].as<const char*>());
    EXPECT_EQ(11, res["channel"].as<int>());
    EXPECT_EQ(-67, res["rssi"].as<int>());
    EXPECT_TRUE(res["rrmSupported"].as<bool>());
    EXPECT_TRUE(res["btmSupported"].as<bool>());
    EXPECT_TRUE(res["roamEnabled"].as<bool>());
    EXPECT_EQ(-72, res["rssiThreshold"].as<int>());
    EXPECT_EQ(1u, res["roamCount"].as<uint32_t>());
}

TEST_F(WifiRoamingTest, EventStubMatchesDistinctBasePointerAndCanonicalWifiEvent) {
    int callCount = 0;
    auto handler = [](void* arg, esp_event_base_t, int32_t, void*) {
        ++(*static_cast<int*>(arg));
    };

    esp_event_handler_instance_t inst = nullptr;
    ASSERT_EQ(ESP_OK, esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_BSS_RSSI_LOW, handler, &callCount, &inst));

    // Canonical WIFI_EVENT symbol matches
    esp_event_stub_dispatch(WIFI_EVENT, WIFI_EVENT_STA_BSS_RSSI_LOW, nullptr);
    EXPECT_EQ(1, callCount);

    // Separately allocated buffer with identical name (distinct pointer address) also matches
    char separateBase[] = "WIFI_EVENT";
    ASSERT_NE(static_cast<const void*>(WIFI_EVENT), static_cast<const void*>(separateBase));
    esp_event_stub_dispatch(separateBase, WIFI_EVENT_STA_BSS_RSSI_LOW, nullptr);
    EXPECT_EQ(2, callCount);

    // Unrelated base name does not match
    char otherBase[] = "IP_EVENT";
    esp_event_stub_dispatch(otherBase, WIFI_EVENT_STA_BSS_RSSI_LOW, nullptr);
    EXPECT_EQ(2, callCount);

    ASSERT_EQ(ESP_OK, esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_BSS_RSSI_LOW, inst));
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

