/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * Test: test/test_unit/test_displayServiceHelper/test_displayServiceHelper.cpp
 * Description: Implementation of MockDisplayModuleForScreenshot class.
 */

#include <gtest/gtest.h>
#include <string>
#include <utility>
#include "DisplayServiceHelper.h"
#include "interfaces/IDisplayModule.hpp"
#include <PsychicHttp.h>

class MockDisplayModuleForScreenshot : public IDisplayModule {
public:
    bool capturePNG_called = false;
    bool captureStoredPNG_called = false;
    int setBrightnessCalls = 0;
    uint8_t lastBrightness = 0;

    bool capturePNG(Print& sink) override {
        capturePNG_called = true;
        sink.write('1');
        return true;
    }
    bool captureStoredPNG(Print& sink) override {
        captureStoredPNG_called = true;
        sink.write('1');
        return true;
    }
    
    uint16_t getDisplayWidth() const override { return 100; }
    uint16_t getDisplayHeight() const override { return 100; }
    void setBrightness(uint8_t level) override {
        ++setBrightnessCalls;
        lastBrightness = level;
    }
    uint8_t getBrightness() const override { return 255; }
    void resetActivity() override {}
    bool isDimmed() const override { return false; }
    bool isSleeping() const override { return false; }
    void showSystemState(const SystemDisplayParams& params) override {}
    bool beginEarly() override { return true; }
    void reportStatus(const char* message, float progress = -1.0f) override {}
    void reportError(const char* errorMessage) override {}
    void clearStatus() override {}
};

namespace {

class PostJsonRequest : public PsychicRequest {
public:
    explicit PostJsonRequest(std::string bodyText) : _body(std::move(bodyText)) {}

    std::string body() override { return _body; }
    size_t contentLength() override { return _body.size(); }
    const char* bodyCStr() override { return _body.c_str(); }
    int method() override { return HTTP_POST; }

private:
    std::string _body;
};

PsychicHttpRequestCallback findRouteHandler(const PsychicHttpServer& server,
                                            const char* uri,
                                            int method) {
    for (const auto& route : server.routes) {
        if (route.uri == uri && route.method == method) {
            return route.handler;
        }
    }
    return nullptr;
}

} // namespace

TEST(DisplayServiceHelperTest, ScreenshotUsesExecutorWhenAvailable) {
    MockDisplayModuleForScreenshot display;
    DisplayServiceHelper helper(&display);
    
    // Default: executor stub is available
    EXPECT_TRUE(helper.getExecutor()._stubAvailable);
    
    PsychicHttpServer server;
    helper.registerScreenshotRoute(server);
    
    PsychicHttpRequestCallback handler = nullptr;
    for (const auto& route : server.routes) {
        if (route.uri == "/api/display/screenshot") {
            handler = route.handler;
            break;
        }
    }
    ASSERT_NE(handler, nullptr);
    
    PsychicRequest req;
    PsychicResponse res;
    handler(&req, &res);
    
    // DeepStackExecutor stub is available → capturePNG (primary path)
    EXPECT_TRUE(display.capturePNG_called);
    EXPECT_FALSE(display.captureStoredPNG_called);
}

TEST(DisplayServiceHelperTest, ScreenshotUsesStoredPNGWhenExecutorNotAvailable) {
    MockDisplayModuleForScreenshot display;
    DisplayServiceHelper helper(&display);
    
    // Force executor to report unavailable via test accessor
    helper.getExecutor()._stubAvailable = false;
    
    PsychicHttpServer server;
    helper.registerScreenshotRoute(server);
    
    PsychicHttpRequestCallback handler = nullptr;
    for (const auto& route : server.routes) {
        if (route.uri == "/api/display/screenshot") {
            handler = route.handler;
            break;
        }
    }
    ASSERT_NE(handler, nullptr);
    
    PsychicRequest req;
    PsychicResponse res;
    handler(&req, &res);
    
    // Executor not available → stored-PNG fallback
    EXPECT_FALSE(display.capturePNG_called);
    EXPECT_TRUE(display.captureStoredPNG_called);
}

TEST(DisplayServiceHelperTest, ScreenshotOTAGate) {
    MockDisplayModuleForScreenshot display;
    DisplayServiceHelper helper(&display);
    
    helper.setOtaPredicate([](void*) { return true; }); // OTA active
    
    PsychicHttpServer server;
    helper.registerScreenshotRoute(server);
    
    PsychicHttpRequestCallback handler = nullptr;
    for (const auto& route : server.routes) {
        if (route.uri == "/api/display/screenshot") {
            handler = route.handler;
            break;
        }
    }
    ASSERT_NE(handler, nullptr);
    
    PsychicRequest req;
    PsychicResponse res;
    handler(&req, &res);
    
    // Should short-circuit and not call capture
    EXPECT_FALSE(display.capturePNG_called);
    EXPECT_FALSE(display.captureStoredPNG_called);
}

TEST(DisplayServiceHelperTest, BrightnessRouteDefaultAppliesDirectlyAndSaves) {
    MockDisplayModuleForScreenshot display;
    DisplayServiceHelper helper(&display);

    int saveCalls = 0;
    helper.setSaveCallback([](void* ctx) {
        ++(*static_cast<int*>(ctx));
    }, &saveCalls);

    PsychicHttpServer server;
    helper.registerBrightnessRoute(server);

    PsychicHttpRequestCallback handler =
        findRouteHandler(server, "/api/display/brightness", HTTP_POST);
    ASSERT_NE(handler, nullptr);

    // Negative value clamps to 0
    {
        PostJsonRequest req(R"({"value":-5})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(display.setBrightnessCalls, 1);
        EXPECT_EQ(display.lastBrightness, 0);
        EXPECT_EQ(saveCalls, 1);
    }

    // Overflow value clamps to 255
    {
        PostJsonRequest req(R"({"value":300})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(display.setBrightnessCalls, 2);
        EXPECT_EQ(display.lastBrightness, 255);
        EXPECT_EQ(saveCalls, 2);
    }

    // Mid-range value applied verbatim
    {
        PostJsonRequest req(R"({"value":128})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(display.setBrightnessCalls, 3);
        EXPECT_EQ(display.lastBrightness, 128);
        EXPECT_EQ(saveCalls, 3);
    }

    // Empty body -> 400 / ESP_FAIL
    {
        PostJsonRequest req("");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_FAIL);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);
        EXPECT_EQ(display.setBrightnessCalls, 3);
        EXPECT_EQ(saveCalls, 3);
    }

    // Invalid JSON -> 400 / ESP_FAIL
    {
        PostJsonRequest req("{not valid json");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_FAIL);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);
        EXPECT_EQ(display.setBrightnessCalls, 3);
        EXPECT_EQ(saveCalls, 3);
    }

    // Missing 'value' field -> 400 / ESP_FAIL
    {
        PostJsonRequest req(R"({"brightness":100})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_FAIL);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);
        EXPECT_EQ(display.setBrightnessCalls, 3);
        EXPECT_EQ(saveCalls, 3);
    }
}

TEST(DisplayServiceHelperTest, BrightnessRouteDeferredCallbackSkipsDirectSetAndSave) {
    MockDisplayModuleForScreenshot display;
    DisplayServiceHelper helper(&display);

    int saveCalls = 0;
    helper.setSaveCallback([](void* ctx) {
        ++(*static_cast<int*>(ctx));
    }, &saveCalls);

    struct DeferredCtx {
        int calls = 0;
        uint8_t lastValue = 0;
    } deferredCtx;

    auto deferredCb = [](uint8_t value, void* ctx) {
        auto* state = static_cast<DeferredCtx*>(ctx);
        ++state->calls;
        state->lastValue = value;
    };

    PsychicHttpServer server;
    helper.registerBrightnessRoute(server, deferredCb, &deferredCtx);

    PsychicHttpRequestCallback handler =
        findRouteHandler(server, "/api/display/brightness", HTTP_POST);
    ASSERT_NE(handler, nullptr);

    // Negative value clamps to 0
    {
        PostJsonRequest req(R"({"value":-10})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(deferredCtx.calls, 1);
        EXPECT_EQ(deferredCtx.lastValue, 0);
        EXPECT_EQ(display.setBrightnessCalls, 0);
        EXPECT_EQ(saveCalls, 0);
    }

    // Overflow value clamps to 255
    {
        PostJsonRequest req(R"({"value":999})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(deferredCtx.calls, 2);
        EXPECT_EQ(deferredCtx.lastValue, 255);
        EXPECT_EQ(display.setBrightnessCalls, 0);
        EXPECT_EQ(saveCalls, 0);
    }

    // Mid-range value applied verbatim
    {
        PostJsonRequest req(R"({"value":180})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_OK);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 200);
        EXPECT_EQ(deferredCtx.calls, 3);
        EXPECT_EQ(deferredCtx.lastValue, 180);
        EXPECT_EQ(display.setBrightnessCalls, 0);
        EXPECT_EQ(saveCalls, 0);
    }

    // Invalid body does not invoke deferred callback
    {
        PostJsonRequest req(R"({"value":"not_an_int"})");
        PsychicResponse res;
        EXPECT_EQ(handler(&req, &res), ESP_FAIL);
        ASSERT_EQ(res.sentResponses.size(), 1u);
        EXPECT_EQ(std::get<0>(res.sentResponses[0]), 400);
        EXPECT_EQ(deferredCtx.calls, 3);
        EXPECT_EQ(display.setBrightnessCalls, 0);
        EXPECT_EQ(saveCalls, 0);
    }
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
