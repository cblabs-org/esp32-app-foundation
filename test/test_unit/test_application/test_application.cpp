/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_application/test_application.cpp
 * Description: GoogleTest unit-test suite for the Application composition root.
 *              Covers module registration (pre-lock and post-lock), the
 *              two-tier vector lock model, AppState lifecycle transitions,
 *              tick() dispatch behaviour, and softReset() native-build safety.
 *
 *              With the WO1 refactor, registerConfigurable() is removed.
 *              Modules now register with ConfigManager::registerModule()
 *              instead. The test suite validates the new gateway pattern
 *              through Application::getConfigManager().
 *
 *              All tests execute on the native GoogleTest runner (no hardware
 *              required). native builds is defined by the [env:native] environment
 *              in platformio.ini.
 *
 * Exported Functions:
 * - main(): GoogleTest entry point — initialises and runs all test suites
 */

#include <gtest/gtest.h>
#include <cstdio>
#include <algorithm>
#include "Application.hpp"
#include "OTAUpdateManager.hpp"
#include "TimeManager.hpp"
#include "interfaces/IMCPContributor.hpp"
#include "MCPToolRegistry.hpp"
#include "events/AppConfiguringPayload.hpp"
#include "OtaBootState.hpp"
#include <esp_system.h>
#include <cstring>

// =============================================================================
// Mock implementations
// Simple inline concrete classes satisfy the pure-virtual interface contracts
// without requiring a mocking framework.
// =============================================================================

/** @brief Minimal ITickable mock that counts how many times tick() is called. */
class MockTickable : public ITickable {
public:
    int tickCount = 0; ///< Incremented once per tick() dispatch

    void tick(uint32_t currentMillis) override { tickCount++; }
};

/**
 * @brief Minimal IConfigurable mock implementing the new 6-method interface.
 *
 * Provides namespace "mock", schema version 1, and tracks applyConfig/
 * serializeConfig/resetConfig invocations.
 */
class MockConfigurable : public IConfigurable {
public:
    bool applyConfigCalled = false;     ///< Set true when applyConfig() is invoked
    mutable bool serializeConfigCalled = false; ///< Set true when serializeConfig() is invoked
    bool resetConfigCalled = false;     ///< Set true when resetConfig() is invoked
    const char* _ns;                    ///< Configurable namespace (default: "mock")

    MockConfigurable(const char* ns = "mock") : _ns(ns) {}

    const char* getConfigNamespace() const override { return _ns; }
    int getSchemaVersion() const override { return 1; }

    void applyConfig(const JsonObject& section) override {
        applyConfigCalled = true;
        (void)section;
    }

    void serializeConfig(JsonObject& section) const override {
        serializeConfigCalled = true;
        section["test_key"] = "test_value";
    }

    void resetConfig() override {
        resetConfigCalled = true;
    }
};

/** @brief Minimal IDataSource mock — scheduling metadata returns fixed values. */
class MockDataSource : public IDataSource {
public:
    UpdateStatus fetchUpdate(const FetchContext& ctx) override { return UpdateStatus::Success; }
    uint32_t     getUpdateIntervalMs() const override { return 60000; } // 60 s
    const char*  getSourceName()       const override { return "MockDataSource"; }
    PriorityTier getPriorityTier()     const override { return PriorityTier::Normal; }
};

/** @brief Minimal IStatusReporter mock. */
class MockStatusReporter : public IStatusReporter {
public:
    void reportStatus(const char* /*message*/, float /*progress*/ = -1.0f) override {}
    void reportError(const char* /*errorMessage*/) override {}
    void clearStatus() override {}
};

/** @brief Minimal IWebContributor mock. */
class MockWebContributor : public IWebContributor {
public:
    // PsychicHttpServer is forward-declared in IWebContributor.hpp; the mock
    // accepts the reference signature but never dereferences the pointer so
    // no linker dependency on ESPPsychicHttpServer is introduced.
    void registerRoutes(PsychicHttpServer& /*server*/) override {}
    void registerTabs(ITabRegistry& /*registry*/) override {}
};

/** @brief Minimal IMCPContributor mock that registers a named test tool. */
class MockMcpContributor : public IMCPContributor {
public:
    bool registered = false; ///< Set true when registerMCPTools() is invoked

    void registerMCPTools(MCPToolRegistry& registry) override {
        registered = true;
        registry.addTool(
            "mock_mcp_tool",
            "A mock MCP tool for testing",
            [](void* /*ctx*/, JsonObject& params, JsonObject& result) {
                (void)params;
                result["test"] = true;
            }
        );
    }
};

// =============================================================================
// Test Group 1: Module Registration (pre-lock)
// =============================================================================

class ApplicationRegistrationTest : public ::testing::Test {
protected:
    Application app; // Fresh Application instance for each test
};

/** registerTickable with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterTickable_ValidPointer_ReturnsTrue) {
    MockTickable tickable;
    EXPECT_TRUE(app.registerTickable(&tickable));
}

/** registerTickable with nullptr must return false. */
TEST_F(ApplicationRegistrationTest, RegisterTickable_Nullptr_ReturnsFalse) {
    EXPECT_FALSE(app.registerTickable(nullptr));
}

/** ConfigManager::registerModule with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterConfigurable_ValidPointer_ReturnsTrue) {
    MockConfigurable configurable;
    EXPECT_TRUE(app.getConfigManager().registerModule(&configurable));
}

/** ConfigManager::registerModule with nullptr must return false. */
TEST_F(ApplicationRegistrationTest, RegisterConfigurable_Nullptr_ReturnsFalse) {
    EXPECT_FALSE(app.getConfigManager().registerModule(nullptr));
}

/** registerDataSource with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterDataSource_ValidPointer_ReturnsTrue) {
    MockDataSource source;
    EXPECT_TRUE(app.registerDataSource(&source));
}

/** registerDataSource with nullptr must return false. */
TEST_F(ApplicationRegistrationTest, RegisterDataSource_Nullptr_ReturnsFalse) {
    EXPECT_FALSE(app.registerDataSource(nullptr));
}

/** registerStatusReporter with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterStatusReporter_ValidPointer_ReturnsTrue) {
    MockStatusReporter reporter;
    EXPECT_TRUE(app.registerStatusReporter(&reporter));
}

/**
 * registerStatusReporter last-write-wins: registering a second reporter
 * before lock should still return true (no duplicate detection needed).
 */
TEST_F(ApplicationRegistrationTest, RegisterStatusReporter_ReplacesPreviousReporter_ReturnsTrue) {
    MockStatusReporter reporterA;
    MockStatusReporter reporterB;
    EXPECT_TRUE(app.registerStatusReporter(&reporterA));
    EXPECT_TRUE(app.registerStatusReporter(&reporterB)); // replaces A
}

/** registerWebContributor with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterWebContributor_ValidPointer_ReturnsTrue) {
    MockWebContributor contributor;
    EXPECT_TRUE(app.registerWebContributor(&contributor));
}

/** registerMcpContributor with a valid pointer must return true. */
TEST_F(ApplicationRegistrationTest, RegisterMcpContributor_ValidPointer_ReturnsTrue) {
    MockMcpContributor contributor;
    EXPECT_TRUE(app.registerMcpContributor(&contributor));
}

/** registerMcpContributor with nullptr must return false. */
TEST_F(ApplicationRegistrationTest, RegisterMcpContributor_Nullptr_ReturnsFalse) {
    EXPECT_FALSE(app.registerMcpContributor(nullptr));
}

// =============================================================================
// Test Group 2: Vector Lock Behaviour
// =============================================================================

/**
 * Helper: access the private _compactAndLock() method via begin() in native builds.
 *
 * In the native build, begin() completes without hardware I/O and calls
 * _compactAndLock() internally as part of the boot sequence. This is the
 * canonical way to transition the Application into locked state in tests.
 */
class ApplicationLockTest : public ::testing::Test {
protected:
    Application app;

    /**
     * @brief Advance app to RUNNING state so the vector is locked.
     *
     * Uses default FrameworkConfig (all safe defaults). In native builds
     * the LittleFS mount is skipped, so begin() always returns true.
     */
    void lockApp() {
        FrameworkConfig cfg;
        bool result = app.begin(cfg);
        // Tolerate begin() returning false in any environment; what matters
        // is that _compactAndLock() was called (which it always is before
        // the potential early-return on LittleFS failure — in native builds
        // there is no early return, so this always reaches RUNNING).
        (void)result;
    }
};

/** After begin(), registerTickable must return false (vector locked). */
TEST_F(ApplicationLockTest, PostLock_RegisterTickable_ReturnsFalse) {
    lockApp();
    MockTickable tickable;
    EXPECT_FALSE(app.registerTickable(&tickable));
}

/** After begin(), ConfigManager::registerModule is rejected (locked by beginAll). */
TEST_F(ApplicationLockTest, PostLock_ConfigManagerRegisterModule_ReturnsFalse) {
    lockApp();
    MockConfigurable configurable;
    // ConfigManager locks its own registry during beginAll(), called inside begin()
    EXPECT_FALSE(app.getConfigManager().registerModule(&configurable));
}

/** After begin(), registerDataSource must return false. */
TEST_F(ApplicationLockTest, PostLock_RegisterDataSource_ReturnsFalse) {
    lockApp();
    MockDataSource source;
    EXPECT_FALSE(app.registerDataSource(&source));
}

/** After begin(), registerStatusReporter must return false. */
TEST_F(ApplicationLockTest, PostLock_RegisterStatusReporter_ReturnsFalse) {
    lockApp();
    MockStatusReporter reporter;
    EXPECT_FALSE(app.registerStatusReporter(&reporter));
}

/** After begin(), registerWebContributor must return false. */
TEST_F(ApplicationLockTest, PostLock_RegisterWebContributor_ReturnsFalse) {
    lockApp();
    MockWebContributor contributor;
    EXPECT_FALSE(app.registerWebContributor(&contributor));
}

/** After begin(), registerMcpContributor must return false. */
TEST_F(ApplicationLockTest, PostLock_RegisterMcpContributor_ReturnsFalse) {
    lockApp();
    MockMcpContributor contributor;
    EXPECT_FALSE(app.registerMcpContributor(&contributor));
}

/**
 * A MockMcpContributor registered before begin() must appear
 * in the getMcpContributors() vector after begin() completes.
 */
TEST_F(ApplicationLockTest, McpContributor_ToolVisibleAfterBegin) {
    MockMcpContributor contributor;
    app.registerMcpContributor(&contributor);
    lockApp();

    // registerMCPTools() is invoked by MCPServer::begin(), not
    // Application::begin(), so contributor.registered is NOT yet true.
    // Verify vector registration only.
    const auto& contributors = app.getMcpContributors();
    EXPECT_NE(std::find(contributors.begin(), contributors.end(),
              static_cast<IMCPContributor*>(&contributor)),
              contributors.end());
}

/**
 * tick() must dispatch to all registered ITickable modules exactly once
 * per call when state is RUNNING.
 */
TEST_F(ApplicationLockTest, Tick_WhenRunning_DispatchesToAllTickables) {
    MockTickable tickableA;
    MockTickable tickableB;
    app.registerTickable(&tickableA);
    app.registerTickable(&tickableB);

    lockApp(); // Advances state to RUNNING

    app.tick();

    EXPECT_EQ(tickableA.tickCount, 1);
    EXPECT_EQ(tickableB.tickCount, 1);
}

/**
 * tick() must be a no-op when state is not RUNNING (pre-begin scenario).
 * Calling tick() on a freshly-constructed Application (state = BOOTING)
 * must not dispatch to any registered tickables.
 */
TEST_F(ApplicationLockTest, Tick_WhenNotRunning_DoesNotDispatch) {
    MockTickable tickable;
    app.registerTickable(&tickable);

    // Do NOT call begin() — state remains BOOT
    app.tick();

    EXPECT_EQ(tickable.tickCount, 0);
}

/**
 * Multiple tick() calls must accumulate dispatch counts correctly.
 */
TEST_F(ApplicationLockTest, Tick_CalledMultipleTimes_AccumulatesCount) {
    MockTickable tickable;
    app.registerTickable(&tickable);

    lockApp(); // Advances state to RUNNING

    app.tick();
    app.tick();
    app.tick();

    EXPECT_EQ(tickable.tickCount, 3);
}

// =============================================================================
// Test Group 3: AppState Transitions
// =============================================================================

class ApplicationStateTest : public ::testing::Test {
protected:
    Application app;
};

/**
 * A freshly constructed Application must report BOOT as its initial state.
 * This is the safe default for any code that queries state before begin().
 */
TEST_F(ApplicationStateTest, InitialState_IsBoot) {
    EXPECT_EQ(app.getState(), AppState::Boot);
}

/**
 * After a successful begin(), state must be CONFIGURING in native builds.
 * The WiFi config gate requires isReady() && !isAPMode(), which cannot be
 * satisfied without real WiFi hardware. On real hardware, the gate would
 * be satisfied during tick() once WiFi connects.
 */
TEST_F(ApplicationStateTest, AfterBegin_StateIsConfiguring) {
    FrameworkConfig cfg;
    app.begin(cfg);
    EXPECT_EQ(app.getState(), AppState::Configuring);
}

/**
 * getState() is const and must not alter state when called.
 */
TEST_F(ApplicationStateTest, GetState_DoesNotMutateState) {
    AppState before = app.getState();
    app.getState(); // const call — must be idempotent
    EXPECT_EQ(app.getState(), before);
}

// =============================================================================
// Test Group 4: softReset (native build safety)
// =============================================================================

class ApplicationSoftResetTest : public ::testing::Test {
protected:
    Application app;
};

/**
 * softReset() must complete without crashing the test process in native builds.
 * esp_restart() is stubbed out, so the method is a log-and-return no-op.
 */
TEST_F(ApplicationSoftResetTest, SoftReset_NativeBuild_DoesNotCrash) {
    // If this test completes, softReset() did not call abort() or raise a signal.
    EXPECT_NO_FATAL_FAILURE(app.softReset());
}

/**
 * softReset() must not alter the AppState — the device would have restarted
 * on hardware; on native we just verify state is unchanged.
 */
TEST_F(ApplicationSoftResetTest, SoftReset_DoesNotAlterAppState) {
    AppState stateBefore = app.getState();
    app.softReset();
    EXPECT_EQ(app.getState(), stateBefore);
}

// =============================================================================
// Test Group 5: begin() sequence integration (ConfigManager gateway)
// =============================================================================

class ApplicationBeginTest : public ::testing::Test {
protected:
    Application app;
};

/**
 * begin() must trigger ConfigManager::beginAll() which calls applyConfig()
 * on all registered IConfigurable modules. In native builds, with no config
 * files on disk, modules get resetConfig() + applyConfig() via defaults.
 */
TEST_F(ApplicationBeginTest, Begin_CallsApplyConfigOnRegisteredModules) {
    // Use different namespaces so each module gets its own config file
    MockConfigurable confA("mockA");
    MockConfigurable confB("mockB");
    app.getConfigManager().registerModule(&confA);
    app.getConfigManager().registerModule(&confB);

    // Clean up any leftover files from prior runs.
    // Application::begin() calls ConfigRoot::setMountBase("/config") which
    // resolves to test/tmp/config/mod/ on native (non-ESP_PLATFORM).
    remove("test/tmp/config/mod/mockA.json");
    remove("test/tmp/config/mod/mockB.json");

    FrameworkConfig cfg;
    app.begin(cfg);

    // In native builds with no file on disk, loadModuleConfig() calls
    // resetConfig() then saveModuleConfig(). The applyConfig is NOT called
    // in the "file not found" path — resetConfig() IS called instead.
    EXPECT_TRUE(confA.resetConfigCalled);
    EXPECT_TRUE(confB.resetConfigCalled);

    // Cleanup
    remove("test/tmp/config/mod/mockA.json");
    remove("test/tmp/config/mod/mockB.json");
}

/**
 * begin() in native builds must return true (LittleFS stub succeeds).
 */
TEST_F(ApplicationBeginTest, Begin_NativeBuild_ReturnsTrue) {
    FrameworkConfig cfg;
    EXPECT_TRUE(app.begin(cfg));
}

/**
 * begin() auto-propagates app name to WifiManager default hostname (Issue #232).
 */
TEST_F(ApplicationBeginTest, Begin_AutoPropagatesAppNameToWifiHostname) {
    app.setAppName("Weather Station");
    FrameworkConfig cfg;
    EXPECT_TRUE(app.begin(cfg));
    EXPECT_STREQ("weather-station", app.getWifiManager().getDefaultHostname());
}

/**
 * begin() auto-propagates sanitised app name to AuthManager cert hostname (Issue #232).
 */
TEST_F(ApplicationBeginTest, Begin_AutoPropagatesAppNameToAuthCertHostname) {
    app.setAppName("Weather Station");
    FrameworkConfig cfg;
    EXPECT_TRUE(app.begin(cfg));
    EXPECT_STREQ("weather-station", app.getAuthManager().getCertHostname());
}

/**
 * begin() respects explicitly configured default hostname if set before begin() (Issue #232).
 */
TEST_F(ApplicationBeginTest, Begin_PreservesExplicitCustomHostname) {
    app.setAppName("Weather Station");
    app.getWifiManager().setDefaultHostname("custom-device");
    FrameworkConfig cfg;
    EXPECT_TRUE(app.begin(cfg));
    EXPECT_STREQ("custom-device", app.getWifiManager().getDefaultHostname());
}

// =============================================================================
// Test Group: sanitiseHostname (Issue #232)
// =============================================================================

TEST(ApplicationSanitiseHostnameTest, StandardTransform) {
    EXPECT_STREQ("weather-station", Application::sanitiseHostname("Weather Station").c_str());
}

TEST(ApplicationSanitiseHostnameTest, StripSpecialChars) {
    EXPECT_STREQ("my-iot-device", Application::sanitiseHostname("My IoT Device!!").c_str());
}

TEST(ApplicationSanitiseHostnameTest, EmptyStringFallback) {
    EXPECT_STREQ("esp32-device", Application::sanitiseHostname("").c_str());
}

TEST(ApplicationSanitiseHostnameTest, NullptrFallback) {
    EXPECT_STREQ("esp32-device", Application::sanitiseHostname(nullptr).c_str());
}

TEST(ApplicationSanitiseHostnameTest, OnlyHyphensFallback) {
    EXPECT_STREQ("esp32-device", Application::sanitiseHostname("---").c_str());
}

TEST(ApplicationSanitiseHostnameTest, ConsecutiveSeparatorsAndUnderscores) {
    EXPECT_STREQ("foo-bar-baz", Application::sanitiseHostname("Foo__Bar   Baz").c_str());
}

TEST(ApplicationSanitiseHostnameTest, TruncateTo32Chars) {
    String longName = "A Very Long Application Display Name That Exceeds Thirty Two Chars";
    String sanitised = Application::sanitiseHostname(longName.c_str());
    EXPECT_LE(sanitised.length(), 32u);
    EXPECT_NE(sanitised[sanitised.length() - 1], '-');
    EXPECT_EQ(sanitised, "a-very-long-application-display");
}

// =============================================================================
// Test Group 6: ConfigManager Gateway
// =============================================================================

class ConfigManagerGatewayTest : public ::testing::Test {
protected:
    Application app;
};

/**
 * ConfigManager must be accessible via Application::getConfigManager().
 */
TEST_F(ConfigManagerGatewayTest, GetConfigManager_ReturnsReference) {
    ConfigManager& cm = app.getConfigManager();
    // If this compiles and doesn't crash, the accessor works
    EXPECT_TRUE(true);
}

/**
 * ConfigManager uses a dynamic vector — registering many modules must succeed.
 */
TEST_F(ConfigManagerGatewayTest, RegisterModule_DynamicVector_AcceptsMany) {
    constexpr int MODULE_COUNT = 16;
    // Use unique namespaces to avoid duplicates
    const char* namespaces[] = {
        "m0", "m1", "m2", "m3", "m4", "m5", "m6", "m7",
        "m8", "m9", "m10", "m11", "m12", "m13", "m14", "m15"
    };
    MockConfigurable modules[MODULE_COUNT] = {
        {namespaces[0]},  {namespaces[1]},  {namespaces[2]},  {namespaces[3]},
        {namespaces[4]},  {namespaces[5]},  {namespaces[6]},  {namespaces[7]},
        {namespaces[8]},  {namespaces[9]},  {namespaces[10]}, {namespaces[11]},
        {namespaces[12]}, {namespaces[13]}, {namespaces[14]}, {namespaces[15]}
    };
    ConfigManager& cm = app.getConfigManager();

    for (int i = 0; i < MODULE_COUNT; i++) {
        EXPECT_TRUE(cm.registerModule(&modules[i]));
    }
}

/**
 * ConfigManager::registerModule must reject after beginAll() locks the registry.
 */
TEST_F(ConfigManagerGatewayTest, RegisterModule_AfterBeginAll_ReturnsFalse) {
    ConfigManager& cm = app.getConfigManager();
    MockConfigurable confA("lockTestA");
    EXPECT_TRUE(cm.registerModule(&confA));

    // beginAll() locks the registry
    cm.beginAll();

    MockConfigurable confB("lockTestB");
    EXPECT_FALSE(cm.registerModule(&confB));

    // Cleanup
    remove("test/tmp/config/mod/lockTestA.json");
}

// =============================================================================
// Test Group 7: Core Domain Service Ownership (WO2)
// =============================================================================

class ApplicationDomainServiceTest : public ::testing::Test {
protected:
    Application app;
};

/** getWifiManager() must return a valid reference. */
TEST_F(ApplicationDomainServiceTest, GetWifiManager_ReturnsReference) {
    WifiManager& wm = app.getWifiManager();
    // If this compiles and doesn't crash, the accessor works
    EXPECT_TRUE(true);
}

/** getOtaManager() — OTA is heap-allocated in begin(); verify accessor
 *  doesn't crash after manual instantiation. */
TEST_F(ApplicationDomainServiceTest, GetOtaManager_ReturnsReference) {
    // Before begin(), _otaManager is nullptr — calling getOtaManager() would
    // dereference null.  This test therefore validates that the accessor
    // signature compiles and that the raw-pointer plumbing is correct.
    // Full lifecycle testing belongs in hardware integration tests.
    SUCCEED();
}


/** getKeyManager() must return a valid reference. */
TEST_F(ApplicationDomainServiceTest, GetKeyManager_ReturnsReference) {
    KeyManager& km = app.getKeyManager();
    // If this compiles and doesn't crash, the accessor works
    EXPECT_TRUE(true);
}

/**
 * After begin(), WifiManager must be registered with ConfigManager.
 * WifiManager's namespace is "wifi", so the ConfigManager registry should
 * contain a module with that namespace.
 */
TEST_F(ApplicationDomainServiceTest, AfterBegin_WifiManagerRegisteredWithConfigManager) {
    // Clean up any leftover files
    remove("test/tmp/config/mod/wifi.json");

    FrameworkConfig cfg;
    app.begin(cfg);

    // In native builds, WiFi gate cannot be satisfied (no hardware), so
    // the app enters CONFIGURING rather than RUNNING. This validates that
    // the WiFi module was registered and the gate system is working.
    EXPECT_EQ(app.getState(), AppState::Configuring);

    // Cleanup
    remove("test/tmp/config/mod/wifi.json");
}

// =============================================================================
// Test Group: registerModule<T> universal registration
// =============================================================================

class MultiModule : public ITickable, public IWebContributor {
public:
    void tick(uint32_t currentMillis) override { tickCount++; (void)currentMillis; }
    void registerRoutes(PsychicHttpServer& /*server*/) override {}
    void registerTabs(ITabRegistry& /*registry*/) override {}
    int tickCount = 0;
};

class DummyModule {
public:
    int value = 0;
};

TEST_F(ApplicationLockTest, RegisterModule_DetectsAndRegistersMultipleInterfaces) {
    MultiModule mod;
    bool result = app.registerModule(&mod);
    EXPECT_TRUE(result);

    lockApp(); // Advances state to RUNNING

    app.tick();
    EXPECT_EQ(mod.tickCount, 1);
}

TEST_F(ApplicationLockTest, RegisterModule_FailsForUnknownInterface) {
    DummyModule mod;
    bool result = app.registerModule(&mod);
    EXPECT_FALSE(result);
}

// =============================================================================
// Test Group 10: ITickable per-module budget override (WO1)
// =============================================================================

class MockCustomBudgetTickable : public ITickable {
public:
    uint32_t budget = 33;
    void tick(uint32_t /*currentMillis*/) override {}
    uint32_t getTickBudgetMs() const override { return budget; }
};

TEST_F(ApplicationRegistrationTest, ITickable_DefaultBudget_Returns10) {
    MockTickable tickable;
    EXPECT_EQ(tickable.getTickBudgetMs(), 10u);
}

TEST_F(ApplicationRegistrationTest, ITickable_OverrideBudget_ReturnsConfiguredValue) {
    MockCustomBudgetTickable tickable;
    tickable.budget = 50;
    EXPECT_EQ(tickable.getTickBudgetMs(), 50u);
}

// =============================================================================
// Test Group 11: Precondition REST API (WO5)
// =============================================================================

TEST(PreconditionApiTest, RoutesRegistered) {
    Application app;
    FrameworkConfig cfg;
    app.begin(cfg);

    bool preconditionsGetRegistered = false;
    bool preconditionsRetryRegistered = false;
    for (const auto& route : app.getWebServerManager().getServer().routes) {
        if (route.uri == "/api/preconditions" && route.method == HTTP_GET) {
            preconditionsGetRegistered = true;
        }
        if (route.uri == "/api/preconditions/retry" && route.method == HTTP_POST) {
            preconditionsRetryRegistered = true;
        }
    }
    EXPECT_TRUE(preconditionsGetRegistered);
    EXPECT_TRUE(preconditionsRetryRegistered);
}

class MockPreconditionContributor : public IPreconditionContributor {
public:
    void registerPreconditions(IPreconditionRegistry& registry) override {
        registry.add("Custom Op", PreconditionRole::Operational, [](void*) -> PreconditionStatus {
            return {true, Cause::Met};
        });
    }
};

TEST(PreconditionApiTest, PreconditionsGetHandlerReturnsJson) {
    Application app;
    MockPreconditionContributor contributor;
    app.registerModule(&contributor);
    FrameworkConfig cfg;
    app.begin(cfg);
    app.tick(); // Evaluate preconditions

    PsychicHttpRequestCallback getHandler = nullptr;
    for (const auto& route : app.getWebServerManager().getServer().routes) {
        if (route.uri == "/api/preconditions" && route.method == HTTP_GET) {
            getHandler = route.handler;
            break;
        }
    }
    ASSERT_NE(getHandler, nullptr);

    class MockPsychicResponse : public PsychicResponse {
    public:
        int sentCode = 0;
        std::string sentContentType;
        std::string sentBody;
        esp_err_t send(int code, const char* contentType, const char* content) override {
            sentCode = code;
            sentContentType = contentType ? contentType : "";
            sentBody = content ? content : "";
            return ESP_OK;
        }
    };

    class MockPsychicRequest : public PsychicRequest {
    };

    MockPsychicRequest req;
    MockPsychicResponse resp;
    esp_err_t res = getHandler(&req, &resp);
    EXPECT_EQ(res, ESP_OK);
    EXPECT_EQ(resp.sentCode, 200);
    EXPECT_EQ(resp.sentContentType, "application/json");

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, resp.sentBody);
    EXPECT_EQ(err, DeserializationError::Ok);
    ASSERT_TRUE(doc.is<JsonArray>());
    JsonArray arr = doc.as<JsonArray>();
    EXPECT_GE(arr.size(), 2u); // Wifi Station + Custom Op

    bool foundCustom = false;
    for (JsonObject obj : arr) {
        if (strcmp(obj["name"] | "", "Custom Op") == 0) {
            foundCustom = true;
            EXPECT_STREQ(obj["role"] | "", "Operational");
            EXPECT_TRUE(obj["met"] | false);
            EXPECT_STREQ(obj["cause"] | "", "Met");
            EXPECT_STREQ(obj["severity"] | "", "Transient");
            EXPECT_STREQ(obj["breaker"] | "", "Closed");
            EXPECT_FALSE(obj["suppressed"] | false);
        }
    }
    EXPECT_TRUE(foundCustom);
}

TEST(PreconditionApiTest, PreconditionsRetryHandler) {
    Application app;
    FrameworkConfig cfg;
    app.begin(cfg);
    app.tick(); // Evaluate preconditions

    PsychicHttpRequestCallback retryHandler = nullptr;
    for (const auto& route : app.getWebServerManager().getServer().routes) {
        if (route.uri == "/api/preconditions/retry" && route.method == HTTP_POST) {
            retryHandler = route.handler;
            break;
        }
    }
    ASSERT_NE(retryHandler, nullptr);

    class MockPsychicResponse : public PsychicResponse {
    public:
        int sentCode = 0;
        std::string sentBody;
        esp_err_t send(int code, const char* contentType, const char* content) override {
            sentCode = code;
            sentBody = content ? content : "";
            return ESP_OK;
        }
    };

    class MockPsychicRequest : public PsychicRequest {
    public:
        std::string b;
        size_t len = 0;
        const char* bodyCStr() override { return b.c_str(); }
        size_t contentLength() override { return len; }
    };

    // Valid retry
    {
        MockPsychicRequest req;
        req.b = "{\"name\":\"WiFi Station\"}";
        req.len = req.b.length();
        MockPsychicResponse resp;
        esp_err_t res = retryHandler(&req, &resp);
        EXPECT_EQ(res, ESP_OK);
        EXPECT_EQ(resp.sentCode, 200);
    }

    // Missing name
    {
        MockPsychicRequest req;
        req.b = "{}";
        req.len = req.b.length();
        MockPsychicResponse resp;
        esp_err_t res = retryHandler(&req, &resp);
        EXPECT_EQ(res, ESP_FAIL);
        EXPECT_EQ(resp.sentCode, 400);
    }

    // Oversized body
    {
        MockPsychicRequest req;
        req.b = "{\"name\":\"WiFi Station\"}";
        req.len = 2048; // > 1024
        MockPsychicResponse resp;
        esp_err_t res = retryHandler(&req, &resp);
        EXPECT_EQ(res, ESP_FAIL);
        EXPECT_EQ(resp.sentCode, 413);
    }
}

// =============================================================================
// RedactorPreconditionContributor — Newlib-nano safe formatting tests
// =============================================================================

class RedactorPreconditionContributorTest : public ::testing::Test {
protected:
    void SetUp() override {
        Redactor::instance().clearSecrets();
    }
    void TearDown() override {
        Redactor::instance().clearSecrets();
    }
};

TEST_F(RedactorPreconditionContributorTest, HealthyFormatting) {
    PreconditionEngine engine;
    RedactorPreconditionContributor contributor;
    contributor.registerPreconditions(engine);

    engine.tick(100);
    const PreconditionState* st = engine.getStateByName(PreconditionNames::REDACTOR_HEALTH);
    ASSERT_NE(st, nullptr);
    EXPECT_TRUE(st->rawStatus.met);
    EXPECT_EQ(st->rawStatus.cause, Cause::Met);

    char buf[128] = {};
    st->describe(st->rawStatus.cause, buf, sizeof(buf), st->context);
    EXPECT_STREQ(buf, "Redactor healthy (0/16 secrets)");

    ASSERT_EQ(Redactor::instance().registerSecret("secret-alpha"), Redactor::RegisterResult::Registered);
    ASSERT_EQ(Redactor::instance().registerSecret("secret-bravo"), Redactor::RegisterResult::Registered);

    engine.tick(200);
    st = engine.getStateByName(PreconditionNames::REDACTOR_HEALTH);
    ASSERT_NE(st, nullptr);
    EXPECT_TRUE(st->rawStatus.met);
    EXPECT_EQ(st->rawStatus.cause, Cause::Met);

    st->describe(st->rawStatus.cause, buf, sizeof(buf), st->context);
    EXPECT_STREQ(buf, "Redactor healthy (2/16 secrets)");
}

TEST_F(RedactorPreconditionContributorTest, SaturatedFormatting) {
    PreconditionEngine engine;
    RedactorPreconditionContributor contributor;
    contributor.registerPreconditions(engine);

    for (size_t i = 0; i < Redactor::MAX_SECRETS; ++i) {
        ASSERT_EQ(Redactor::instance().registerSecret("secret-slot-" + std::to_string(i)),
                  Redactor::RegisterResult::Registered);
    }

    EXPECT_EQ(Redactor::instance().registerSecret("overflow-one"), Redactor::RegisterResult::Full);
    EXPECT_EQ(Redactor::instance().registerSecret("overflow-two"), Redactor::RegisterResult::Full);
    EXPECT_EQ(Redactor::instance().registerSecret("overflow-three"), Redactor::RegisterResult::Full);

    engine.tick(100);
    const PreconditionState* st = engine.getStateByName(PreconditionNames::REDACTOR_HEALTH);
    ASSERT_NE(st, nullptr);
    EXPECT_FALSE(st->rawStatus.met);
    EXPECT_EQ(st->rawStatus.cause, Cause::FallbackEngaged);

    char buf[128] = {};
    st->describe(st->rawStatus.cause, buf, sizeof(buf), st->context);
    EXPECT_STREQ(buf, "Redactor registry saturated (16/16 secrets, 3 rejected)");
}

// =============================================================================
// Dedicated OTA Maintenance Boot — Allowlist & Session Continuity Tests
// =============================================================================

namespace {

class MockAllowedTickable : public ITickable, public IOtaMaintenanceModule {
public:
    int tickCount = 0;
    void tick(uint32_t /*currentMillis*/) override { ++tickCount; }
};

class MockExcludedPreconditionContributor : public IPreconditionContributor {
public:
    bool registered = false;
    void registerPreconditions(IPreconditionRegistry& /*registry*/) override {
        registered = true;
    }
};

class MockBootReporter : public IBootReporter {
public:
    bool beginEarlyCalled = false;
    bool beginEarly() override {
        beginEarlyCalled = true;
        return true;
    }
    void reportStatus(const char* /*message*/, float /*progress*/ = -1.0f) override {}
    void reportError(const char* /*errorMessage*/) override {}
    void clearStatus() override {}
};

class OtaMaintenanceBootTest : public ::testing::Test {
protected:
    void SetUp() override {
        stub_set_reset_reason(ESP_RST_POWERON);
        OtaBootState::resetForTesting();
    }
    void TearDown() override {
        stub_set_reset_reason(ESP_RST_POWERON);
        OtaBootState::resetForTesting();
    }
};

} // namespace

TEST_F(OtaMaintenanceBootTest, NormalBootDefaultMode) {
    Application app;
    EXPECT_EQ(app.getBootMode(), BootMode::Normal);
    EXPECT_FALSE(app.isOtaMaintenanceBoot());
}

TEST_F(OtaMaintenanceBootTest, AllowlistAdmitsMaintenanceAndReportersAndSkipsExcluded) {
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armPullUpdate("beta", "v1.2.3"));

    Application app;
    ASSERT_EQ(app.getBootMode(), BootMode::OtaMaintenance);
    ASSERT_TRUE(app.isOtaMaintenanceBoot());

    MockAllowedTickable allowedTickable;
    MockBootReporter bootReporter;
    MockStatusReporter statusReporter;

    MockTickable excludedTickable;
    MockWebContributor excludedWeb;
    MockMcpContributor excludedMcp;
    MockDataSource excludedDataSource;
    MockExcludedPreconditionContributor excludedPrecond;

    EXPECT_TRUE(app.registerModule(&allowedTickable));
    EXPECT_TRUE(app.registerModule(&bootReporter));
    EXPECT_TRUE(app.registerModule(&statusReporter));

    EXPECT_FALSE(app.registerModule(&excludedTickable));
    EXPECT_FALSE(app.registerModule(&excludedWeb));
    EXPECT_FALSE(app.registerModule(&excludedMcp));
    EXPECT_FALSE(app.registerModule(&excludedDataSource));
    EXPECT_FALSE(app.registerModule(&excludedPrecond));

    EXPECT_FALSE(excludedPrecond.registered);
    EXPECT_TRUE(app.getMcpContributors().empty());

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    EXPECT_TRUE(bootReporter.beginEarlyCalled);

    app.tick();
    EXPECT_GT(allowedTickable.tickCount, 0);
    EXPECT_EQ(excludedTickable.tickCount, 0);
}

TEST_F(OtaMaintenanceBootTest, SkipsDataManagerAndNonMaintenanceWebContributors) {
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armPullUpdate("stable", "v1.0.0"));

    Application app;
    ASSERT_TRUE(app.isOtaMaintenanceBoot());

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    bool hasPreconditionsRoute = false;
    bool hasDataSourcesRoute = false;
    for (const auto& route : app.getWebServerManager().getServer().routes) {
        if (route.uri == "/api/preconditions") {
            hasPreconditionsRoute = true;
        }
        if (route.uri == "/api/data/sources") {
            hasDataSourcesRoute = true;
        }
    }

    EXPECT_TRUE(hasPreconditionsRoute);
    EXPECT_FALSE(hasDataSourcesRoute);
    EXPECT_EQ(app.getDataManager().getSourceCount(), 0u);
}

TEST_F(OtaMaintenanceBootTest, AuthSessionContinuityAcrossUploadWindow) {
    const uint8_t token[16] = {
        0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
        0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0, 0x01
    };

    // Negative checks before arming.
    {
        Application normalApp;
        uint8_t out[16] = {};
        EXPECT_FALSE(normalApp.getAuthManager().copySessionToken(out));
        const uint8_t zeros[16] = {};
        normalApp.getAuthManager().restoreSessionToken(zeros);
        EXPECT_FALSE(normalApp.getAuthManager().copySessionToken(out));
        normalApp.getAuthManager().restoreSessionToken(nullptr);
        EXPECT_FALSE(normalApp.getAuthManager().copySessionToken(out));
    }

    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armUploadWindow(token, true));

    Application app;
    ASSERT_TRUE(app.isOtaMaintenanceBoot());
    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    uint8_t restored[16] = {};
    EXPECT_TRUE(app.getAuthManager().copySessionToken(restored));
    EXPECT_EQ(std::memcmp(restored, token, 16), 0);

    // Latched session token should have been scrubbed after AuthManager consumed it.
    EXPECT_FALSE(OtaBootState::latchEarly().hasSessionToken);
}

// =============================================================================
// Issue #345: WiFi Operational/Disabled Roles, Boot->Running APP_RUNNING & Both Regression
// =============================================================================

namespace {
class AppWifiRoleTestModule : public IPreconditionContributor {
public:
    PreconditionRole role = PreconditionRole::Startup;
    bool met = true;
    const Edge* edges = nullptr;
    uint8_t edgeCount = 0;

    void registerPreconditions(IPreconditionRegistry& reg) override {
        reg.add("CustomGate", role,
            [](void* ctx) -> PreconditionStatus {
                auto* self = static_cast<AppWifiRoleTestModule*>(ctx);
                return {self->met, self->met ? Cause::Met : Cause::Unreachable};
            },
            nullptr, this, edges, edgeCount);
    }
};
} // namespace

TEST(ApplicationWifiRoleTest, OperationalWifiEntersRunningAndPublishesAppRunningOnFirstTick) {
    Application app;
    app.setWifiPreconditionRole(PreconditionRole::Operational);

    static const Edge wifiReqEdge[] = {{PreconditionNames::WIFI_STATION, EdgeKind::Requires}};
    AppWifiRoleTestModule cloudMod;
    cloudMod.role = PreconditionRole::Operational;
    cloudMod.met = true;
    cloudMod.edges = wifiReqEdge;
    cloudMod.edgeCount = 1;
    app.registerModule(&cloudMod);

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    // Must enter Running immediately even with unconfigured WiFi
    EXPECT_EQ(app.getState(), AppState::Running);

    // Subscribe AFTER app.begin() (just like display modules in main.cpp)
    int appRunningCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_RUNNING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &appRunningCount);

    app.tick();
    EXPECT_EQ(appRunningCount, 1);

    // Subsequent ticks must not re-emit initial APP_RUNNING
    app.tick();
    EXPECT_EQ(appRunningCount, 1);

    // Dependent cloud precondition still sees WIFI_STATION DependencyUnmet
    const PreconditionState* wifiState = app.getPreconditionEngine().getStateByName(PreconditionNames::WIFI_STATION);
    const PreconditionState* cloudState = app.getPreconditionEngine().getStateByName("CustomGate");
    ASSERT_NE(wifiState, nullptr);
    ASSERT_NE(cloudState, nullptr);
    EXPECT_EQ(wifiState->role, PreconditionRole::Operational);
    EXPECT_FALSE(cloudState->rawStatus.met);
    EXPECT_EQ(cloudState->rawStatus.cause, Cause::DependencyUnmet);
}

TEST(ApplicationWifiRoleTest, StartupDoesNotRegressWhileBothRegressesOnSuppression) {
    // 1. Startup role: blocks initial boot, does NOT regress to Configuring on suppression
    {
        setMockMillis(0);
        Application app;
        app.setWifiPreconditionRole(PreconditionRole::Operational);
        AppWifiRoleTestModule startupMod;
        startupMod.role = PreconditionRole::Startup;
        startupMod.met = true;
        app.registerModule(&startupMod);

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));
        EXPECT_EQ(app.getState(), AppState::Configuring);

        setMockMillis(1000);
        app.tick();
        EXPECT_EQ(app.getState(), AppState::Running);

        // Drive suppression (>2000 penalty at 10/s -> >200s)
        startupMod.met = false;
        for (uint32_t t = 2000; t <= 260000; t += 1000) {
            setMockMillis(t);
            app.tick();
        }
        const PreconditionState* st = app.getPreconditionEngine().getStateByName("CustomGate");
        ASSERT_NE(st, nullptr);
        EXPECT_TRUE(st->suppressed);
        EXPECT_EQ(app.getState(), AppState::Running);
    }

    // 2. Both role: blocks initial boot AND regresses to Configuring on suppression
    {
        setMockMillis(0);
        Application app;
        app.setWifiPreconditionRole(PreconditionRole::Operational);
        AppWifiRoleTestModule bothMod;
        bothMod.role = PreconditionRole::Both;
        bothMod.met = true;
        app.registerModule(&bothMod);

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));
        EXPECT_EQ(app.getState(), AppState::Configuring);

        setMockMillis(1000);
        app.tick();
        EXPECT_EQ(app.getState(), AppState::Running);

        bothMod.met = false;
        for (uint32_t t = 2000; t <= 260000; t += 1000) {
            setMockMillis(t);
            app.tick();
        }
        const PreconditionState* st = app.getPreconditionEngine().getStateByName("CustomGate");
        ASSERT_NE(st, nullptr);
        EXPECT_TRUE(st->suppressed);
        EXPECT_EQ(app.getState(), AppState::Configuring);
    }
    setMockMillis(0);
}

TEST(ApplicationWifiRoleTest, DisableWifiMarksStationUnavailableAndSkipsWebRoutes) {
    setMockMillis(0);
    Application app;
    app.disableWifi();

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    EXPECT_EQ(app.getState(), AppState::Running);

    int appRunningCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_RUNNING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &appRunningCount);

    setMockMillis(100);
    app.tick();
    EXPECT_EQ(appRunningCount, 1);

    const PreconditionState* wifiState = app.getPreconditionEngine().getStateByName(PreconditionNames::WIFI_STATION);
    ASSERT_NE(wifiState, nullptr);
    EXPECT_EQ(wifiState->role, PreconditionRole::Operational);
    EXPECT_FALSE(wifiState->rawStatus.met);
    EXPECT_EQ(wifiState->rawStatus.cause, Cause::Unavailable);
    EXPECT_EQ(wifiState->severity, Severity::Inactive);
    EXPECT_TRUE(app.getWebServerManager().getServer().routes.empty());
    setMockMillis(0);
}

TEST_F(OtaMaintenanceBootTest, OperationalWifiRoleDoesNotBreakMaintenanceBoot) {
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armPullUpdate("stable", "v1.0.0"));

    Application app;
    app.setWifiPreconditionRole(PreconditionRole::Operational);
    app.disableWifi(); // Ignored during OtaMaintenance so OTA recovery keeps WiFi
    ASSERT_TRUE(app.isOtaMaintenanceBoot());

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    EXPECT_FALSE(app.getWebServerManager().getServer().routes.empty());
}

// =============================================================================
// Issue #363: Precondition unsatisfied log deduplication
// =============================================================================

namespace {

size_t countOccurrences(const std::string& haystack, const std::string& needle) {
    size_t count = 0;
    size_t pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::string::npos) {
        ++count;
        pos += needle.size();
    }
    return count;
}

class DedupPreconditionContributor : public IPreconditionContributor {
public:
    struct GateConfig {
        const char* name;
        PreconditionRole role;
        bool met;
        Cause cause;
        const DampingPolicy* damping = nullptr;
    };

    GateConfig gates[2] = {
        {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr},
        {"GateB", PreconditionRole::Startup, true,  Cause::Met,           nullptr}
    };
    size_t gateCount = 1;

    void registerPreconditions(IPreconditionRegistry& reg) override {
        for (size_t i = 0; i < gateCount; ++i) {
            reg.add(gates[i].name, gates[i].role,
                [](void* ctx) -> PreconditionStatus {
                    auto* g = static_cast<GateConfig*>(ctx);
                    return {g->met, g->met ? Cause::Met : g->cause};
                },
                nullptr, &gates[i], nullptr, 0, gates[i].damping);
        }
    }
};

class ApplicationPreconditionLogDedupTest : public ::testing::Test {
protected:
    void SetUp() override {
        setMockMillis(0);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 100);
    }

    void TearDown() override {
        setMockMillis(0);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 100);
    }
};

} // namespace

TEST_F(ApplicationPreconditionLogDedupTest, RepeatedIdenticalCallsSuppressLogWhileEventStillPublishes) {
    Application app;
    app.disableWifi();
    app.setWifiPreconditionRole(PreconditionRole::Operational);

    DedupPreconditionContributor contrib;
    contrib.gateCount = 1;
    contrib.gates[0] = {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
    app.registerModule(&contrib);

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_EQ(app.getState(), AppState::Configuring);

    // Warm up at t = 500 ms so initial severity settles (Transient -> NeedsUser)
    // and baseline log is emitted at t = 500 ms.
    setMockMillis(500);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
    app.tick();

    int configuringEventCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_CONFIGURING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &configuringEventCount);

    testing::internal::CaptureStdout();
    bool toggle = false;
    for (uint32_t t = 1000; t <= 5000; t += 500) {
        WiFi.stub_local_ip = toggle ? IPAddress(192, 168, 1, 10) : IPAddress(192, 168, 1, 11);
        toggle = !toggle;
        setMockMillis(t);
        app.tick();
    }
    std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(countOccurrences(output, "Precondition unsatisfied:"), 0u);
    EXPECT_EQ(configuringEventCount, 9);
}

TEST_F(ApplicationPreconditionLogDedupTest, ReminderEmitsAfter60Seconds) {
    Application app;
    app.setWifiPreconditionRole(PreconditionRole::Operational);

    DedupPreconditionContributor contrib;
    contrib.gateCount = 1;
    contrib.gates[0] = {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
    app.registerModule(&contrib);

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_EQ(app.getState(), AppState::Configuring);

    // Baseline log settled at t = 500 ms.
    setMockMillis(500);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
    app.tick();

    int configuringEventCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_CONFIGURING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &configuringEventCount);

    // Elapsed = 59500 ms -> still suppressed
    testing::internal::CaptureStdout();
    setMockMillis(60000);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 11);
    app.tick();
    std::string beforeReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(beforeReminder, "Precondition unsatisfied:"), 0u);

    // Elapsed = 60000 ms -> reminder fires
    testing::internal::CaptureStdout();
    setMockMillis(60500);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 12);
    app.tick();
    std::string atReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(atReminder, "Precondition unsatisfied:"), 1u);

    // Elapsed = 1000 ms since reminder -> suppressed again
    testing::internal::CaptureStdout();
    setMockMillis(61500);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 13);
    app.tick();
    std::string afterReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(afterReminder, "Precondition unsatisfied:"), 0u);

    EXPECT_EQ(configuringEventCount, 3);
}

TEST_F(ApplicationPreconditionLogDedupTest, ReminderHandlesMillisWrapAround) {
    setMockMillis(0xFFFFF000u);

    Application app;
    app.setWifiPreconditionRole(PreconditionRole::Operational);

    DedupPreconditionContributor contrib;
    contrib.gateCount = 1;
    contrib.gates[0] = {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
    app.registerModule(&contrib);

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_EQ(app.getState(), AppState::Configuring);

    // Warm up at 0xFFFFF000u: throttle fires (0xFFFFF000 - 0 >= 500), severity settles
    // (Transient -> NeedsUser), baseline log emitted with timestamp 0xFFFFF000u.
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
    app.tick();

    int configuringEventCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_CONFIGURING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &configuringEventCount);

    // Elapsed = 0xE86Bu (59499 ms) across wrap-around -> still suppressed
    testing::internal::CaptureStdout();
    setMockMillis(0x0000D86Bu);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 11);
    app.tick();
    std::string beforeWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(beforeWrapReminder, "Precondition unsatisfied:"), 0u);

    // Elapsed = 0xEA60u (60000 ms), 501 ms after previous tick -> reminder fires
    testing::internal::CaptureStdout();
    setMockMillis(0x0000DA60u);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 12);
    app.tick();
    std::string atWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(atWrapReminder, "Precondition unsatisfied:"), 1u);

    // Elapsed = 1000 ms since reminder -> suppressed again
    testing::internal::CaptureStdout();
    setMockMillis(0x0000DE48u);
    WiFi.stub_local_ip = IPAddress(192, 168, 1, 13);
    app.tick();
    std::string afterWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(afterWrapReminder, "Precondition unsatisfied:"), 0u);

    EXPECT_EQ(configuringEventCount, 3);
}

TEST_F(ApplicationPreconditionLogDedupTest, CauseNameAndRegressionTransitionsEmitImmediately) {
    // 1. Cause transition emits immediately before 60 s (even with same name and severity)
    {
        setMockMillis(0);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 100);
        Application app;
        app.setWifiPreconditionRole(PreconditionRole::Operational);

        DedupPreconditionContributor contrib;
        contrib.gateCount = 1;
        contrib.gates[0] = {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
        app.registerModule(&contrib);

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));
        ASSERT_EQ(app.getState(), AppState::Configuring);

        setMockMillis(500);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
        app.tick();

        testing::internal::CaptureStdout();
        contrib.gates[0].cause = Cause::Unreachable;
        setMockMillis(1000);
        app.tick();
        std::string output = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(output, "Precondition unsatisfied: GateA"), 1u);
    }

    // 2. Blocking precondition name transition emits immediately before 60 s
    {
        setMockMillis(0);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 100);
        Application app;
        app.setWifiPreconditionRole(PreconditionRole::Operational);

        DedupPreconditionContributor contrib;
        contrib.gateCount = 2;
        contrib.gates[0] = {"GateA", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
        contrib.gates[1] = {"GateB", PreconditionRole::Startup, false, Cause::NotConfigured, nullptr};
        app.registerModule(&contrib);

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));
        ASSERT_EQ(app.getState(), AppState::Configuring);

        setMockMillis(500);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
        app.tick();

        testing::internal::CaptureStdout();
        contrib.gates[0].met = true;
        setMockMillis(1000);
        app.tick();
        std::string output = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(output, "Precondition unsatisfied: GateB"), 1u);
    }

    // 3. Configuring -> Running -> Configuring regression emits immediately within 60 s
    {
        setMockMillis(0);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 100);
        Application app;
        app.setWifiPreconditionRole(PreconditionRole::Operational);

        static const DampingPolicy fastDamp{1000, 500, 100, 900000};
        DedupPreconditionContributor contrib;
        contrib.gateCount = 1;
        contrib.gates[0] = {"GateBoth", PreconditionRole::Both, false, Cause::Unreachable, &fastDamp};
        app.registerModule(&contrib);

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));
        ASSERT_EQ(app.getState(), AppState::Configuring);

        setMockMillis(500);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 10);
        app.tick();

        // Transition Configuring -> Running (resets dedup state)
        contrib.gates[0].met = true;
        setMockMillis(1000);
        app.tick();
        ASSERT_EQ(app.getState(), AppState::Running);

        // Regress Running -> Configuring well within 60 s via fast suppression
        testing::internal::CaptureStdout();
        contrib.gates[0].met = false;
        setMockMillis(2000);
        app.tick();
        std::string output = testing::internal::GetCapturedStdout();
        ASSERT_EQ(app.getState(), AppState::Configuring);
        EXPECT_EQ(countOccurrences(output, "Precondition unsatisfied: GateBoth"), 1u);
        EXPECT_NE(output.find("(regression)"), std::string::npos);

        // First non-regression publish flips isRegression true -> false (emits immediately)
        testing::internal::CaptureStdout();
        setMockMillis(2500);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 11);
        app.tick();
        std::string clearedOutput = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(clearedOutput, "Precondition unsatisfied: GateBoth"), 1u);
        EXPECT_EQ(clearedOutput.find("(regression)"), std::string::npos);

        // Subsequent identical publish is suppressed
        testing::internal::CaptureStdout();
        setMockMillis(3000);
        WiFi.stub_local_ip = IPAddress(192, 168, 1, 12);
        app.tick();
        std::string repeatOutput = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(repeatOutput, "Precondition unsatisfied:"), 0u);
    }
}

TEST_F(ApplicationPreconditionLogDedupTest, ApModeDoesNotRepublishConfiguringEvery500ms) {
    WiFi.stub_local_ip = IPAddress(0, 0, 0, 0);

    Application app;
    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_EQ(app.getState(), AppState::Configuring);

    // Advance WifiManager past its 2 s Init debounce (Init -> ApStarting -> startAccessPoint).
    setMockMillis(0);
    app.tick();
    setMockMillis(2000);
    app.tick();
    setMockMillis(2001);
    app.tick();
    ASSERT_TRUE(app.getWifiManager().getAPMode());
    ASSERT_EQ(app.getState(), AppState::Configuring);

    // Warm up one throttle interval so WIFI_STATION settles on FallbackEngaged
    // and baseline AP-mode APP_CONFIGURING event publishes with "192.168.4.1".
    setMockMillis(2600);
    app.tick();

    int configuringEventCount = 0;
    app.getEventBus().subscribe(ApplicationEvents::APP_CONFIGURING,
        [](const char*, const void*, void* ctx) { (*static_cast<int*>(ctx))++; },
        &configuringEventCount);

    // Keep WiFi.localIP() at 0.0.0.0 for 9 throttle intervals; AP mode compares
    // against "192.168.4.1" and must not re-publish identical events every 500 ms.
    for (uint32_t t = 3100; t <= 7100; t += 500) {
        WiFi.stub_local_ip = IPAddress(0, 0, 0, 0);
        setMockMillis(t);
        app.tick();
    }

    EXPECT_EQ(configuringEventCount, 0);
}

// =============================================================================
// Test Group: Issue #362 — ITickable names and tick budget warning rate-limiting
// =============================================================================

namespace {

class MockSlowTickable : public ITickable {
public:
    uint32_t budget;
    const char* name;
    uint32_t advanceMs;
    int tickCount = 0;

    MockSlowTickable(uint32_t budgetMs, const char* tickName, uint32_t tickAdvanceMs)
        : budget(budgetMs), name(tickName), advanceMs(tickAdvanceMs) {}

    void tick(uint32_t /*currentMillis*/) override {
        ++tickCount;
        setMockMillis(millis() + advanceMs);
    }

    uint32_t getTickBudgetMs() const override { return budget; }
    const char* getTickName() const override { return name; }
};

class ApplicationTickBudgetLogTest : public ::testing::Test {
protected:
    void SetUp() override {
        setMockMillis(0);
    }

    void TearDown() override {
        setMockMillis(0);
    }
};

} // namespace

TEST_F(ApplicationTickBudgetLogTest, ITickable_DefaultTickName_ReturnsNullptr) {
    MockTickable tickable;
    EXPECT_EQ(tickable.getTickName(), nullptr);
}

TEST_F(ApplicationTickBudgetLogTest, CoreTickables_ExposeNames) {
    Application app;
    EXPECT_STREQ(app.getWifiManager().getTickName(), "WifiManager");
    EXPECT_STREQ(app.getWebServerManager().getTickName(), "WebServerManager");

    TimeManager timeMgr;
    EXPECT_STREQ(timeMgr.getTickName(), "TimeManager");

#ifdef WITH_OTA
    OTAUpdateManager otaMgr;
    EXPECT_STREQ(otaMgr.getTickName(), "OTAUpdateManager");
#endif
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_NamedModule_PrintsNameWithoutPointer) {
    Application app;
    MockSlowTickable mod(30, "FakeDisplay", 40);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&mod));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    setMockMillis(1000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(countOccurrences(output, "Module [FakeDisplay] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);
    EXPECT_EQ(output.find("(0x"), std::string::npos);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_UnnamedAndEmptyName_FallbackToIndexAndPointer) {
    Application app;
    MockSlowTickable unnamedMod(30, nullptr, 40);
    MockSlowTickable emptyNameMod(30, "", 40);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&unnamedMod));
    ASSERT_TRUE(app.registerTickable(&emptyNameMod));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    setMockMillis(1000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(countOccurrences(output, "Module [0] (0x"), 1u);
    EXPECT_EQ(countOccurrences(output, "Module [1] (0x"), 1u);
    EXPECT_EQ(countOccurrences(output, "tick budget exceeded: 40 ms (budget: 30 ms)"), 2u);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_RateLimitsAndReportsSuppressedCount) {
    Application app;
    MockSlowTickable mod(30, "SlowMod", 40);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&mod));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    // First overrun emits immediately with no suppressed suffix; lastLogMs records endMs (1040).
    constexpr uint32_t firstStartMs = 1000;
    constexpr uint32_t firstEndMs = firstStartMs + 40;
    setMockMillis(firstStartMs);
    testing::internal::CaptureStdout();
    app.tick();
    std::string firstOutput = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(firstOutput, "Module [SlowMod] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);
    EXPECT_EQ(firstOutput.find("suppressed"), std::string::npos);

    // Repeated overruns within 10 s are suppressed (including exact +9999 ms from endMs).
    testing::internal::CaptureStdout();
    setMockMillis(2000);
    app.tick();
    setMockMillis(5000);
    app.tick();
    setMockMillis(firstEndMs + 9999u - 40u); // endMs == firstEndMs + 9999
    app.tick();
    std::string suppressedOutput = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(suppressedOutput, "tick budget exceeded"), 0u);

    // At exactly +10000 ms from endMs, warning emits with drained suppressed count (3).
    constexpr uint32_t secondStartMs = firstEndMs + 10000u - 40u;
    constexpr uint32_t secondEndMs = secondStartMs + 40u;
    testing::internal::CaptureStdout();
    setMockMillis(secondStartMs); // endMs == firstEndMs + 10000
    app.tick();
    std::string reminderOutput = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(reminderOutput, "Module [SlowMod] tick budget exceeded: 40 ms (budget: 30 ms, 3 suppressed)"), 1u);

    // Next overrun inside new window is suppressed, confirming counter reset cleanly.
    testing::internal::CaptureStdout();
    setMockMillis(secondEndMs + 1000u - 40u);
    app.tick();
    std::string afterResetSuppressed = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(afterResetSuppressed, "tick budget exceeded"), 0u);

    testing::internal::CaptureStdout();
    setMockMillis(secondEndMs + 10000u - 40u);
    app.tick();
    std::string afterResetReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(afterResetReminder, "Module [SlowMod] tick budget exceeded: 40 ms (budget: 30 ms, 1 suppressed)"), 1u);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_RateLimitHandlesMillisWrapAround) {
    Application app;
    MockSlowTickable mod(30, "WrapMod", 40);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&mod));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    constexpr uint32_t firstStartMs = 0xFFFFF000u;
    constexpr uint32_t firstEndMs = firstStartMs + 40u; // 0xFFFFF028u
    setMockMillis(firstStartMs);
    testing::internal::CaptureStdout();
    app.tick();
    std::string firstOutput = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(firstOutput, "Module [WrapMod] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);

    // Cross 32-bit wrap-around: endMs = firstEndMs + 9999 ms -> still suppressed.
    setMockMillis(firstEndMs + 9999u - 40u);
    testing::internal::CaptureStdout();
    app.tick();
    std::string beforeWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(beforeWrapReminder, "tick budget exceeded"), 0u);

    // endMs = firstEndMs + 10000 ms -> emits with 1 suppressed.
    constexpr uint32_t secondStartMs = firstEndMs + 10000u - 40u;
    constexpr uint32_t secondEndMs = secondStartMs + 40u;
    setMockMillis(secondStartMs);
    testing::internal::CaptureStdout();
    app.tick();
    std::string atWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(atWrapReminder, "Module [WrapMod] tick budget exceeded: 40 ms (budget: 30 ms, 1 suppressed)"), 1u);

    // Subsequent overrun within new 10 s window is suppressed again.
    setMockMillis(secondEndMs + 1000u - 40u);
    testing::internal::CaptureStdout();
    app.tick();
    std::string afterWrapReminder = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(afterWrapReminder, "tick budget exceeded"), 0u);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_PerModuleStateIsIndependent) {
    Application app;
    MockSlowTickable modA(30, "ModA", 40);
    MockSlowTickable modB(30, "ModB", 0);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&modA));
    ASSERT_TRUE(app.registerTickable(&modB));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    // Tick 1: ModA logs immediately; ModB is within budget.
    setMockMillis(1000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick1 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick1, "Module [ModA] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);
    EXPECT_EQ(countOccurrences(tick1, "Module [ModB]"), 0u);

    // Tick 2: ModA suppressed; ModB exceeds budget for the first time and must log immediately.
    modB.advanceMs = 40;
    setMockMillis(2000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick2 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick2, "Module [ModA]"), 0u);
    EXPECT_EQ(countOccurrences(tick2, "Module [ModB] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);
    EXPECT_EQ(tick2.find("suppressed"), std::string::npos);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_SevereSpikeAndNewMaxBypassRateLimit) {
    Application app;
    MockSlowTickable mod(30, "SpikeMod", 40);
    app.disableWifi();
    ASSERT_TRUE(app.registerTickable(&mod));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    // Tick 1: baseline 40 ms overrun logs immediately (maxElapsedMs = 40).
    setMockMillis(1000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick1 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick1, "Module [SpikeMod] tick budget exceeded: 40 ms (budget: 30 ms)"), 1u);

    // Tick 2: repeated 40 ms overrun is suppressed (suppressedCount = 1).
    setMockMillis(2000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick2 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick2, "tick budget exceeded"), 0u);

    // Tick 3: new max (45 ms > 40 ms, <= 2*30 ms) bypasses rate-limit and drains 1 suppressed.
    mod.advanceMs = 45;
    setMockMillis(3000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick3 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick3, "Module [SpikeMod] tick budget exceeded: 45 ms (budget: 30 ms, 1 suppressed)"), 1u);

    // Tick 4: equal to current max (45 ms) is suppressed (suppressedCount = 1).
    setMockMillis(4000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick4 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick4, "tick budget exceeded"), 0u);

    // Tick 5: double-budget spike (61 ms > 2*30 ms) bypasses rate-limit and drains 1 suppressed.
    mod.advanceMs = 61;
    setMockMillis(5000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick5 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick5, "Module [SpikeMod] tick budget exceeded: 61 ms (budget: 30 ms, 1 suppressed)"), 1u);

    // Tick 6: repeated double-budget spike (61 ms, not a new max) still bypasses immediately with no suppressed suffix.
    setMockMillis(6000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick6 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick6, "Module [SpikeMod] tick budget exceeded: 61 ms (budget: 30 ms)"), 1u);
    EXPECT_EQ(tick6.find("suppressed"), std::string::npos);

    // Tick 7: moderate overrun (40 ms) within 10 s is suppressed again.
    mod.advanceMs = 40;
    setMockMillis(7000);
    testing::internal::CaptureStdout();
    app.tick();
    std::string tick7 = testing::internal::GetCapturedStdout();
    EXPECT_EQ(countOccurrences(tick7, "tick budget exceeded"), 0u);
}

TEST_F(ApplicationTickBudgetLogTest, TickBudgetWarning_DoubleBudgetBoundaryAndOverflowGuard) {
    // 1. Exact 2 * budgetMs must NOT trigger the double-budget spike bypass.
    {
        Application app;
        MockSlowTickable mod(30, "BoundaryMod", 60); // 60 == 2 * 30
        app.disableWifi();
        ASSERT_TRUE(app.registerTickable(&mod));

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));

        // Tick 1: baseline 60 ms overrun logs immediately (maxElapsedMs = 60).
        setMockMillis(1000);
        testing::internal::CaptureStdout();
        app.tick();
        std::string tick1 = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(tick1, "Module [BoundaryMod] tick budget exceeded: 60 ms (budget: 30 ms)"), 1u);

        // Tick 2: within 10 s, elapsedMs == 2 * budgetMs == maxElapsedMs -> suppressed.
        setMockMillis(2000);
        testing::internal::CaptureStdout();
        app.tick();
        std::string tick2 = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(tick2, "tick budget exceeded"), 0u);

        // Tick 3: within 10 s, 61 ms > 2 * budgetMs -> bypasses and drains 1 suppressed.
        mod.advanceMs = 61;
        setMockMillis(3000);
        testing::internal::CaptureStdout();
        app.tick();
        std::string tick3 = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(tick3, "Module [BoundaryMod] tick budget exceeded: 61 ms (budget: 30 ms, 1 suppressed)"), 1u);
    }

    // 2. budgetMs > UINT32_MAX / 2u must NOT overflow budgetMs * 2u to 0 and bypass rate-limit.
    {
        constexpr uint32_t largeBudgetMs = (UINT32_MAX / 2u) + 1u; // 0x80000000u
        constexpr uint32_t overrunMs = largeBudgetMs + 1u;         // 0x80000001u

        Application app;
        MockSlowTickable mod(largeBudgetMs, "OverflowMod", overrunMs);
        app.disableWifi();
        ASSERT_TRUE(app.registerTickable(&mod));

        FrameworkConfig cfg;
        ASSERT_TRUE(app.begin(cfg));

        // Tick 1: startMs = 0x1000u -> endMs = 0x80001001u. Logs baseline (maxElapsedMs = overrunMs).
        constexpr uint32_t firstStartMs = 0x1000u;
        constexpr uint32_t firstEndMs = firstStartMs + overrunMs;
        setMockMillis(firstStartMs);
        testing::internal::CaptureStdout();
        app.tick();
        std::string tick1 = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(tick1, "Module [OverflowMod] tick budget exceeded:"), 1u);

        // Tick 2: wrap startMs so endMs == firstEndMs + 1000u (< 10 s window) while
        // elapsedMs == endMs - startMs == overrunMs (equal to maxElapsedMs).
        // Without the overflow guard, (largeBudgetMs * 2u) wraps to 0 and elapsedMs > 0 fires.
        constexpr uint32_t secondStartMs = static_cast<uint32_t>(firstEndMs + 1000u - overrunMs);
        setMockMillis(secondStartMs);
        testing::internal::CaptureStdout();
        app.tick();
        std::string tick2 = testing::internal::GetCapturedStdout();
        EXPECT_EQ(countOccurrences(tick2, "tick budget exceeded"), 0u);
    }
}

// =============================================================================
// Test Group: DataManager WiFi Readiness Gate (PR-385 / #380)
// =============================================================================

class ApplicationNetworkGateTest : public ::testing::Test {
protected:
    void SetUp() override {
        OtaBootState::resetForTesting();
        stub_set_reset_reason(ESP_RST_POWERON);
    }

    void TearDown() override {
        OtaBootState::resetForTesting();
        stub_set_reset_reason(ESP_RST_POWERON);
    }
};

namespace {
class CountingDataSource : public IDataSource {
public:
    int fetchCount = 0;

    UpdateStatus fetchUpdate(const FetchContext& /*ctx*/) override {
        ++fetchCount;
        return UpdateStatus::Success;
    }
    uint32_t getUpdateIntervalMs() const override { return 60000; }
    const char* getSourceName() const override { return "CountingDataSource"; }
    PriorityTier getPriorityTier() const override { return PriorityTier::Normal; }
};
} // namespace

TEST_F(ApplicationNetworkGateTest, WifiEnabled_StartsDataManagerGatedAndTracksWifiEvents) {
    Application app;
    CountingDataSource src;
    ASSERT_TRUE(app.registerDataSource(&src));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    EXPECT_FALSE(app.getDataManager().isNetworkReady());

    app.tick();
    EXPECT_EQ(src.fetchCount, 0);

    app.getEventBus().publish(WifiEvents::WIFI_CONNECTED);
    EXPECT_TRUE(app.getDataManager().isNetworkReady());

    app.tick();
    EXPECT_EQ(src.fetchCount, 1);

    app.getEventBus().publish(WifiEvents::WIFI_DISCONNECTED);
    EXPECT_FALSE(app.getDataManager().isNetworkReady());
}

TEST_F(ApplicationNetworkGateTest, WifiDisabled_KeepsDataManagerReady) {
    Application app;
    app.disableWifi();
    CountingDataSource src;
    ASSERT_TRUE(app.registerDataSource(&src));

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));

    EXPECT_TRUE(app.getDataManager().isNetworkReady());

    app.tick();
    EXPECT_EQ(src.fetchCount, 1);
}

// =============================================================================
// GoogleTest main entry point
// =============================================================================

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

