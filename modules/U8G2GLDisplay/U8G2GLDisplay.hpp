/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLDisplay.hpp
 * Description: Standalone declarative U8G2GL display module mirroring
 *              LVGLDisplayModule with full framework interface parity
 *              (ITickable, IConfigurable, IWebContributor, IMCPContributor,
 *              IDisplayModule, IOtaMaintenanceModule).
 */

#pragma once

// Generated UI header first so u8g2gl_generated_config.h precedes defaults.
#include "ui.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

#include <ArduinoJson.h>
#include <U8g2lib.h>
#include "board.h"

#include "interfaces/ITickable.hpp"
#include "interfaces/IConfigurable.hpp"
#include "interfaces/IWebContributor.hpp"
#include "interfaces/IMCPContributor.hpp"
#include "interfaces/IDisplayModule.hpp"
#include "interfaces/IOtaMaintenanceModule.hpp"
#include "events/AppConfiguringPayload.hpp"
#include "events/PreconditionHealthPayload.hpp"
#include <types/BootBranding.h>

#include "IU8G2GLScreen.hpp"
#include "U8G2GLCarouselEngine.hpp"
#include "U8G2GLScreensaverController.hpp"
#include "screens/U8G2GLFaultScreen.hpp"
#include "screens/DiagnosticsScreen.hpp"
#include "screens/SystemScreens.hpp"

#ifndef UNIT_TEST
#include "PngWriter.h"
#include "DisplayServiceHelper.h"
#endif

class EventBus;
class ConfigManager;
class MCPToolRegistry;

#ifndef DISPLAY_MESSAGE_PAYLOAD_DEFINED
#define DISPLAY_MESSAGE_PAYLOAD_DEFINED
struct DisplayMessagePayload {
    const char* message;  ///< Text to display
    uint32_t durationMs;  ///< Duration in ms (0 = until cleared)
};
#endif

#ifndef DISPLAY_BOARD_CHANGED_PAYLOAD_DEFINED
#define DISPLAY_BOARD_CHANGED_PAYLOAD_DEFINED
struct DisplayBoardChangedPayload {
    const char* boardName;  ///< Active screen name
    int boardIndex;         ///< Carousel index, or -1 for modal/system screen
};
#endif

/**
 * @brief Standalone boot logo descriptor (optional metadata/override).
 */
struct U8G2GLBootLogo {
    uint16_t width;
    uint16_t height;
    const uint8_t* bits;
};

namespace U8G2GLDisplayEvents {
    constexpr const char* DISPLAY_SLEEP = "display.sleep";
    constexpr const char* DISPLAY_WAKE = "display.wake";
    constexpr const char* DISPLAY_BOARD_CHANGED = "display.board.changed";
    constexpr const char* DISPLAY_MESSAGE = "display.message";
}

#ifndef U8G2_DISPLAY_TYPE
#define U8G2_DISPLAY_TYPE U8G2_SSD1322_NHD_256X64_F_4W_HW_SPI
#endif

#ifndef U8G2GL_TICK_BUDGET_MS
#define U8G2GL_TICK_BUDGET_MS 66
#endif

/**
 * @brief Standalone U8G2GL display module with tear-free 1bpp snapshot capture.
 */
class U8G2GLDisplayModule : public ITickable, public IConfigurable, public IWebContributor, public IMCPContributor, public IDisplayModule, public IOtaMaintenanceModule {
public:
    // -------------------------------------------------------------------------
    // Lifecycle
    // -------------------------------------------------------------------------

    explicit U8G2GLDisplayModule(const BootBranding* branding = nullptr,
                                 const U8G2GLBootLogo* bootLogo = nullptr,
                                 u8g2gl_tick_cb_t tickCb = nullptr);
    ~U8G2GLDisplayModule() override;

    U8G2GLDisplayModule(const U8G2GLDisplayModule&) = delete;
    U8G2GLDisplayModule& operator=(const U8G2GLDisplayModule&) = delete;

    /**
     * @brief Phase 1: Initialize SPI, U8G2, u8g2gl runtime, and boot splash.
     *
     * Verifies ui_display_matches(_u8g2); activates U8G2GLFaultScreen ONLY on
     * panel size/rotation mismatch.
     */
    void bootstrapHardware();

    /** @brief IBootReporter Phase 1 hook. */
    bool beginEarly() override;

    /**
     * @brief Phase 2: Subscribe to EventBus topics and transition to tick-driven rendering.
     */
    void begin(EventBus* eventBus = nullptr);

    // -------------------------------------------------------------------------
    // ITickable
    // -------------------------------------------------------------------------

    void tick(uint32_t now) override;
    uint32_t getTickBudgetMs() const override { return U8G2GL_TICK_BUDGET_MS; }
    const char* getTickName() const override { return "U8G2GLDisplay"; }

    // -------------------------------------------------------------------------
    // Layer Management
    // -------------------------------------------------------------------------

    void showBase(IU8G2GLScreen* screen);
    void showModal(IU8G2GLScreen* screen);
    void clearModal();
    IU8G2GLScreen* visibleScreen() const;

    // -------------------------------------------------------------------------
    // IDisplayModule / IBootReporter
    // -------------------------------------------------------------------------

    uint16_t getDisplayWidth() const override;
    uint16_t getDisplayHeight() const override;
    void setBrightness(uint8_t brightness) override;
    uint8_t getBrightness() const override { return _cachedBrightness.load(std::memory_order_relaxed); }
    void resetActivity() override;
    bool isDimmed() const override;
    bool isSleeping() const override;
    bool capturePNG(Print& sink) override;
    bool captureStoredPNG(Print& sink) override;
    void showSystemState(const SystemDisplayParams& params) override;

    void reportStatus(const char* message, float progress = -1.0f) override;
    void reportError(const char* errorMessage) override;
    void clearStatus() override;
    void setAppTitle(const char* title) override;

    // -------------------------------------------------------------------------
    // IConfigurable (namespace: "display", schema v3)
    // -------------------------------------------------------------------------

    const char* getConfigNamespace() const override { return "display"; }
    int getSchemaVersion() const override { return 3; }
    void applyConfig(const JsonObject& section) override;
    void serializeConfig(JsonObject& section) const override;
    void resetConfig() override;

    // -------------------------------------------------------------------------
    // IWebContributor
    // -------------------------------------------------------------------------

    void registerRoutes(PsychicHttpServer& server) override;
    const char* getApiPrefix() const override { return "/api/display"; }
    const char* getTabIcon() const;
    void registerTabs(ITabRegistry& registry) override;

    // -------------------------------------------------------------------------
    // IMCPContributor
    // -------------------------------------------------------------------------

    void registerMCPTools(MCPToolRegistry& registry) override;

    // -------------------------------------------------------------------------
    // Runtime Configuration Setters & Getters
    // -------------------------------------------------------------------------

    void setConfigManager(ConfigManager* cm) { _configManager = cm; }
    void setFlipScreen(bool flip);
    bool getFlipScreen() const { return _flipScreen; }
    void setSleepTimeout(uint32_t timeoutMs);
    void setRotationInterval(uint32_t intervalMs);
    void setTargetFps(uint8_t fps);
    uint8_t getTargetFps() const { return _targetFps; }
    uint32_t getTargetFrameIntervalMs() const { return _targetFrameIntervalMs; }
    void setClockFontSize(uint8_t size);
    uint8_t getClockFontSize() const;

    // -------------------------------------------------------------------------
    // Accessors & Testability Hooks
    // -------------------------------------------------------------------------

    bool isFaultMode() const { return _faultMode; }
    bool isBootstrapMode() const { return _bootstrapMode; }
    bool isUiInitialized() const { return _uiInitialized; }

    U8G2GLFaultScreen& getFaultScreen() { return _faultScreen; }
    const U8G2GLFaultScreen& getFaultScreen() const { return _faultScreen; }

    U8G2GLCarouselEngine& getCarousel() { return _carousel; }
    const U8G2GLCarouselEngine& getCarousel() const { return _carousel; }

    U8G2GLScreensaverController& getScreensaver() { return _screensaver; }
    const U8G2GLScreensaverController& getScreensaver() const { return _screensaver; }

    DiagnosticsScreen& getDiagnostics() { return _diagnosticsScreen; }
    const DiagnosticsScreen& getDiagnostics() const { return _diagnosticsScreen; }

    BootScreenController& getBootScreen() { return _bootScreen; }
    const BootScreenController& getBootScreen() const { return _bootScreen; }

    const BootBranding* getBranding() const { return _branding; }
    const U8G2GLBootLogo* getBootLogo() const { return _bootLogo; }

    size_t getFrameSnapshotSize() const;
    size_t copyFrameSnapshot(uint8_t* out, size_t maxBytes) const;

    void setTickCallback(u8g2gl_tick_cb_t cb);
    u8g2gl_tick_cb_t getTickCallback() const { return _tickCb; }

    static constexpr size_t MAX_SNAPSHOT_BOARDS = 16;
    static constexpr size_t BOARD_NAME_CAPACITY = 32;
    static constexpr size_t MAX_PENDING_CONTROL_COMMANDS = 16;
    static constexpr size_t MAX_PENDING_PRECONDITION_UPDATES = 16;

#ifdef WITH_U8G2GL_INPUT
    static constexpr size_t MAX_PENDING_INPUT_EVENTS = 16;
    static constexpr int32_t MAX_ENCODER_STEPS_PER_EVENT = 16;
    static u8g2gl_event_t mapButtonInputEvent(const char* topic, const char* buttonId);
    static u8g2gl_event_t mapEncoderInputEvent(int32_t delta);
#endif

    U8G2& getU8g2() { return _u8g2; }
    const U8G2& getU8g2() const { return _u8g2; }

private:
    enum class ControlAction : uint8_t {
        None,
        Wake,
        Sleep
    };

    struct PendingControlCommand {
        uint32_t dimTimeout = 0U;
        uint32_t blankTimeout = 0U;
        uint32_t rotationInterval = 0U;
        int showIndex = -1;
        ControlAction action = ControlAction::None;
        U8G2GLScreensaverPolicy screensaverPolicy = U8G2GLScreensaverPolicy::FullSleep;
        uint8_t brightness = 0;
        uint8_t clockFontSize = 2;
        bool hasBrightness = false;
        bool hasFlip = false;
        bool flip = false;
        bool hasScreensaverEnabled = false;
        bool screensaverEnabled = true;
        bool hasScreensaverPolicy = false;
        bool hasDimTimeout = false;
        bool hasBlankTimeout = false;
        bool hasRotationInterval = false;
        bool hasClockFontSize = false;
        bool hasShowIndex = false;
        bool persist = false;
    };

    struct PendingConfiguringSnapshot {
        char preconditionName[48] = {};
        char hostname[48] = {};
        char deviceIP[32] = {};
        char helpText[96] = {};
        Severity severity = Severity::NeedsUser;
    };

    struct PendingPreconditionSnapshot {
        char name[32] = {};
        PreconditionRole role = PreconditionRole::Operational;
        Cause cause = Cause::NotConfigured;
        Severity severity = Severity::NeedsUser;
        bool everMet = false;
    };

    struct BoardSnapshot {
        int index = 0;
        char name[BOARD_NAME_CAPACITY] = {};
        bool isActive = false;
        bool isExpired = false;
    };

    struct DisplayStatusSnapshot {
        uint8_t brightness = 255;
        bool flip = false;
        bool screensaverEnabled = true;
        U8G2GLScreensaverPolicy screensaverPolicy = U8G2GLScreensaverPolicy::FullSleep;
        bool dimmed = false;
        bool blanked = false;
        uint32_t dimTimeout = U8G2GLScreensaverController::DEFAULT_DIM_TIMEOUT_MS;
        uint32_t blankTimeout = U8G2GLScreensaverController::DEFAULT_BLANK_TIMEOUT_MS;
        uint32_t rotationInterval = U8G2GLCarouselEngine::DEFAULT_INTERVAL_MS;
        int boardCount = 0;
        bool carouselSuspended = false;
        uint8_t clockFontSize = 2;
        uint8_t targetFps = 30;
        char activeBoard[BOARD_NAME_CAPACITY] = "none";
    };

    static uint32_t _defaultTickCb();
    static void _copyBoundedString(char* dst, size_t dstSize, const char* src, const char* fallback = "");
    static uint8_t _clampBrightness(int value);
    static uint8_t _clampClockFontSize(int value);
    static uint8_t _clampTargetFps(int value);
    static const char* _policyToString(U8G2GLScreensaverPolicy policy);
    static bool _parsePolicy(const char* str, U8G2GLScreensaverPolicy& out);

    uint32_t _currentNowMs() const;
    void _initHardwareAndUi();
    void _drainPendingEvents(uint32_t now);
#ifdef WITH_U8G2GL_INPUT
    void _enqueueInputEvent(u8g2gl_event_t event);
    void _drainPendingInput();
#endif
    void _enqueueControlCommand(const PendingControlCommand& cmd);
    void _syncStatusSnapshot();
    void _syncStatusSnapshotIfNeeded();
    void _publishBoardChanged(IU8G2GLScreen* visible);
    bool _updateFrameSnapshot();

#ifdef WITH_OTA
    static void _onOtaProgress(const char* topic, const void* payload, void* ctx);
#endif
    static void _onDisplayMessage(const char* topic, const void* payload, void* ctx);
    static void _onAppConfiguring(const char* topic, const void* payload, void* ctx);
    static void _onAppRunning(const char* topic, const void* payload, void* ctx);
    static void _onPreconditionHealth(const char* topic, const void* payload, void* ctx);
#ifdef WITH_U8G2GL_INPUT
    static void _onButtonClick(const char* topic, const void* payload, void* ctx);
    static void _onButtonLongPress(const char* topic, const void* payload, void* ctx);
    static void _onEncoderRotate(const char* topic, const void* payload, void* ctx);
#endif

    // --- Owned U8G2 display driver ---
#if defined(PIN_DISPLAY_CS) && PIN_IS_VALID(PIN_DISPLAY_CS)
    U8G2_DISPLAY_TYPE _u8g2{
        U8G2_R0,
        static_cast<uint8_t>(PIN_DISPLAY_CS),
        static_cast<uint8_t>(PIN_DISPLAY_DC),
        PIN_IS_VALID(PIN_DISPLAY_RST) ? static_cast<uint8_t>(PIN_DISPLAY_RST) : static_cast<uint8_t>(U8X8_PIN_NONE)
    };
#else
    U8G2_DISPLAY_TYPE _u8g2{U8G2_R0};
#endif

    // Mutable so bootstrapHardware()/begin() refresh after _u8g2.begin().
    uint16_t _displayWidth = _u8g2.getDisplayWidth();
    uint16_t _displayHeight = _u8g2.getDisplayHeight();

    const BootBranding* _branding = nullptr;
    const U8G2GLBootLogo* _bootLogo = nullptr;
    const char* _appTitle = nullptr;
    u8g2gl_tick_cb_t _tickCb = nullptr;

    EventBus* _eventBus = nullptr;
    ConfigManager* _configManager = nullptr;

    // --- Sub-systems ---
    U8G2GLCarouselEngine _carousel;
    U8G2GLScreensaverController _screensaver;
    U8G2GLFaultScreen _faultScreen;

    // --- Owned screen controllers (8 contracted XML screens) ---
    BootScreenController _bootScreen;
    ConfiguringScreenController _configuringScreen;
    WiFiWizardScreenController _wifiWizard;
    OtaProgressScreenController _otaScreen;
    ErrorScreenController _errorScreen;
    GateHelperScreenController _gateHelper;
    ScreensaverScreenController _screensaverScreen;
    DiagnosticsScreen _diagnosticsScreen;

    // --- Layering & lifecycle state ---
    IU8G2GLScreen* _baseScreen = nullptr;
    IU8G2GLScreen* _modal = nullptr;
    bool _uiInitialized = false;
    bool _faultMode = false;
    bool _bootstrapMode = false;
    bool _hasRendered = false;
    uint32_t _lastRenderMs = 0U;
    uint32_t _lastUiHandlerMs = 0U;
    uint32_t _nextUiDeadlineMs = 0U;
    float _lastBootProgress = 0.0f;

    // --- Display settings ---
    uint8_t _brightness = 255;
    bool _flipScreen = false;
    uint8_t _targetFps = 30;
    uint32_t _targetFrameIntervalMs = 33U;
    uint8_t _clockFontSize = 2;

    // --- Cached atomics for lock-free IDisplayModule reads from HTTP/MCP threads ---
    std::atomic<uint8_t> _cachedBrightness{255};
    std::atomic<bool> _cachedDimmed{false};
    std::atomic<bool> _cachedSleeping{false};

    // --- Status snapshot change detection (loopTask-only) ---
    bool _statusDirty = true;
    uint32_t _lastCarouselRev = UINT32_MAX;
    uint32_t _lastScreensaverRev = UINT32_MAX;
    const IU8G2GLScreen* _lastVisibleScreen = nullptr;

    // --- Status snapshot for HTTP/MCP readers (never nested with other mutexes) ---
    mutable std::mutex _statusMutex;
    DisplayStatusSnapshot _statusSnapshot;
    std::array<BoardSnapshot, MAX_SNAPSHOT_BOARDS> _boardSnapshots{};
    size_t _boardSnapshotCount = 0;

    // --- Tear-free 1bpp tile snapshot buffer (2048 bytes on 256x64 SSD1322) ---
    mutable std::mutex _frameSnapshotMutex;
    std::vector<uint8_t> _frameSnapshot;

    // --- Persistent EventBus publish payload ---
    DisplayBoardChangedPayload _boardChangedPayload{nullptr, -1};

    // --- Deferred cross-thread EventBus state ---
    std::mutex _pendingEventMutex;
#ifdef WITH_OTA
    std::atomic<bool> _otaInProgress{false};
    std::atomic<bool> _pendingOtaUpdate{false};
    std::atomic<bool> _pendingOtaComplete{false};
    bool _pendingOtaSuccess = false;
    float _pendingOtaProgress = 0.0f;
    char _pendingOtaStatus[64] = {};
#endif
    std::atomic<bool> _pendingMessage{false};
    char _pendingMessageText[128] = {};
    uint32_t _pendingMessageDurationMs = 0U;
    std::atomic<bool> _pendingConfiguring{false};
    PendingConfiguringSnapshot _pendingConfiguringPayload{};
    std::atomic<bool> _pendingAppRunning{false};
    std::atomic<bool> _pendingPreconditionHealth{false};
    std::array<PendingPreconditionSnapshot, MAX_PENDING_PRECONDITION_UPDATES> _pendingPreconditionQueue{};
    size_t _pendingPreconditionCount = 0;
    std::atomic<bool> _pendingControl{false};
    std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS> _pendingControlQueue{};
    size_t _pendingControlCount = 0;
#ifdef WITH_U8G2GL_INPUT
    std::atomic<bool> _pendingInput{false};
    std::array<u8g2gl_event_t, MAX_PENDING_INPUT_EVENTS> _pendingInputQueue{};
    size_t _pendingInputCount = 0;
#endif

#ifndef UNIT_TEST
    DisplayServiceHelper _serviceHelper{this};
#endif
};
