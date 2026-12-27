#pragma once

#include <cstdint>
#include <ArduinoJson.h>
#include "DeepStackExecutor.h"

class IDisplayModule;
class PsychicHttpServer;
class MCPToolRegistry;
class BufferStream;

class DisplayServiceHelper {
public:
    using SaveCallback = void (*)(void* ctx);
    using OtaPredicate = bool (*)(void* ctx);
    using BrightnessCallback = void (*)(uint8_t value, void* ctx);

    explicit DisplayServiceHelper(IDisplayModule* display);

    /// Set optional callback to persist config after mutations (brightness, etc.)
    void setSaveCallback(SaveCallback callback, void* ctx = nullptr);

    /// Set OTA active predicate to gate screenshots during updates
    void setOtaPredicate(OtaPredicate isOtaActive, void* ctx = nullptr) {
        _isOtaActive = isOtaActive;
        _otaCtx = ctx;
    }

    // Route helpers

    /**
     * @brief Register POST /api/display/brightness route on the HTTP server.
     *
     * Validates the JSON request body and clamps integer `value` to `[0, 255]`.
     * When @p onBrightness is non-null, invokes `onBrightness(clamped, brightnessCtx)`
     * without calling `_display->setBrightness()` or `_saveCallback()` on the HTTP
     * task thread. When @p onBrightness is null, applies brightness synchronously via
     * `_display->setBrightness()` and invokes `_saveCallback()` if configured.
     *
     * @param server        HTTP server on which to register the route.
     * @param onBrightness  Optional deferred brightness callback.
     * @param brightnessCtx Opaque context pointer passed to @p onBrightness.
     */
    void registerBrightnessRoute(PsychicHttpServer& server,
                                 BrightnessCallback onBrightness = nullptr,
                                 void* brightnessCtx = nullptr);
    void registerScreenshotRoute(PsychicHttpServer& server);
    void populateCommonStatus(JsonDocument& doc);

    // MCP helpers
    void registerCaptureTool(MCPToolRegistry& registry);
    void populateCommonMCPStatus(JsonObject& result);

#ifdef UNIT_TEST
    /// Test-only accessor for the executor (allows setting _stubAvailable)
    DeepStackExecutor& getExecutor() { return _executor; }
#endif

private:
    IDisplayModule* _display;
    SaveCallback _saveCallback = nullptr;
    void* _saveCtx = nullptr;
    OtaPredicate _isOtaActive = nullptr;
    void* _otaCtx = nullptr;

    bool isOtaActive() const {
        return _isOtaActive ? _isOtaActive(_otaCtx) : false;
    }

    // Start with 16384, we will measure this and update it.
    // The PA will measure the peak high-water-mark using the ESP_LOGI output
    // and adjust this size in a future step if necessary.
    DeepStackExecutor _executor{16384, "png_worker"};

    /**
     * @brief Shared capture logic: routes PNG generation through DeepStackExecutor
     *        with OTA gate and stored-PNG fallback.
     * @param stream The BufferStream to write the PNG data into.
     * @return true if capture succeeded, false otherwise.
     */
    bool capturePNGToStream(BufferStream& stream);
};
