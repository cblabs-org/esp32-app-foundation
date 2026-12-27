/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
 * Description: Interface conformance static_asserts, ui_display_matches() fault
 *              fallback vs matched 256x64 boot flow, web tab registration
 *              (Display/Settings/Screenshot/Carousel), and MCP tool
 *              registration and tick-drained control clamping.
 */

#include <gtest/gtest.h>
#include <ArduinoJson.h>
#include <PsychicHttp.h>

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "U8G2GLDisplay.hpp"
#include "widgets/xbm/u8g2gl_xbm.h"
#include "MCPToolRegistry.hpp"
#include "../../test_helpers/test_native_u8g2_hooks.h"

static_assert(std::is_base_of_v<ITickable, U8G2GLDisplayModule>, "must implement ITickable");
static_assert(std::is_base_of_v<IConfigurable, U8G2GLDisplayModule>, "must implement IConfigurable");
static_assert(std::is_base_of_v<IWebContributor, U8G2GLDisplayModule>, "must implement IWebContributor");
static_assert(std::is_base_of_v<IMCPContributor, U8G2GLDisplayModule>, "must implement IMCPContributor");
static_assert(std::is_base_of_v<IDisplayModule, U8G2GLDisplayModule>, "must implement IDisplayModule");
static_assert(std::is_base_of_v<IOtaMaintenanceModule, U8G2GLDisplayModule>, "must implement IOtaMaintenanceModule");

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

class RecordingTabRegistry : public ITabRegistry {
public:
    struct Entry {
        std::string name;
        std::string parent;
        int order = 0;
        std::string script;
    };

    void addTab(const char* name,
                const char* parent = nullptr,
                int order = 100,
                const char* icon = nullptr,
                const char* script = nullptr) override {
        (void)icon;
        entries.push_back(Entry{
            name ? name : "",
            parent ? parent : "",
            order,
            script ? script : ""
        });
    }

    bool hasTab(const std::string& name) const {
        for (const auto& e : entries) {
            if (e.name == name) {
                return true;
            }
        }
        return false;
    }

    const Entry* findTab(const std::string& name) const {
        for (const auto& e : entries) {
            if (e.name == name) {
                return &e;
            }
        }
        return nullptr;
    }

    std::vector<Entry> entries;
};

class FakeNamedScreen : public IU8G2GLScreen {
public:
    explicit FakeNamedScreen(std::string name) : _name(std::move(name)) {}

    u8g2gl_screen* screen() override { return nullptr; }
    const u8g2gl_screen* screen() const override { return nullptr; }
    bool isExpired() const override { return false; }
    const char* getScreenName() const override { return _name.c_str(); }

private:
    std::string _name;
};

class LocalBodyPsychicRequest : public PsychicRequest {
public:
    explicit LocalBodyPsychicRequest(std::string body, int method = HTTP_POST)
        : _body(std::move(body)), _method(method) {}

    std::string body() override { return _body; }
    size_t contentLength() override { return _body.size(); }
    const char* bodyCStr() override { return _body.c_str(); }
    int method() override { return _method; }

private:
    std::string _body;
    int _method;
};

const PsychicHttpServer::Route* findRoute(const PsychicHttpServer& server,
                                          const char* uri,
                                          int method) {
    for (const auto& route : server.routes) {
        if (route.uri == uri && route.method == method) {
            return &route;
        }
    }
    return nullptr;
}

class LifecycleTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 100;
        native_u8g2_reset_counters();
    }
    void TearDown() override {
        g_native_u8g2_use_256x64 = 1;
    }
};

} // namespace

TEST_F(LifecycleTest, MismatchedPanel128x64TriggersFaultScreen) {
    g_native_u8g2_use_256x64 = 0;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();

    EXPECT_TRUE(display.isFaultMode());
    EXPECT_TRUE(display.getFaultScreen().isActive());
    EXPECT_EQ(display.getDisplayWidth(), 128);
    EXPECT_EQ(display.getDisplayHeight(), 64);
    EXPECT_STREQ(display.getFaultScreen().getTitle(), "DISPLAY MISMATCH");
    EXPECT_GT(g_u8g2_send_buffer_count, 0U);
    EXPECT_EQ(display.getFrameSnapshotSize(), 16U * 8U * 8U);
}

TEST_F(LifecycleTest, MatchedPanel256x64RunsNormalBootFlowWithoutFault) {
    g_native_u8g2_use_256x64 = 1;

    BootBranding branding{};
    branding.appTitle = "UnitTest App";
    U8G2GLDisplayModule display(&branding, nullptr, &mockTick);
    display.begin();

    EXPECT_FALSE(display.isFaultMode());
    EXPECT_FALSE(display.getFaultScreen().isActive());
    EXPECT_TRUE(display.isUiInitialized());
    EXPECT_EQ(display.getDisplayWidth(), 256);
    EXPECT_EQ(display.getDisplayHeight(), 64);
    EXPECT_EQ(display.visibleScreen(), &display.getBootScreen());
    EXPECT_TRUE(ui_display_matches(display.getU8g2()));
    EXPECT_EQ(display.getFrameSnapshotSize(), 32U * 8U * 8U);
}

TEST_F(LifecycleTest, RegisterTabsIncludesCarousel) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    RecordingTabRegistry registry;
    display.registerTabs(registry);

    EXPECT_TRUE(registry.hasTab("Display"));
    EXPECT_TRUE(registry.hasTab("Settings"));
    EXPECT_TRUE(registry.hasTab("Screenshot"));
    EXPECT_TRUE(registry.hasTab("Carousel"));
    EXPECT_EQ(registry.entries.size(), 4U);

    const auto* carouselTab = registry.findTab("Carousel");
    ASSERT_NE(carouselTab, nullptr);
    EXPECT_EQ(carouselTab->parent, "Display");
    EXPECT_EQ(carouselTab->order, 30);
    EXPECT_EQ(carouselTab->script, "/carousel.js");
}

TEST_F(LifecycleTest, RegisterMCPToolsPublishesStatusAndControl) {
    g_native_u8g2_use_256x64 = 1;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    EXPECT_NE(registry.findTool("display_status"), nullptr);
    EXPECT_NE(registry.findTool("display_control"), nullptr);
}

TEST_F(LifecycleTest, RegisterMCPToolsControlClampsAndDrainsOnTick) {
    g_native_u8g2_use_256x64 = 1;
    s_nowMs = 1000;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    auto invoke = [&](const char* name, std::function<void(JsonObject&)> setup = nullptr) {
        const MCPToolEntry* tool = registry.findTool(name);
        JsonDocument resultDoc;
        EXPECT_NE(tool, nullptr);
        if (!tool) {
            return resultDoc;
        }
        JsonDocument paramsDoc;
        JsonObject params = paramsDoc.to<JsonObject>();
        if (setup) {
            setup(params);
        }
        JsonObject result = resultDoc.to<JsonObject>();
        tool->handler(tool->context, params, result);
        return resultDoc;
    };

    // Low-side clamping and all configurable fields must enqueue, not mutate before tick().
    auto res1 = invoke("display_control", [](JsonObject& p) {
        p["brightness"] = -20;
        p["clockFontSize"] = 0;
        p["flip"] = true;
        p["rotationInterval"] = 12345UL;
        p["screensaverEnabled"] = false;
        p["dimTimeout"] = 55555UL;
        p["blankTimeout"] = 99999UL;
    });
    EXPECT_STREQ(res1["status"].as<const char*>(), "ok");
    EXPECT_EQ(display.getBrightness(), 255);
    EXPECT_FALSE(display.getFlipScreen());
    EXPECT_EQ(display.getClockFontSize(), 2);

    display.tick(s_nowMs);

    EXPECT_EQ(display.getBrightness(), 0);
    EXPECT_EQ(display.getClockFontSize(), 1);
    EXPECT_TRUE(display.getFlipScreen());
    EXPECT_EQ(display.getCarousel().getInterval(), 12345UL);
    EXPECT_FALSE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 55555UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 99999UL);

    auto status1 = invoke("display_status");
    EXPECT_TRUE(status1["flip"].as<bool>());
    EXPECT_EQ(status1["clockFontSize"].as<int>(), 1);
    EXPECT_EQ(status1["carousel"]["rotationInterval"].as<unsigned long>(), 12345UL);
    EXPECT_FALSE(status1["screensaver"]["enabled"].as<bool>());
    EXPECT_EQ(status1["screensaver"]["dimTimeout"].as<unsigned long>(), 55555UL);
    EXPECT_EQ(status1["screensaver"]["blankTimeout"].as<unsigned long>(), 99999UL);

    // High-side clamping + sleep action.
    auto res2 = invoke("display_control", [](JsonObject& p) {
        p["brightness"] = 999;
        p["clockFontSize"] = 9;
        p["screensaverEnabled"] = true;
        p["dimTimeout"] = 1000UL;
        p["blankTimeout"] = 2000UL;
        p["action"] = "sleep";
    });
    EXPECT_STREQ(res2["status"].as<const char*>(), "ok");

    // First tick drains forceTimeout() and enters dimmed; second tick enters blanked.
    display.tick(s_nowMs);
    EXPECT_EQ(display.getBrightness(), 255);
    EXPECT_EQ(display.getClockFontSize(), 3);
    EXPECT_TRUE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 1000UL);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 2000UL);
    EXPECT_TRUE(display.isDimmed());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "dimmed");

    display.tick(s_nowMs);
    EXPECT_TRUE(display.isSleeping());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "blanked");

    // Wake action resets inactivity on the next tick.
    auto res3 = invoke("display_control", [](JsonObject& p) {
        p["action"] = "wake";
    });
    EXPECT_STREQ(res3["status"].as<const char*>(), "ok");
    display.tick(s_nowMs);
    EXPECT_FALSE(display.isDimmed());
    EXPECT_FALSE(display.isSleeping());
    EXPECT_STREQ(invoke("display_status")["screensaver"]["state"].as<const char*>(), "active");
}

TEST_F(LifecycleTest, FixedBoardSnapshotBoundsAndNameTruncation) {
    g_native_u8g2_use_256x64 = 1;
    s_nowMs = 1000;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    constexpr size_t kTotalScreens = U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS + 2;
    const std::string longName = "012345678901234567890123456789012345678901234567";
    ASSERT_EQ(longName.size(), 48U);
    const std::string expectedTruncated =
        longName.substr(0, U8G2GLDisplayModule::BOARD_NAME_CAPACITY - 1);
    ASSERT_EQ(expectedTruncated.size(), 31U);

    std::vector<std::unique_ptr<FakeNamedScreen>> screens;
    screens.reserve(kTotalScreens);
    for (size_t i = 0; i < kTotalScreens; ++i) {
        std::string name = (i == 0) ? longName : ("board_" + std::to_string(i));
        screens.push_back(std::make_unique<FakeNamedScreen>(std::move(name)));
        display.getCarousel().add(screens.back().get());
    }

    display.clearModal();
    display.tick(s_nowMs);

    PsychicHttpServer server;
    display.registerRoutes(server);
    MCPToolRegistry mcpRegistry;
    display.registerMCPTools(mcpRegistry);

    const auto* boardsRoute = findRoute(server, "/api/display/boards", HTTP_GET);
    const auto* statusRoute = findRoute(server, "/api/display/status", HTTP_GET);
    const auto* showRoute = findRoute(server, "/api/display/show", HTTP_POST);
    ASSERT_NE(boardsRoute, nullptr);
    ASSERT_NE(statusRoute, nullptr);
    ASSERT_NE(showRoute, nullptr);

    // 1. GET /api/display/boards: capped at MAX_SNAPSHOT_BOARDS, name truncated cleanly, index 0 active.
    {
        LocalBodyPsychicRequest req("", HTTP_GET);
        PsychicResponse res;
        ASSERT_EQ(boardsRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1U);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        JsonArray boards = doc["boards"].as<JsonArray>();
        ASSERT_EQ(boards.size(), U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS);

        const std::string board0Name = boards[0]["name"].as<std::string>();
        EXPECT_EQ(board0Name.size(), U8G2GLDisplayModule::BOARD_NAME_CAPACITY - 1);
        EXPECT_EQ(board0Name, expectedTruncated);
        EXPECT_EQ(board0Name.find('\0'), std::string::npos);

        for (size_t i = 0; i < U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS; ++i) {
            EXPECT_EQ(boards[i]["index"].as<int>(), static_cast<int>(i));
            EXPECT_EQ(boards[i]["isActive"].as<bool>(), i == 0);
        }
    }

    // 2. GET /api/display/status: full carousel boardCount and truncated activeBoard.
    {
        LocalBodyPsychicRequest req("", HTTP_GET);
        PsychicResponse res;
        ASSERT_EQ(statusRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1U);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        EXPECT_EQ(doc["boardCount"].as<int>(), static_cast<int>(kTotalScreens));

        const std::string activeBoard = doc["activeBoard"].as<std::string>();
        EXPECT_EQ(activeBoard.size(), U8G2GLDisplayModule::BOARD_NAME_CAPACITY - 1);
        EXPECT_EQ(activeBoard, expectedTruncated);
        EXPECT_EQ(activeBoard.find('\0'), std::string::npos);
    }

    // 3. MCP display_status: matches REST boardCount and truncated activeBoard.
    {
        const MCPToolEntry* statusTool = mcpRegistry.findTool("display_status");
        ASSERT_NE(statusTool, nullptr);
        JsonDocument paramsDoc;
        JsonDocument resultDoc;
        JsonObject params = paramsDoc.to<JsonObject>();
        JsonObject result = resultDoc.to<JsonObject>();
        statusTool->handler(statusTool->context, params, result);

        EXPECT_EQ(result["carousel"]["boardCount"].as<int>(), static_cast<int>(kTotalScreens));
        const std::string activeBoard = result["activeBoard"].as<std::string>();
        EXPECT_EQ(activeBoard.size(), U8G2GLDisplayModule::BOARD_NAME_CAPACITY - 1);
        EXPECT_EQ(activeBoard, expectedTruncated);
        EXPECT_EQ(activeBoard.find('\0'), std::string::npos);
    }

    // 4. When screensaver is active, no carousel board reports isActive == true.
    display.getScreensaver().forceTimeout();
    display.tick(s_nowMs);
    ASSERT_TRUE(display.getScreensaver().isActive());
    {
        LocalBodyPsychicRequest req("", HTTP_GET);
        PsychicResponse res;
        ASSERT_EQ(boardsRoute->handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1U);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);

        JsonDocument doc;
        ASSERT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        JsonArray boards = doc["boards"].as<JsonArray>();
        ASSERT_EQ(boards.size(), U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS);
        for (size_t i = 0; i < U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS; ++i) {
            EXPECT_FALSE(boards[i]["isActive"].as<bool>());
        }
    }

    // 5. POST /api/display/show validates against full boardCount (0..MAX_SNAPSHOT_BOARDS+1).
    auto postShow = [&](int index) {
        LocalBodyPsychicRequest req("{\"index\":" + std::to_string(index) + "}", HTTP_POST);
        PsychicResponse res;
        esp_err_t rc = showRoute->handler(&req, &res);
        int status = res.sentResponses.empty() ? -1 : std::get<0>(res.sentResponses[0]);
        return std::make_pair(rc, status);
    };

    EXPECT_EQ(postShow(0), std::make_pair(ESP_OK, 200));
    EXPECT_EQ(postShow(static_cast<int>(U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS + 1)),
              std::make_pair(ESP_OK, 200));
    EXPECT_EQ(postShow(-1), std::make_pair(ESP_FAIL, 400));
    EXPECT_EQ(postShow(static_cast<int>(U8G2GLDisplayModule::MAX_SNAPSHOT_BOARDS + 2)),
              std::make_pair(ESP_FAIL, 400));
}

TEST_F(LifecycleTest, FixedControlQueueOverflowDropsExcessSafely) {
    g_native_u8g2_use_256x64 = 1;
    s_nowMs = 1000;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    MCPToolRegistry registry;
    display.registerMCPTools(registry);

    const MCPToolEntry* controlTool = registry.findTool("display_control");
    ASSERT_NE(controlTool, nullptr);

    auto setBrightnessViaMcp = [&](int brightness) {
        JsonDocument paramsDoc;
        JsonDocument resultDoc;
        JsonObject params = paramsDoc.to<JsonObject>();
        params["brightness"] = brightness;
        JsonObject result = resultDoc.to<JsonObject>();
        controlTool->handler(controlTool->context, params, result);
        EXPECT_STREQ(result["status"].as<const char*>(), "ok");
    };

    // Enqueue MAX_PENDING_CONTROL_COMMANDS valid brightness updates (1..16).
    for (size_t i = 0; i < U8G2GLDisplayModule::MAX_PENDING_CONTROL_COMMANDS; ++i) {
        setBrightnessViaMcp(static_cast<int>(i + 1));
    }
    // Enqueue 4 overflow commands (200..203) that must be dropped safely.
    for (int j = 0; j < 4; ++j) {
        setBrightnessViaMcp(200 + j);
    }

    // Commands are deferred until tick().
    EXPECT_EQ(display.getBrightness(), 255);

    display.tick(s_nowMs);
    EXPECT_EQ(display.getBrightness(),
              static_cast<uint8_t>(U8G2GLDisplayModule::MAX_PENDING_CONTROL_COMMANDS));

    // After draining, the queue accepts subsequent commands normally.
    setBrightnessViaMcp(123);
    display.tick(s_nowMs);
    EXPECT_EQ(display.getBrightness(), 123);
}

TEST_F(LifecycleTest, HttpPostRoutesFlipSleepIntervalClockFontSize) {
    g_native_u8g2_use_256x64 = 1;
    s_nowMs = 1000;

    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());
    display.tick(s_nowMs);

    PsychicHttpServer server;
    display.registerRoutes(server);

    const auto* statusRoute = findRoute(server, "/api/display/status", HTTP_GET);
    const auto* flipRoute = findRoute(server, "/api/display/flip", HTTP_POST);
    const auto* sleepRoute = findRoute(server, "/api/display/sleep", HTTP_POST);
    const auto* intervalRoute = findRoute(server, "/api/display/interval", HTTP_POST);
    const auto* fontRoute = findRoute(server, "/api/display/clockFontSize", HTTP_POST);
    ASSERT_NE(statusRoute, nullptr);
    ASSERT_NE(flipRoute, nullptr);
    ASSERT_NE(sleepRoute, nullptr);
    ASSERT_NE(intervalRoute, nullptr);
    ASSERT_NE(fontRoute, nullptr);

    auto invokePost = [](const PsychicHttpServer::Route* route, const std::string& body) {
        LocalBodyPsychicRequest req(body, HTTP_POST);
        PsychicResponse res;
        esp_err_t rc = route->handler(&req, &res);
        int status = res.sentResponses.empty() ? -1 : std::get<0>(res.sentResponses[0]);
        return std::make_pair(rc, status);
    };

    auto getStatus = [&]() {
        LocalBodyPsychicRequest req("", HTTP_GET);
        PsychicResponse res;
        EXPECT_EQ(statusRoute->handler(&req, &res), ESP_OK);
        EXPECT_EQ(res.sentResponses.size(), 1U);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        JsonDocument doc;
        EXPECT_EQ(deserializeJson(doc, std::get<2>(res.sentResponses[0])), DeserializationError::Ok);
        return doc;
    };

    // Empty and malformed JSON rejected with 400 on every POST route.
    for (const auto* route : {flipRoute, sleepRoute, intervalRoute, fontRoute}) {
        EXPECT_EQ(invokePost(route, ""), std::make_pair(ESP_FAIL, 400));
        EXPECT_EQ(invokePost(route, "{not-json"), std::make_pair(ESP_FAIL, 400));
    }

    // POST /api/display/flip
    EXPECT_EQ(invokePost(flipRoute, "{\"wrong\":true}"), std::make_pair(ESP_FAIL, 400));
    EXPECT_EQ(invokePost(flipRoute, "{\"value\":true}"), std::make_pair(ESP_OK, 200));
    EXPECT_FALSE(display.getFlipScreen()); // deferred until tick()
    display.tick(s_nowMs);
    EXPECT_TRUE(display.getFlipScreen());
    EXPECT_EQ(g_u8g2_last_flip_mode, 1);

    // POST /api/display/interval
    EXPECT_EQ(invokePost(intervalRoute, "{}"), std::make_pair(ESP_FAIL, 400));
    EXPECT_EQ(invokePost(intervalRoute, "{\"value\":14500}"), std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_EQ(display.getCarousel().getInterval(), 14500U);

    // POST /api/display/clockFontSize (valid + low/high clamping)
    EXPECT_EQ(invokePost(fontRoute, "{\"value\":\"bad\"}"), std::make_pair(ESP_FAIL, 400));
    EXPECT_EQ(invokePost(fontRoute, "{\"value\":0}"), std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_EQ(display.getClockFontSize(), 1);

    EXPECT_EQ(invokePost(fontRoute, "{\"value\":9}"), std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_EQ(display.getClockFontSize(), 3);

    // POST /api/display/sleep: invalid screensaverPolicy returns 400
    EXPECT_EQ(invokePost(sleepRoute, "{\"screensaverPolicy\":\"Bogus\"}"), std::make_pair(ESP_FAIL, 400));

    // POST /api/display/sleep: enabled, dimTimeout, blankTimeout, screensaverPolicy
    EXPECT_EQ(
        invokePost(sleepRoute,
                   "{\"enabled\":false,\"dimTimeout\":12000,\"blankTimeout\":34000,\"screensaverPolicy\":\"DimOnly\"}"),
        std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_FALSE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 12000U);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 34000U);
    EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::DimOnly);

    // GET /api/display/status reflects all updated fields including screensaverPolicy
    {
        auto doc = getStatus();
        EXPECT_EQ(doc["width"].as<int>(), 256);
        EXPECT_EQ(doc["height"].as<int>(), 64);
        EXPECT_TRUE(doc["flip"].as<bool>());
        EXPECT_FALSE(doc["screensaverEnabled"].as<bool>());
        EXPECT_STREQ(doc["screensaverPolicy"].as<const char*>(), "DimOnly");
        EXPECT_EQ(doc["dimTimeout"].as<uint32_t>(), 12000U);
        EXPECT_EQ(doc["blankTimeout"].as<uint32_t>(), 34000U);
        EXPECT_EQ(doc["rotationInterval"].as<uint32_t>(), 14500U);
        EXPECT_EQ(doc["clockFontSize"].as<int>(), 3);
        EXPECT_STREQ(doc["activeBoard"].as<const char*>(), "SYS: Boot");
    }

    // POST /api/display/sleep: legacy "timeout" sets dim = timeout/2 and blank = timeout,
    // and switching back to FullSleep + action=sleep / action=wake drives screensaver state.
    EXPECT_EQ(
        invokePost(sleepRoute, "{\"enabled\":true,\"screensaverPolicy\":\"FullSleep\",\"timeout\":60000}"),
        std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_TRUE(display.getScreensaver().isEnabled());
    EXPECT_EQ(display.getScreensaver().getPolicy(), U8G2GLScreensaverPolicy::FullSleep);
    EXPECT_EQ(display.getScreensaver().getDimTimeout(), 30000U);
    EXPECT_EQ(display.getScreensaver().getBlankTimeout(), 60000U);

    EXPECT_EQ(invokePost(sleepRoute, "{\"action\":\"sleep\"}"), std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_TRUE(display.isDimmed());
    display.tick(s_nowMs);
    EXPECT_TRUE(display.isSleeping());

    EXPECT_EQ(invokePost(sleepRoute, "{\"action\":\"wake\"}"), std::make_pair(ESP_OK, 200));
    display.tick(s_nowMs);
    EXPECT_FALSE(display.isDimmed());
    EXPECT_FALSE(display.isSleeping());
}

TEST_F(LifecycleTest, CustomBootLogoWiresXbmSource) {
    g_native_u8g2_use_256x64 = 1;
    static const uint8_t customLogoBits[64] = {0xAA, 0x55, 0xFF, 0x01};
    const U8G2GLBootLogo customLogo{32, 16, customLogoBits};

    U8G2GLDisplayModule display(nullptr, &customLogo, &mockTick);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    EXPECT_EQ(display.getBootLogo(), &customLogo);
    EXPECT_EQ(ui_sys_boot_boot_logo.get_src(), customLogoBits);

    // Restore default generated UI state for subsequent tests.
    ui_init();
}
