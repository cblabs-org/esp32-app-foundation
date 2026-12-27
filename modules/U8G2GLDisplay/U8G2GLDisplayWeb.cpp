/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLDisplayWeb.cpp
 * Description: IWebContributor implementation for U8G2GLDisplayModule
 *              (portal tab registration, gzipped JS/HTML assets, and
 *              /api/display REST endpoints).
 */

// Generated UI header first (via U8G2GLDisplay.hpp) so u8g2gl_generated_config.h precedes defaults.
#include "U8G2GLDisplay.hpp"

#include <PsychicHttp.h>
#include <cstring>

#ifndef UNIT_TEST
#include "utils/serveGzipAsset.hpp"
#include "portal_assets/carousel_js.hpp"
#include "portal_assets/display_js.hpp"
#include "portal_assets/screenshot_html.hpp"
#include "portal_assets/screenshot_js.hpp"
#endif

static bool parseJsonBody(PsychicRequest* request, PsychicResponse* response, JsonDocument& doc) {
    const char* body = request->bodyCStr();
    if (body == nullptr || body[0] == '\0') {
        response->send(400, "application/json", "{\"error\":\"body_required\"}");
        return false;
    }
    const DeserializationError err = deserializeJson(doc, body);
    if (err) {
        response->send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return false;
    }
    return true;
}

const char* U8G2GLDisplayModule::getTabIcon() const {
    return "<rect x=\"2\" y=\"3\" width=\"20\" height=\"14\" rx=\"2\" ry=\"2\"/>"
           "<line x1=\"8\" y1=\"21\" x2=\"16\" y2=\"21\"/>"
           "<line x1=\"12\" y1=\"17\" x2=\"12\" y2=\"21\"/>";
}

void U8G2GLDisplayModule::registerTabs(ITabRegistry& registry) {
    registry.addTab("Display", nullptr, 50, getTabIcon(), "/display.js");
    registry.addTab("Settings", "Display", 10);
    registry.addTab("Screenshot", "Display", 20);
    registry.addTab("Carousel", "Display", 30, nullptr, "/carousel.js");
}

void U8G2GLDisplayModule::registerRoutes(PsychicHttpServer& server) {
#ifndef UNIT_TEST
    server.on("/display.js", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
        return serveGzipAsset(request, response, display_js_gz, display_js_gz_len, display_js_gz_etag, "application/javascript");
    });

    server.on("/carousel.js", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
        return serveGzipAsset(request, response, carousel_js_gz, carousel_js_gz_len, carousel_js_gz_etag, "application/javascript");
    });

    server.on("/screenshot.js", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
        return serveGzipAsset(request, response, screenshot_js_gz, screenshot_js_gz_len, screenshot_js_gz_etag, "application/javascript");
    });

    server.on("/screenshot.html", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
        return serveGzipAsset(request, response, screenshot_html_gz, screenshot_html_gz_len, screenshot_html_gz_etag, "text/html");
    });

#ifdef WITH_OTA
    _serviceHelper.setOtaPredicate([](void* ctx) {
        auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
        return self->_otaInProgress.load(std::memory_order_relaxed);
    }, this);
#endif
    _serviceHelper.registerBrightnessRoute(
        server,
        [](uint8_t value, void* ctx) {
            auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
            PendingControlCommand cmd;
            cmd.hasBrightness = true;
            cmd.brightness = value;
            cmd.persist = true;
            self->_enqueueControlCommand(cmd);
        },
        this);
    _serviceHelper.registerScreenshotRoute(server);
#endif

    server.on("/api/display/status", HTTP_GET, [this](PsychicRequest* /*request*/, PsychicResponse* response) {
        DisplayStatusSnapshot snap;
        {
            std::lock_guard<std::mutex> lock(_statusMutex);
            snap = _statusSnapshot;
        }

        JsonDocument doc;
        doc["width"] = _displayWidth;
        doc["height"] = _displayHeight;
        doc["brightness"] = snap.brightness;
        doc["dimmed"] = snap.dimmed;
        doc["sleeping"] = snap.blanked;
        doc["flip"] = snap.flip;
        doc["screensaverEnabled"] = snap.screensaverEnabled;
        doc["screensaverPolicy"] = _policyToString(snap.screensaverPolicy);
        doc["dimTimeout"] = snap.dimTimeout;
        doc["blankTimeout"] = snap.blankTimeout;
        doc["rotationInterval"] = snap.rotationInterval;
        doc["boardCount"] = snap.boardCount;
        doc["clockFontSize"] = snap.clockFontSize;
        doc["targetFps"] = snap.targetFps;
        doc["activeBoard"] = static_cast<const char*>(snap.activeBoard);

        char buf[512];
        serializeJson(doc, buf, sizeof(buf));
        response->send(200, "application/json", buf);
        return ESP_OK;
    });

    server.on("/api/display/flip", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        if (!parseJsonBody(request, response, doc)) {
            return ESP_FAIL;
        }
        if (!doc["value"].is<bool>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'value'\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        cmd.hasFlip = true;
        cmd.flip = doc["value"] | false;
        cmd.persist = true;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/sleep", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        if (!parseJsonBody(request, response, doc)) {
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        bool hasCommand = false;
        if (doc["action"].is<const char*>()) {
            const char* action = doc["action"].as<const char*>();
            if (strcmp(action, "sleep") == 0) {
                cmd.action = ControlAction::Sleep;
                hasCommand = true;
            } else if (strcmp(action, "wake") == 0) {
                cmd.action = ControlAction::Wake;
                hasCommand = true;
            }
        }
        if (doc["enabled"].is<bool>()) {
            cmd.hasScreensaverEnabled = true;
            cmd.screensaverEnabled = doc["enabled"].as<bool>();
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["screensaverPolicy"].is<const char*>()) {
            U8G2GLScreensaverPolicy policy = U8G2GLScreensaverPolicy::FullSleep;
            if (!_parsePolicy(doc["screensaverPolicy"].as<const char*>(), policy)) {
                response->send(400, "application/json", "{\"error\":\"Invalid 'screensaverPolicy'\"}");
                return ESP_FAIL;
            }
            cmd.hasScreensaverPolicy = true;
            cmd.screensaverPolicy = policy;
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["dimTimeout"].is<uint32_t>()) {
            cmd.hasDimTimeout = true;
            cmd.dimTimeout = doc["dimTimeout"].as<uint32_t>();
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["blankTimeout"].is<uint32_t>()) {
            cmd.hasBlankTimeout = true;
            cmd.blankTimeout = doc["blankTimeout"].as<uint32_t>();
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["timeout"].is<uint32_t>()) {
            const uint32_t timeout = doc["timeout"].as<uint32_t>();
            cmd.hasDimTimeout = true;
            cmd.dimTimeout = timeout / 2U;
            cmd.hasBlankTimeout = true;
            cmd.blankTimeout = timeout;
            cmd.persist = true;
            hasCommand = true;
        }

        if (hasCommand) {
            _enqueueControlCommand(cmd);
        }

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/boards", HTTP_GET, [this](PsychicRequest* /*request*/, PsychicResponse* response) {
        std::array<BoardSnapshot, MAX_SNAPSHOT_BOARDS> boards{};
        size_t boardCount = 0;
        {
            std::lock_guard<std::mutex> lock(_statusMutex);
            boardCount = (_boardSnapshotCount < MAX_SNAPSHOT_BOARDS)
                             ? _boardSnapshotCount
                             : MAX_SNAPSHOT_BOARDS;
            for (size_t i = 0; i < boardCount; ++i) {
                boards[i] = _boardSnapshots[i];
            }
        }

        JsonDocument doc;
        JsonArray boardsArr = doc["boards"].to<JsonArray>();

        for (size_t i = 0; i < boardCount; ++i) {
            const auto& board = boards[i];
            JsonObject entry = boardsArr.add<JsonObject>();
            entry["index"] = board.index;
            entry["name"] = static_cast<const char*>(board.name);
            entry["isActive"] = board.isActive;
            entry["isExpired"] = board.isExpired;
        }

        String output;
        serializeJson(doc, output);
        response->send(200, "application/json", output.c_str());
        return ESP_OK;
    });

    server.on("/api/display/interval", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        if (!parseJsonBody(request, response, doc)) {
            return ESP_FAIL;
        }
        if (!doc["value"].is<uint32_t>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'value'\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        cmd.hasRotationInterval = true;
        cmd.rotationInterval = doc["value"].as<uint32_t>();
        cmd.persist = true;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/clockFontSize", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        if (!parseJsonBody(request, response, doc)) {
            return ESP_FAIL;
        }
        if (!doc["value"].is<int>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'value'\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        cmd.hasClockFontSize = true;
        cmd.clockFontSize = _clampClockFontSize(doc["value"] | 2);
        cmd.persist = true;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/show", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        if (!parseJsonBody(request, response, doc)) {
            return ESP_FAIL;
        }
        if (!doc["index"].is<int>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'index'\"}");
            return ESP_FAIL;
        }

        const int idx = doc["index"] | 0;
        int boardCount = 0;
        {
            std::lock_guard<std::mutex> lock(_statusMutex);
            boardCount = _statusSnapshot.boardCount;
        }
        if (idx < 0 || idx >= boardCount) {
            response->send(400, "application/json", "{\"error\":\"Index out of range\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        cmd.hasShowIndex = true;
        cmd.showIndex = idx;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });
}
