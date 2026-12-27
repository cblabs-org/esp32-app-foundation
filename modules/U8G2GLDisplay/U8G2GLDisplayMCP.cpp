/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLDisplayMCP.cpp
 * Description: IMCPContributor implementation for U8G2GLDisplayModule
 *              (display_status, display_control, and capture_display tools).
 */

// Generated UI header first (via U8G2GLDisplay.hpp) so u8g2gl_generated_config.h precedes defaults.
#include "U8G2GLDisplay.hpp"

#include "MCPToolRegistry.hpp"
#include "platform/LogShim.h"

#include <cstring>

static constexpr const char* TAG = "U8G2GLDisplayMCP";

void U8G2GLDisplayModule::registerMCPTools(MCPToolRegistry& registry) {
#ifndef UNIT_TEST
    _serviceHelper.registerCaptureTool(registry);
#endif

    registry.addTool(
        "display_status",
        "Get current display state including brightness, flip, active board, screensaver status, and carousel info",
        [](void* ctx, JsonObject& params, JsonObject& result) {
            auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
            (void)params;

            DisplayStatusSnapshot snap;
            {
                std::lock_guard<std::mutex> lock(self->_statusMutex);
                snap = self->_statusSnapshot;
            }

            result["width"] = self->_displayWidth;
            result["height"] = self->_displayHeight;
            result["brightness"] = snap.brightness;
            result["dimmed"] = snap.dimmed;
            result["sleeping"] = snap.blanked;
            result["flip"] = snap.flip;
            result["clockFontSize"] = snap.clockFontSize;
            result["targetFps"] = snap.targetFps;
            result["activeBoard"] = static_cast<const char*>(snap.activeBoard);
            result["screensaverPolicy"] = _policyToString(snap.screensaverPolicy);

            JsonObject ss = result["screensaver"].to<JsonObject>();
            ss["enabled"] = snap.screensaverEnabled;
            if (snap.blanked) {
                ss["state"] = "blanked";
            } else if (snap.dimmed) {
                ss["state"] = "dimmed";
            } else {
                ss["state"] = "active";
            }
            ss["dimTimeout"] = snap.dimTimeout;
            ss["blankTimeout"] = snap.blankTimeout;
            ss["policy"] = _policyToString(snap.screensaverPolicy);

            JsonObject car = result["carousel"].to<JsonObject>();
            car["boardCount"] = snap.boardCount;
            car["rotationInterval"] = snap.rotationInterval;
            car["suspended"] = snap.carouselSuspended;
        },
        this,
        /* mutatesState = */ false
    );

    static constexpr char kDisplayControlSchema[] =
        R"json({"type":"object","properties":{"action":{"type":"string","description":"Immediate action: 'wake' to reset inactivity, 'sleep' to force screensaver","enum":["wake","sleep"]},"brightness":{"type":"integer","description":"Display brightness level (0-255)","minimum":0,"maximum":255},"screensaverEnabled":{"type":"boolean","description":"Enable or disable the screensaver"},"screensaverPolicy":{"type":"string","description":"Screensaver power policy ('DimOnly' or 'FullSleep')","enum":["DimOnly","FullSleep"]},"dimTimeout":{"type":"integer","description":"Milliseconds of inactivity before dimming"},"blankTimeout":{"type":"integer","description":"Milliseconds of inactivity before blanking"},"flip":{"type":"boolean","description":"Flip display 180 degrees"},"clockFontSize":{"type":"integer","description":"Screensaver clock size (1=small, 2=medium, 3=large)","minimum":1,"maximum":3},"rotationInterval":{"type":"integer","description":"Carousel rotation interval in milliseconds"}}})json";

    registry.addTool(
        "display_control",
        "Control display settings: wake/sleep, brightness, screensaver, screensaverPolicy, timeouts, flip, clockFontSize, and rotationInterval",
        kDisplayControlSchema,
        [](void* ctx, JsonObject& params, JsonObject& result) {
            auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
            PendingControlCommand cmd;
            bool hasCommand = false;

            if (params["action"].is<const char*>()) {
                const char* action = params["action"].as<const char*>();
                if (strcmp(action, "wake") == 0) {
                    cmd.action = ControlAction::Wake;
                    hasCommand = true;
                } else if (strcmp(action, "sleep") == 0) {
                    cmd.action = ControlAction::Sleep;
                    hasCommand = true;
                }
            }

            if (params["brightness"].is<int>()) {
                cmd.hasBrightness = true;
                cmd.brightness = _clampBrightness(params["brightness"].as<int>());
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["screensaverEnabled"].is<bool>()) {
                cmd.hasScreensaverEnabled = true;
                cmd.screensaverEnabled = params["screensaverEnabled"].as<bool>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["screensaverPolicy"].is<const char*>()) {
                U8G2GLScreensaverPolicy policy = U8G2GLScreensaverPolicy::FullSleep;
                if (_parsePolicy(params["screensaverPolicy"].as<const char*>(), policy)) {
                    cmd.hasScreensaverPolicy = true;
                    cmd.screensaverPolicy = policy;
                    cmd.persist = true;
                    hasCommand = true;
                }
            }

            if (params["dimTimeout"].is<uint32_t>()) {
                cmd.hasDimTimeout = true;
                cmd.dimTimeout = params["dimTimeout"].as<uint32_t>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["blankTimeout"].is<uint32_t>()) {
                cmd.hasBlankTimeout = true;
                cmd.blankTimeout = params["blankTimeout"].as<uint32_t>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["flip"].is<bool>()) {
                cmd.hasFlip = true;
                cmd.flip = params["flip"].as<bool>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["clockFontSize"].is<int>()) {
                cmd.hasClockFontSize = true;
                cmd.clockFontSize = _clampClockFontSize(params["clockFontSize"].as<int>());
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["rotationInterval"].is<uint32_t>()) {
                cmd.hasRotationInterval = true;
                cmd.rotationInterval = params["rotationInterval"].as<uint32_t>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (hasCommand) {
                self->_enqueueControlCommand(cmd);
            }

            result["status"] = "ok";
        },
        this,
        /* mutatesState = */ true
    );

    ESP_LOGI(TAG, "Registered MCP tools: display_status, display_control");
}
