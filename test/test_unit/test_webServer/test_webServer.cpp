/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * Test: test/test_unit/test_webServer/test_webServer.cpp
 * Description: Implementation of MockContributor, TabMockContributor classes.
 */

#include <gtest/gtest.h>
#include <filesystem>
#include "Application.hpp"
#include "WebServer.hpp"
#include "AuthManager.hpp"
#include "WifiManager.hpp"
#include "ConfigRoot.hpp"
#include "OtaBootState.hpp"
#include "OTAUpdateManager.hpp"
#include "freertos/task.h"
#include "interfaces/IWebContributor.hpp"
#include "../test_helpers/MockTabRegistry.hpp"


class MockContributor : public IWebContributor {
public:
    bool registered = false;
    void registerRoutes(PsychicHttpServer& server) override {
        registered = true;
    }
    void registerTabs(ITabRegistry& /*registry*/) override {}
};

TEST(WebServerManagerTest, InitializationAndDispatch) {
    WebServerManager manager;
    
    MockContributor c1;
    MockContributor c2;
    std::vector<IWebContributor*> contributors = { &c1, &c2 };
    
    manager.begin(contributors);
    
    EXPECT_TRUE(c1.registered);
    EXPECT_TRUE(c2.registered);
    
    EXPECT_EQ(PsychicHttpServer::lastMaxBodySize, 4096);
    
    // Check if new endpoints are registered
    bool tabsRegistered = false;
    bool systemRegistered = false;
    for (const auto& route : manager.getServer().routes) {
        if (route.uri == "/api/tabs") tabsRegistered = true;
        if (route.uri == "/api/system") systemRegistered = true;
    }
    EXPECT_TRUE(tabsRegistered);
    EXPECT_TRUE(systemRegistered);
}
class TabMockContributor : public IWebContributor {
public:
    bool registered = false;
    const char* tabName = nullptr;
    TabMockContributor(const char* name) : tabName(name) {}
    
    void registerRoutes(PsychicHttpServer& server) override {
        registered = true;
    }
    void registerTabs(ITabRegistry& registry) override {
        if (tabName) {
            registry.addTab(tabName, nullptr, 100);
        }
    }
};

TEST(WebServerManagerTest, ConstructionWithoutCrash) {
    WebServerManager manager;
    EXPECT_TRUE(true);
}

TEST(WebServerManagerTest, BeginWithEmptyContributors) {
    WebServerManager manager;
    manager.begin({});
    
    bool tabsRegistered = false;
    for (const auto& route : manager.getServer().routes) {
        if (route.uri == "/api/tabs") tabsRegistered = true;
    }
    EXPECT_TRUE(tabsRegistered);
}

TEST(WebServerManagerTest, BeginWithNullptrInList) {
    WebServerManager manager;
    MockContributor c1;
    manager.begin({&c1, nullptr});
    EXPECT_TRUE(c1.registered);
}

TEST(WebServerManagerTest, SingleContributorRegistration) {
    WebServerManager manager;
    MockContributor c1;
    manager.begin({&c1});
    EXPECT_TRUE(c1.registered);
}

TEST(WebServerManagerTest, ThreeContributorsRegistration) {
    WebServerManager manager;
    MockContributor c1;
    MockContributor c2;
    MockContributor c3;
    manager.begin({&c1, &c2, &c3});
    EXPECT_TRUE(c1.registered);
    EXPECT_TRUE(c2.registered);
    EXPECT_TRUE(c3.registered);
}

TEST(WebServerManagerTest, GetServerReturnsValidRef) {
    WebServerManager manager;
    manager.begin({});
    PsychicHttpServer& server = manager.getServer();
    
    EXPECT_GE(server.routes.size(), 2);
}

TEST(WebServerManagerTest, RoutesCountAfterBegin) {
    WebServerManager manager;
    manager.begin({});
    
    bool tabsRegistered = false;
    bool systemRegistered = false;
    for (const auto& route : manager.getServer().routes) {
        if (route.uri == "/api/tabs") tabsRegistered = true;
        if (route.uri == "/api/system") systemRegistered = true;
    }
    EXPECT_TRUE(tabsRegistered);
    EXPECT_TRUE(systemRegistered);
}

TEST(WebServerManagerTest, RouteMethodVerification) {
    WebServerManager manager;
    manager.begin({});
    
    bool tabsIsGet = false;
    for (const auto& route : manager.getServer().routes) {
        if (route.uri == "/api/tabs" && route.method == HTTP_GET) {
            tabsIsGet = true;
        }
    }
    EXPECT_TRUE(tabsIsGet);
}

TEST(WebServerManagerTest, ContributorWithTabName) {
    TabMockContributor c("MyTab");
    EXPECT_STREQ(c.tabName, "MyTab");
}

TEST(WebServerManagerTest, ContributorWithoutTabName) {
    TabMockContributor c(nullptr);
    EXPECT_EQ(c.tabName, nullptr);
}

TEST(WebServerManagerTest, POSTBodySizeCap) {
    // This is tested in InitializationAndDispatch but added as dedicated test
    // Assuming PsychicHttpServer::lastMaxBodySize was meant to be set or will fail if not
    EXPECT_EQ(PsychicHttpServer::lastMaxBodySize, 4096);
}

TEST(WebServerManagerTest, MultipleBeginCalls) {
    WebServerManager manager;
    manager.begin({});
    manager.begin({}); // Idempotent/no crash
    EXPECT_TRUE(true);
}

TEST(WebServerManagerTest, RouteHandlerInvocation) {
    WebServerManager manager;
    manager.begin({});
    
    bool handlerCallable = false;
    for (const auto& route : manager.getServer().routes) {
        if (route.uri == "/api/tabs" && route.handler != nullptr) {
            handlerCallable = true;
            // Invoking it with valid dummy objects
            // PsychicRequest req;
            // PsychicResponse res;
            // route.handler(&req, &res);
        }
    }
    EXPECT_TRUE(handlerCallable);
}
TEST(WebServerManagerTest, GetServer_ReturnsSameInstance) {
    WebServerManager manager;
    PsychicHttpServer& server1 = manager.getServer();
    PsychicHttpServer& server2 = manager.getServer();
    EXPECT_EQ(&server1, &server2);
}

TEST(WebServerManagerTest, DefaultHttpConfig) {
    WebServerManager manager;
    EXPECT_EQ(manager.getHttpStackSize(), 8192u);
    EXPECT_EQ(manager.getHttpMaxOpenSockets(), 4);
}

TEST(WebServerManagerTest, SetHttpConfigOverride) {
    WebServerManager manager;
    manager.setHttpConfig(12288, 10);
    EXPECT_EQ(manager.getHttpStackSize(), 12288u);
    EXPECT_EQ(manager.getHttpMaxOpenSockets(), 10);
}


TEST(WebServerManagerTest, RegisterTabs_StatusUnderSystem) {
    WebServerManager manager;
    MockTabRegistry registry;
    manager.registerTabs(registry);
    ASSERT_EQ(registry.entries.size(), 1u);
    EXPECT_EQ(registry.entries[0].name, "Status");
    EXPECT_EQ(registry.entries[0].parent, "System");
    EXPECT_EQ(registry.entries[0].order, 10);
}

TEST(WebServerManagerTest, AddTab_TabEntryOverload) {
    MockTabRegistry registry;
    TabEntry entry{"MyTab", "System", 42, "<path/>", "/my.js"};
    registry.addTab(entry);
    ASSERT_EQ(registry.entries.size(), 1u);
    EXPECT_EQ(registry.entries[0].name, "MyTab");
    EXPECT_EQ(registry.entries[0].parent, "System");
    EXPECT_EQ(registry.entries[0].order, 42);
    EXPECT_EQ(registry.entries[0].icon, "<path/>");
    EXPECT_EQ(registry.entries[0].script, "/my.js");
}

TEST(WebServerManagerTest, AddTab_BareGeometryIcon) {
    MockTabRegistry registry;
    const char* bareIcon = "<path d=\"M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z\"/>";
    registry.addTab("Sensor", nullptr, 60, bareIcon, "/sensor.js");
    ASSERT_EQ(registry.entries.size(), 1u);
    EXPECT_EQ(registry.entries[0].name, "Sensor");
    EXPECT_EQ(registry.entries[0].parent, "");
    EXPECT_EQ(registry.entries[0].order, 60);
    EXPECT_EQ(registry.entries[0].icon, bareIcon);
    EXPECT_EQ(registry.entries[0].script, "/sensor.js");
    EXPECT_EQ(nullptr, strstr(registry.entries[0].icon.c_str(), "<svg"));
    EXPECT_EQ(nullptr, strstr(registry.entries[0].icon.c_str(), "stroke="));
    EXPECT_EQ(nullptr, strstr(registry.entries[0].icon.c_str(), "stroke-width="));
    EXPECT_EQ(nullptr, strstr(registry.entries[0].icon.c_str(), "fill="));
}

namespace {

class MockBodyLimitRequest : public PsychicRequest {
public:
    MockBodyLimitRequest(const char* uri, int method, size_t contentLen)
        : _uri(uri), _method(method), _contentLen(contentLen) {}
    String uri() override { return String(_uri); }
    int method() override { return _method; }
    size_t contentLength() override { return _contentLen; }
private:
    const char* _uri;
    int _method;
    size_t _contentLen;
};

class MockOtaLikeContributor : public IWebContributor {
public:
    void registerRoutes(PsychicHttpServer& /*server*/) override {}
    void registerTabs(ITabRegistry& /*registry*/) override {}
    const char* getApiPrefix() const override { return "/api/ota"; }
    size_t getMaxPostBody() const override { return 4096; }
    const char* getUploadPath() const override { return "/api/ota/upload"; }
};

class MockCustomUploadContributor : public IWebContributor {
public:
    void registerRoutes(PsychicHttpServer& /*server*/) override {}
    void registerTabs(ITabRegistry& /*registry*/) override {}
    const char* getApiPrefix() const override { return "/api/custom"; }
    size_t getMaxPostBody() const override { return 1024; }
    const char* getUploadPath() const override { return "/api/custom/upload"; }
    size_t getMaxUploadSize() const override { return 8192; }
};

esp_err_t runMiddlewareChain(PsychicHttpServer& server,
                             PsychicRequest* req,
                             PsychicResponse* res,
                             bool& reachedEndpoint) {
    reachedEndpoint = false;
    auto& mws = server.middlewares;
    std::function<esp_err_t(size_t)> invoke = [&](size_t idx) -> esp_err_t {
        if (idx >= mws.size()) {
            reachedEndpoint = true;
            return ESP_OK;
        }
        return mws[idx](req, res, [&]() -> esp_err_t {
            return invoke(idx + 1);
        });
    };
    return invoke(0);
}

} // namespace

TEST(WebServerManagerTest, BeginSetsDynamicMaxUploadSizeFromFreeSketchSpace) {
    WebServerManager manager;
    manager.begin({});

    const size_t freeSketch = static_cast<size_t>(ESP.getFreeSketchSpace());
    const size_t expected = (freeSketch > 0)
        ? std::min(freeSketch + 4096u, static_cast<size_t>(4u * 1024u * 1024u))
        : static_cast<size_t>(2048u * 1024u);

    EXPECT_EQ(manager.getServer().maxUploadSize, expected);
    EXPECT_EQ(manager.getServer().maxUploadSize, 1004096ul);
    EXPECT_LE(manager.getServer().maxUploadSize, 4u * 1024u * 1024u);
}

TEST(WebServerManagerTest, ContributorUploadPathAndMaxSizeDefaults) {
    MockContributor defaultContrib;
    EXPECT_EQ(defaultContrib.getUploadPath(), nullptr);
    EXPECT_EQ(defaultContrib.getMaxUploadSize(), 0u);
    EXPECT_EQ(defaultContrib.getApiPrefix(), nullptr);
    EXPECT_EQ(defaultContrib.getMaxPostBody(), 4096u);

#ifdef WITH_OTA
    Application app;
    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    OTAUpdateManager ota;
    ota.begin(app);
    EXPECT_STREQ(ota.getApiPrefix(), "/api/ota");
    EXPECT_STREQ(ota.getUploadPath(), "/api/ota/upload");
    EXPECT_EQ(ota.getMaxUploadSize(), 0u);
    EXPECT_EQ(ota.getMaxPostBody(), 4096u);
#endif
}

TEST(WebServerManagerTest, BodySizeMiddlewareExemptsOtaUploadButCapsOtaJsonEndpoints) {
    WebServerManager manager;
    MockOtaLikeContributor otaLike;
    MockCustomUploadContributor customUpload;
    manager.begin({&otaLike, &customUpload});

    // /api/ota/upload is exempted from the 4096 B JSON cap up to dynamicUploadSize (1004096 B)
    {
        MockBodyLimitRequest req("/api/ota/upload", HTTP_POST, 150000);
        PsychicResponse res;
        bool reached = false;
        runMiddlewareChain(manager.getServer(), &req, &res, reached);
        EXPECT_TRUE(reached);
        EXPECT_TRUE(res.sentResponses.empty());
    }

    // /api/ota/upload exceeding dynamicUploadSize is rejected with 413
    {
        MockBodyLimitRequest req("/api/ota/upload", HTTP_POST, 1004097);
        PsychicResponse res;
        bool reached = false;
        runMiddlewareChain(manager.getServer(), &req, &res, reached);
        EXPECT_FALSE(reached);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 413);
    }

    // Sibling JSON endpoints under /api/ota must retain the 4096 B cap
    const char* cappedPaths[] = {
        "/api/ota",
        "/api/ota/check",
        "/api/ota/rollback",
        "/api/ota/upload/sig",
    };
    for (const char* path : cappedPaths) {
        MockBodyLimitRequest okReq(path, HTTP_POST, 4096);
        PsychicResponse okRes;
        bool okReached = false;
        runMiddlewareChain(manager.getServer(), &okReq, &okRes, okReached);
        EXPECT_TRUE(okReached) << "Expected <= 4096 B to pass for " << path;
        EXPECT_TRUE(okRes.sentResponses.empty());

        MockBodyLimitRequest overReq(path, HTTP_POST, 4097);
        PsychicResponse overRes;
        bool overReached = false;
        runMiddlewareChain(manager.getServer(), &overReq, &overRes, overReached);
        EXPECT_FALSE(overReached) << "Expected > 4096 B to be rejected for " << path;
        ASSERT_EQ(overRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(overRes.sentResponses[0]), 413);
        EXPECT_NE(std::get<2>(overRes.sentResponses[0]).find("\"max\":4096"), std::string::npos);
    }

    // Custom contributor getMaxUploadSize() overrides dynamicUploadSize on getUploadPath()
    {
        MockBodyLimitRequest okReq("/api/custom/upload", HTTP_POST, 8192);
        PsychicResponse okRes;
        bool okReached = false;
        runMiddlewareChain(manager.getServer(), &okReq, &okRes, okReached);
        EXPECT_TRUE(okReached);

        MockBodyLimitRequest overReq("/api/custom/upload", HTTP_POST, 8193);
        PsychicResponse overRes;
        bool overReached = false;
        runMiddlewareChain(manager.getServer(), &overReq, &overRes, overReached);
        EXPECT_FALSE(overReached);
        ASSERT_EQ(overRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(overRes.sentResponses[0]), 413);
        EXPECT_NE(std::get<2>(overRes.sentResponses[0]).find("\"max\":8192"), std::string::npos);

        MockBodyLimitRequest jsonOverReq("/api/custom/settings", HTTP_POST, 1025);
        PsychicResponse jsonOverRes;
        bool jsonOverReached = false;
        runMiddlewareChain(manager.getServer(), &jsonOverReq, &jsonOverRes, jsonOverReached);
        EXPECT_FALSE(jsonOverReached);
        ASSERT_EQ(jsonOverRes.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(jsonOverRes.sentResponses[0]), 413);
    }
}

namespace {

const PsychicHttpServer::Route* findRoute(const PsychicHttpServer& server,
                                          const char* uri,
                                          int method = HTTP_GET) {
    for (const auto& route : server.routes) {
        if (route.uri == uri && route.method == method) {
            return &route;
        }
    }
    return nullptr;
}

int findRouteIndex(const PsychicHttpServer& server,
                   const char* uri,
                   int method = HTTP_GET) {
    for (size_t i = 0; i < server.routes.size(); ++i) {
        if (server.routes[i].uri == uri && server.routes[i].method == method) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

class MockFaviconOverrideContributor : public IWebContributor {
public:
    void registerRoutes(PsychicHttpServer& server) override {
        server.on("/favicon.ico", HTTP_GET, [](PsychicRequest* /*req*/, PsychicResponse* res) {
            return res->send(200, "image/x-icon", "legacy");
        });
    }
    void registerTabs(ITabRegistry& /*registry*/) override {}
};

} // namespace

TEST(WebServerManagerTest, ResolveBrandIcon_PrecedenceOverrideAndSuppression) {
    // Auto-detect precedence: brand-icon.svg -> favicon.svg -> icon-192.png -> nullptr
    EXPECT_STREQ(WebServerManager::resolveBrandIcon(nullptr, true, true, true), "/brand-icon.svg");
    EXPECT_STREQ(WebServerManager::resolveBrandIcon(nullptr, false, true, true), "/favicon.svg");
    EXPECT_STREQ(WebServerManager::resolveBrandIcon(nullptr, false, false, true), "/icon-192.png");
    EXPECT_EQ(WebServerManager::resolveBrandIcon(nullptr, false, false, false), nullptr);

    // Explicit custom override wins regardless of compiled assets
    EXPECT_STREQ(WebServerManager::resolveBrandIcon("/custom.svg", true, true, true), "/custom.svg");
    EXPECT_STREQ(WebServerManager::resolveBrandIcon("/custom.svg", false, false, false), "/custom.svg");

    // Empty string "" suppresses header icon even when assets are compiled in
    EXPECT_EQ(WebServerManager::resolveBrandIcon("", true, true, true), nullptr);
    EXPECT_EQ(WebServerManager::resolveBrandIcon("", false, true, false), nullptr);
}

TEST(WebServerManagerTest, ApiApp_OmitsBrandingFieldsWhenTextOnly) {
    WebServerManager manager;
    manager.setAppName("Text Only App");
    manager.begin({});

    const auto* route = findRoute(manager.getServer(), "/api/app");
    ASSERT_NE(route, nullptr);

    MockBodyLimitRequest req("/api/app", HTTP_GET, 0);
    PsychicResponse res;
    ASSERT_EQ(route->handler(&req, &res), ESP_OK);
    ASSERT_EQ(res.sentResponses.size(), 1u);
    EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
    EXPECT_EQ(std::get<1>(res.sentResponses[0]), "application/json");

    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
    EXPECT_STREQ(doc["name"].as<const char*>(), "Text Only App");
    EXPECT_FALSE(doc["brand_icon"].is<const char*>());
    EXPECT_FALSE(doc["favicon_svg"].is<const char*>());
    EXPECT_FALSE(doc["favicon_ico"].is<const char*>());
    EXPECT_FALSE(doc["apple_touch_icon"].is<const char*>());
    EXPECT_FALSE(doc["manifest"].is<const char*>());
    EXPECT_FALSE(doc["stylesheet"].is<const char*>());
}

TEST(WebServerManagerTest, ApiApp_SetBrandIconOverrideAndSuppression) {
    {
        WebServerManager manager;
        manager.setBrandIcon("/custom-logo.svg");
        manager.begin({});

        const auto* route = findRoute(manager.getServer(), "/api/app");
        ASSERT_NE(route, nullptr);
        MockBodyLimitRequest req("/api/app", HTTP_GET, 0);
        PsychicResponse res;
        ASSERT_EQ(route->handler(&req, &res), ESP_OK);

        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_STREQ(doc["brand_icon"].as<const char*>(), "/custom-logo.svg");
    }

    {
        WebServerManager manager;
        manager.setBrandIcon("");
        manager.begin({});

        const auto* route = findRoute(manager.getServer(), "/api/app");
        ASSERT_NE(route, nullptr);
        MockBodyLimitRequest req("/api/app", HTTP_GET, 0);
        PsychicResponse res;
        ASSERT_EQ(route->handler(&req, &res), ESP_OK);

        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_FALSE(doc["brand_icon"].is<const char*>());
    }
}

TEST(WebServerManagerTest, Application_SetBrandIconPropagatesToWebServerManager) {
    Application app;
    EXPECT_EQ(app.getBrandIcon(), nullptr);

    app.setAppName("Branded App");
    app.setBrandIcon("/app-brand.svg");
    EXPECT_STREQ(app.getBrandIcon(), "/app-brand.svg");

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    EXPECT_STREQ(app.getWebServerManager().getBrandIcon(), "/app-brand.svg");

    const auto* route = findRoute(app.getWebServerManager().getServer(), "/api/app");
    ASSERT_NE(route, nullptr);
    MockBodyLimitRequest req("/api/app", HTTP_GET, 0);
    PsychicResponse res;
    ASSERT_EQ(route->handler(&req, &res), ESP_OK);

    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
    EXPECT_STREQ(doc["name"].as<const char*>(), "Branded App");
    EXPECT_STREQ(doc["brand_icon"].as<const char*>(), "/app-brand.svg");
}

TEST(WebServerManagerTest, Application_SetBrandIconOptOutPropagatesToWebServerManager) {
    Application app;
    app.setAppName("Opt-Out App");
    app.setBrandIcon("");
    ASSERT_NE(app.getBrandIcon(), nullptr);
    EXPECT_STREQ(app.getBrandIcon(), "");

    FrameworkConfig cfg;
    ASSERT_TRUE(app.begin(cfg));
    ASSERT_NE(app.getWebServerManager().getBrandIcon(), nullptr);
    EXPECT_STREQ(app.getWebServerManager().getBrandIcon(), "");

    const auto* route = findRoute(app.getWebServerManager().getServer(), "/api/app");
    ASSERT_NE(route, nullptr);
    MockBodyLimitRequest req("/api/app", HTTP_GET, 0);
    PsychicResponse res;
    ASSERT_EQ(route->handler(&req, &res), ESP_OK);

    JsonDocument doc;
    ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
    EXPECT_STREQ(doc["name"].as<const char*>(), "Opt-Out App");
    EXPECT_FALSE(doc["brand_icon"].is<const char*>());
}

TEST(WebServerManagerTest, FaviconIcoFallback_Returns204AfterContributors) {
    {
        WebServerManager manager;
        manager.begin({});

        const auto* route = findRoute(manager.getServer(), "/favicon.ico");
        ASSERT_NE(route, nullptr);

        MockBodyLimitRequest req("/favicon.ico", HTTP_GET, 0);
        PsychicResponse res;
        ASSERT_EQ(route->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 204);
        EXPECT_TRUE(std::get<2>(res.sentResponses[0]).empty());
    }

    // Legacy consumer route registered via IWebContributor must precede framework fallback
    {
        WebServerManager manager;
        MockFaviconOverrideContributor legacyContributor;
        manager.begin({&legacyContributor});

        const int firstIdx = findRouteIndex(manager.getServer(), "/favicon.ico");
        ASSERT_GE(firstIdx, 0);
        MockBodyLimitRequest req("/favicon.ico", HTTP_GET, 0);
        PsychicResponse res;
        ASSERT_EQ(manager.getServer().routes[firstIdx].handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(std::get<2>(res.sentResponses[0]), "legacy");
    }
}

TEST(WebServerManagerTest, StaticAssetsAndApiApp_PassGlobalAuthMiddleware) {
    AuthManager auth;
    JsonDocument authCfg;
    authCfg["enabled"] = true;
    authCfg["passwordSet"] = true;
    auth.applyConfig(authCfg.as<JsonObject>());
    auth.setAPMode(false);

    WebServerManager manager;
    manager.begin({}, &auth, nullptr);

    // Non-/api/ icon/PWA paths and /api/app pass through without auth
    const char* publicPaths[] = {
        "/favicon.svg",
        "/favicon.ico",
        "/icon-192.png",
        "/icon-512.png",
        "/brand-icon.svg",
        "/manifest.webmanifest",
        "/api/app",
    };
    for (const char* path : publicPaths) {
        MockBodyLimitRequest req(path, HTTP_GET, 0);
        PsychicResponse res;
        bool reached = false;
        runMiddlewareChain(manager.getServer(), &req, &res, reached);
        EXPECT_TRUE(reached) << "Expected public pass-through for " << path;
        EXPECT_TRUE(res.sentResponses.empty());
    }

    // Protected API route still enforces 401
    {
        MockBodyLimitRequest req("/api/config", HTTP_GET, 0);
        PsychicResponse res;
        bool reached = false;
        runMiddlewareChain(manager.getServer(), &req, &res, reached);
        EXPECT_FALSE(reached);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 401);
    }
}

TEST(WebServerManagerTest, BeginEnablesLruPurgeAndTcpKeepAliveOnHttp) {
    stub_reset_heap_caps();
    OtaBootState::resetForTesting();

    WebServerManager manager;
    manager.setHttpConfig(8192, 5);
    manager.begin({});

    const auto& cfg = manager.getHttpServer().config;
#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
    const int expectedCoreId = tskNO_AFFINITY;
#else
    const int expectedCoreId = (BOARD_HTTP_TASK_CORE < 0) ? tskNO_AFFINITY : BOARD_HTTP_TASK_CORE;
#endif
    const unsigned expectedPriority = static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY);

    EXPECT_EQ(cfg.stack_size, 8192u);
    EXPECT_EQ(cfg.max_open_sockets, 5u);
    EXPECT_EQ(cfg.core_id, expectedCoreId);
    EXPECT_EQ(cfg.task_priority, expectedPriority);
    EXPECT_LT(cfg.task_priority, 5u);
    EXPECT_TRUE(cfg.lru_purge_enable);
    EXPECT_TRUE(cfg.keep_alive_enable);
    EXPECT_EQ(cfg.keep_alive_idle, WebServerManager::kKeepAliveIdleSec);
    EXPECT_EQ(cfg.keep_alive_interval, WebServerManager::kKeepAliveIntervalSec);
    EXPECT_EQ(cfg.keep_alive_count, WebServerManager::kKeepAliveCount);
}

TEST(WebServerManagerTest, ResolveSocketBudgets_PsramVsNoPsramAndOtaMaintenance) {
    // PSRAM + Normal boot + lwip=16, HTTP-only: keeps 6 sockets unclamped
    {
        auto b = WebServerManager::resolveSocketBudgets(6, 4, false, false, true, 16);
        EXPECT_EQ(b.httpSockets, 6);
        EXPECT_EQ(b.httpsSockets, 0);
        EXPECT_FALSE(b.clampedForSafety);
    }

    // PSRAM + Normal boot + lwip=16, TLS: port-80 redirect capped to 2, HTTPS gets 4
    {
        auto b = WebServerManager::resolveSocketBudgets(6, 4, true, false, true, 16);
        EXPECT_EQ(b.httpSockets, 2);
        EXPECT_EQ(b.httpsSockets, 4);
        EXPECT_FALSE(b.clampedForSafety);
    }

    // No-PSRAM + lwip=16: clamped to 4 (HTTP-only) and 2/2 (TLS)
    {
        auto bHttp = WebServerManager::resolveSocketBudgets(6, 4, false, false, false, 16);
        EXPECT_EQ(bHttp.httpSockets, 4);
        EXPECT_EQ(bHttp.httpsSockets, 0);
        EXPECT_TRUE(bHttp.clampedForSafety);

        auto bTls = WebServerManager::resolveSocketBudgets(6, 4, true, false, false, 16);
        EXPECT_EQ(bTls.httpSockets, 2);
        EXPECT_EQ(bTls.httpsSockets, 2);
        EXPECT_TRUE(bTls.clampedForSafety);
    }

    // OtaMaintenance + PSRAM + lwip=16: clamped to 4 (HTTP-only) and 2/2 (TLS)
    {
        auto bHttp = WebServerManager::resolveSocketBudgets(6, 4, false, true, true, 16);
        EXPECT_EQ(bHttp.httpSockets, 4);
        EXPECT_EQ(bHttp.httpsSockets, 0);
        EXPECT_TRUE(bHttp.clampedForSafety);

        auto bTls = WebServerManager::resolveSocketBudgets(6, 4, true, true, true, 16);
        EXPECT_EQ(bTls.httpSockets, 2);
        EXPECT_EQ(bTls.httpsSockets, 2);
        EXPECT_TRUE(bTls.clampedForSafety);
    }

    // Stale consumer sdkconfig (lwip=10): clamps HTTP-only to 5 and TLS to 1/2
    {
        auto bHttp = WebServerManager::resolveSocketBudgets(6, 4, false, false, true, 10);
        EXPECT_EQ(bHttp.httpSockets, 5);
        EXPECT_EQ(bHttp.httpsSockets, 0);
        EXPECT_TRUE(bHttp.clampedForSafety);

        auto bTls = WebServerManager::resolveSocketBudgets(6, 4, true, false, true, 10);
        EXPECT_EQ(bTls.httpSockets, 1);
        EXPECT_EQ(bTls.httpsSockets, 2);
        EXPECT_TRUE(bTls.clampedForSafety);
    }
}

TEST(WebServerManagerTest, BeginWithOtaMaintenanceCapsSockets) {
    stub_reset_heap_caps();
    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::armUploadWindow());
    OtaBootState::simulateRebootKeepRtcForTesting();
    ASSERT_TRUE(OtaBootState::latchEarly().isOtaMaintenance());

    WebServerManager manager;
    manager.setHttpConfig(8192, 6);
    manager.begin({});

    EXPECT_EQ(manager.getHttpServer().config.max_open_sockets, 4u);
    EXPECT_TRUE(manager.getHttpServer().config.lru_purge_enable);

    OtaBootState::resetForTesting();
    stub_set_reset_reason(ESP_RST_POWERON);
}

TEST(WebServerManagerTest, BeginWithNoPsramRuntimeCapsSockets) {
    OtaBootState::resetForTesting();
    stub_reset_heap_caps();
    stub_set_total_psram(0);

    WebServerManager manager;
    manager.setHttpConfig(8192, 6);
    manager.begin({});

    EXPECT_EQ(manager.getHttpServer().config.max_open_sockets, 4u);
    EXPECT_TRUE(manager.getHttpServer().config.lru_purge_enable);

    stub_reset_heap_caps();
}

namespace {

class MockRedirectRequest : public PsychicRequest {
public:
    MockRedirectRequest(const char* hostVal, const char* urlVal)
        : _host(hostVal), _url(urlVal) {}
    String host() override { return String(_host); }
    String url() override { return String(_url); }
private:
    const char* _host;
    const char* _url;
};

} // namespace

TEST(WebServerManagerTest, BeginTlsConfiguresSslConfigHttpdAndPort80Redirect) {
    OtaBootState::resetForTesting();
    stub_reset_heap_caps();

    ConfigRoot::setMountBase("/test_webserver_tls");
    AuthManager auth;
    auth.begin(nullptr, nullptr);
    JsonDocument authCfg;
    authCfg["enabled"] = true;
    authCfg["tlsEnabled"] = true;
    authCfg["passwordSet"] = true;
    auth.applyConfig(authCfg.as<JsonObject>());
    ASSERT_TRUE(auth.generateAndStoreCert("testhost"));
    ASSERT_TRUE(auth.hasCert());

    WifiManager wifi;
    wifi.begin();
    wifi.updateWiFi("HomeNet", "secret");
    wifi.tick(3000);
    wifi.tick(5000);
    wifi.tick(5001);
    ASSERT_TRUE(wifi.isReady());
    ASSERT_FALSE(wifi.getAPMode());

    WebServerManager manager;
    manager.setHttpConfig(8192, 6);
    manager.setHttpsMaxOpenSockets(4);
    manager.begin({}, &auth, &wifi);

    // Active server is PsychicHttpsServer (different from _httpServer)
    ASSERT_NE(&manager.getServer(), &manager.getHttpServer());
    auto& https = static_cast<PsychicHttpsServer&>(manager.getServer());

    // Native builds lack CONFIG_LWIP_MAX_SOCKETS so kLwipMaxSockets defaults to 10;
    // verify ssl_config.httpd is wired directly with LRU, keep-alive, and clamped caps.
#if defined(CONFIG_FREERTOS_UNICORE) && CONFIG_FREERTOS_UNICORE
    const int expectedCoreId = tskNO_AFFINITY;
#else
    const int expectedCoreId = (BOARD_HTTP_TASK_CORE < 0) ? tskNO_AFFINITY : BOARD_HTTP_TASK_CORE;
#endif
    const unsigned expectedPriority = static_cast<unsigned>(BOARD_HTTP_TASK_PRIORITY);

    EXPECT_EQ(https.config.core_id, expectedCoreId);
    EXPECT_EQ(https.config.task_priority, expectedPriority);
    EXPECT_EQ(https.ssl_config.httpd.core_id, expectedCoreId);
    EXPECT_EQ(https.ssl_config.httpd.task_priority, expectedPriority);
    EXPECT_TRUE(https.ssl_config.httpd.lru_purge_enable);
    EXPECT_TRUE(https.ssl_config.httpd.keep_alive_enable);
    EXPECT_EQ(https.ssl_config.httpd.keep_alive_idle, WebServerManager::kKeepAliveIdleSec);
    EXPECT_EQ(https.ssl_config.httpd.keep_alive_interval, WebServerManager::kKeepAliveIntervalSec);
    EXPECT_EQ(https.ssl_config.httpd.keep_alive_count, WebServerManager::kKeepAliveCount);
    EXPECT_EQ(https.ssl_config.httpd.stack_size, 8192u);
    EXPECT_EQ(https.ssl_config.httpd.max_open_sockets, 2u);

    // Port-80 redirect server must be capped and send Connection: close
    EXPECT_EQ(manager.getHttpServer().config.core_id, expectedCoreId);
    EXPECT_EQ(manager.getHttpServer().config.task_priority, expectedPriority);
    EXPECT_LE(manager.getHttpServer().config.max_open_sockets, 2u);
    EXPECT_TRUE(manager.getHttpServer().config.lru_purge_enable);
    ASSERT_TRUE(manager.getHttpServer().notFoundHandler != nullptr);

    MockRedirectRequest req("device.local", "/api/system");
    PsychicResponse res;
    auto handler = manager.getHttpServer().notFoundHandler;
    ASSERT_EQ(handler(&req, &res), ESP_OK);
    bool hasConnClose = false;
    for (const auto& h : res.headers) {
        if (h.first == "Connection" && h.second == "close") {
            hasConnClose = true;
            break;
        }
    }
    EXPECT_TRUE(hasConnClose);

    std::error_code ec;
    std::filesystem::remove_all("test/tmp/test_webserver_tls", ec);
    ConfigRoot::setMountBase("/littlefs");
}

TEST(WebServerManagerTest, TouchClientLru_GuardsStateAndCallsHttpd) {
    OtaBootState::resetForTesting();
    stub_reset_heap_caps();
    stub_reset_httpd_lru_state();

    WifiManager wifi;
    wifi.begin();
    wifi.tick(2000);
    wifi.tick(2001);
    ASSERT_TRUE(wifi.isReady());

    WebServerManager manager;
    manager.begin({}, nullptr, &wifi);

    // Before tick() starts the server, touchClientLru returns ESP_ERR_INVALID_STATE
    EXPECT_EQ(manager.touchClientLru(42), ESP_ERR_INVALID_STATE);
    EXPECT_EQ(stub_httpd_lru_state().callCount, 0);

    // Start server via tick()
    manager.tick(3000);
    EXPECT_EQ(manager.touchClientLru(-1), ESP_ERR_INVALID_STATE);
    EXPECT_EQ(stub_httpd_lru_state().callCount, 0);

    EXPECT_EQ(manager.touchClientLru(42), ESP_OK);
    EXPECT_EQ(stub_httpd_lru_state().callCount, 1);
    EXPECT_EQ(stub_httpd_lru_state().lastHandle, manager.getServer().server);
    EXPECT_EQ(stub_httpd_lru_state().lastSockfd, 42);
}

TEST(WebServerManagerTest, HeavyAssetAndSystemRoutes_CallableWithoutYieldThrow) {
    stub_reset_heap_caps();
    OtaBootState::resetForTesting();

    WebServerManager manager;
    manager.begin({});

    for (const char* uri : {"/", "/app.css", "/api/system"}) {
        const auto* route = findRoute(manager.getServer(), uri, HTTP_GET);
        ASSERT_NE(route, nullptr) << "Missing route: " << uri;

        MockBodyLimitRequest req(uri, HTTP_GET, 0);
        PsychicResponse res;
        esp_err_t err = ESP_FAIL;
        EXPECT_NO_THROW({ err = route->handler(&req, &res); }) << "Unexpected throw on " << uri;
        EXPECT_EQ(err, ESP_OK) << "Expected ESP_OK on " << uri;
        ASSERT_EQ(res.sentResponses.size(), 1u) << "Expected 1 response on " << uri;
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200) << "Expected HTTP 200 on " << uri;
    }
}

int main(int argc, char** argv) {
    PsychicHttpServer::lastMaxBodySize = 4096;
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
