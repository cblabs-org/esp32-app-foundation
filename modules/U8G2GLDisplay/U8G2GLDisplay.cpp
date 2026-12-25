/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
 * Description: Standalone U8G2GL display module implementation with dirty-gated
 *              ui_handler() rendering, tear-free 1bpp tile snapshot capture,
 *              deferred EventBus dispatch, schema v3 persistence, REST API, and
 *              MCP tools.
 */

#include "U8G2GLDisplay.hpp"

#include "Application.hpp"
#include "ConfigManager.hpp"
#include "EventBus.hpp"
#include "MCPToolRegistry.hpp"
#include "interfaces/IPrecondition.hpp"
#include "platform/LogShim.h"

#include <Arduino.h>
#include <PsychicHttp.h>
#include <cstdio>
#include <cstring>
#include <vector>
#ifdef WITH_U8G2GL_INPUT
#include "ButtonModule/ButtonConfig.h"
#include "EncoderModule/EncoderConfig.h"
#include <algorithm>
#include <cstdlib>
#endif

#ifndef UNIT_TEST
#include "utils/BufferStream.h"
#include "utils/serveGzipAsset.hpp"
#include <SPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "portal_assets/carousel_js.hpp"
#include "portal_assets/display_js.hpp"
#include "portal_assets/screenshot_html.hpp"
#include "portal_assets/screenshot_js.hpp"
#endif

static constexpr const char* TAG = "U8G2GLDisplayModule";

// =============================================================================
// Lifecycle
// =============================================================================

U8G2GLDisplayModule::U8G2GLDisplayModule(const BootBranding* branding,
                                         const U8G2GLBootLogo* bootLogo,
                                         u8g2gl_tick_cb_t tickCb)
    : _branding(branding),
      _bootLogo(bootLogo),
      _appTitle((branding != nullptr) ? branding->appTitle : nullptr),
      _tickCb(tickCb),
      _bootScreen(_appTitle) {
    _screensaver.setScreen(&_screensaverScreen);
    _screensaver.setTickSource(_tickCb);
    _bootScreen.setTickSource(_tickCb);
    _otaScreen.setTickSource(_tickCb);
    _syncStatusSnapshot();
}

U8G2GLDisplayModule::~U8G2GLDisplayModule() {
    if (_eventBus != nullptr) {
#ifdef WITH_OTA
        _eventBus->unsubscribe(ApplicationEvents::OTA_PROGRESS, _onOtaProgress, this);
#endif
        _eventBus->unsubscribe(U8G2GLDisplayEvents::DISPLAY_MESSAGE, _onDisplayMessage, this);
        _eventBus->unsubscribe(ApplicationEvents::APP_CONFIGURING, _onAppConfiguring, this);
        _eventBus->unsubscribe(ApplicationEvents::APP_RUNNING, _onAppRunning, this);
        _eventBus->unsubscribe(ApplicationEvents::PRECONDITION_HEALTH, _onPreconditionHealth, this);
        _eventBus->unsubscribe(ApplicationEvents::DATA_SOURCE_HEALTH, _onDataSourceHealth, this);
#ifdef WITH_U8G2GL_INPUT
        _eventBus->unsubscribe("button.click", _onButtonClick, this);
        _eventBus->unsubscribe("button.long_press", _onButtonLongPress, this);
        _eventBus->unsubscribe("encoder.rotate", _onEncoderRotate, this);
#endif
        _eventBus = nullptr;
    }
}

uint32_t U8G2GLDisplayModule::_defaultTickCb() {
    return static_cast<uint32_t>(millis());
}

void U8G2GLDisplayModule::_copyBoundedString(char* dst, size_t dstSize, const char* src, const char* fallback) {
    if (dst == nullptr || dstSize == 0) {
        return;
    }
    const char* effective = (src != nullptr) ? src : ((fallback != nullptr) ? fallback : "");
    const size_t len = strnlen(effective, dstSize - 1);
    if (len > 0) {
        memcpy(dst, effective, len);
    }
    dst[len] = '\0';
}

uint32_t U8G2GLDisplayModule::_currentNowMs() const {
    return (_tickCb != nullptr) ? _tickCb() : static_cast<uint32_t>(millis());
}

void U8G2GLDisplayModule::_initHardwareAndUi() {
#ifndef UNIT_TEST
#if defined(PIN_DISPLAY_SCK) && defined(PIN_DISPLAY_MOSI)
    ESP_LOGI(TAG, "Bootstrap: SPI.begin(SCK=%d, MISO=%d, MOSI=%d)",
             PIN_DISPLAY_SCK, PIN_DISPLAY_MISO, PIN_DISPLAY_MOSI);
    SPI.begin(PIN_DISPLAY_SCK, PIN_DISPLAY_MISO, PIN_DISPLAY_MOSI, -1);
#else
    ESP_LOGW(TAG, "Bootstrap: No explicit SPI pins — using Arduino defaults");
    SPI.begin();
#endif
#endif

    _u8g2.begin();
    _displayWidth = _u8g2.getDisplayWidth();
    _displayHeight = _u8g2.getDisplayHeight();

    _u8g2.setDrawColor(1);
    _u8g2.setFontMode(1);
    _u8g2.setFontRefHeightAll();
    _u8g2.setFontPosTop();
    _u8g2.setContrast(0);
    _u8g2.setFlipMode(_flipScreen ? 1 : 0);

    u8g2gl_set_tick_cb(_tickCb != nullptr ? _tickCb : &_defaultTickCb);
    _screensaver.setTickSource(_tickCb);
    _screensaver.setScreen(&_screensaverScreen);
    _bootScreen.setTickSource(_tickCb);
    _otaScreen.setTickSource(_tickCb);

    if (!_uiInitialized) {
        ui_init();
        _uiInitialized = true;
    }

    if (_appTitle != nullptr) {
        ui_set_sys_app_title(_appTitle);
    }
    _screensaver.setClockFontSize(_clockFontSize);

    if (!ui_display_matches(_u8g2)) {
        char detail[128];
        snprintf(detail, sizeof(detail), "Panel mismatch: exp %ux%u got %ux%u",
                 static_cast<unsigned>(U8G2GL_TARGET_WIDTH),
                 static_cast<unsigned>(U8G2GL_TARGET_HEIGHT),
                 static_cast<unsigned>(_displayWidth),
                 static_cast<unsigned>(_displayHeight));
        ESP_LOGE(TAG, "%s", detail);
        _u8g2.setContrast(_brightness);
        _faultScreen.setFault("DISPLAY MISMATCH", detail);
        _faultScreen.render(_u8g2);
        _faultMode = true;
        _updateFrameSnapshot();
        _syncStatusSnapshot();
        return;
    }

    _faultMode = false;
    _faultScreen.clear();
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::bootstrapHardware() {
    _initHardwareAndUi();
    _bootstrapMode = true;
    _lastBootProgress = 0.0f;

    if (_faultMode) {
        return;
    }

    _bootScreen.activate(BUILD_VERSION, _appTitle);
    showModal(&_bootScreen);
    u8g2gl_set_active_screen(_bootScreen.screen());
    _nextUiDeadlineMs = ui_handler(_u8g2);
    _lastUiHandlerMs = _currentNowMs();
    _lastRenderMs = _lastUiHandlerMs;
    _hasRendered = true;
    _updateFrameSnapshot();

#ifndef UNIT_TEST
    const unsigned long kFadeDurationMs = 1000;
    const unsigned long kHoldDurationMs = 2000;
    const int kFadeSteps = 250;
    const unsigned long kStepMs = kFadeDurationMs / kFadeSteps;
    for (int i = 1; i <= kFadeSteps; ++i) {
        uint8_t level = static_cast<uint8_t>(
            (static_cast<unsigned long>(_brightness) * static_cast<unsigned long>(i)) /
            static_cast<unsigned long>(kFadeSteps));
        _u8g2.setContrast(level);
        delay(kStepMs);
    }
    _u8g2.setContrast(_brightness);
    delay(kHoldDurationMs);
#else
    _u8g2.setContrast(_brightness);
#endif
}

bool U8G2GLDisplayModule::beginEarly() {
    bootstrapHardware();
    return true;
}

void U8G2GLDisplayModule::begin(EventBus* eventBus) {
    _eventBus = eventBus;

#ifndef UNIT_TEST
    _serviceHelper.setSaveCallback([](void* ctx) {
        auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
        if (self->_configManager != nullptr) {
            self->_configManager->saveModuleConfig(self);
        }
    }, this);
#endif

    if (!_bootstrapMode) {
        _initHardwareAndUi();
        if (!_faultMode) {
            _u8g2.setContrast(_brightness);
            _bootScreen.activate(BUILD_VERSION, _appTitle);
            showModal(&_bootScreen);
            u8g2gl_set_active_screen(_bootScreen.screen());
            _nextUiDeadlineMs = ui_handler(_u8g2);
            _lastUiHandlerMs = _currentNowMs();
            _lastRenderMs = _lastUiHandlerMs;
            _hasRendered = true;
            _updateFrameSnapshot();
        }
    } else {
        _displayWidth = _u8g2.getDisplayWidth();
        _displayHeight = _u8g2.getDisplayHeight();
    }

    if (_eventBus != nullptr) {
#ifdef WITH_OTA
        _eventBus->subscribe(ApplicationEvents::OTA_PROGRESS, _onOtaProgress, this);
#endif
        _eventBus->subscribe(U8G2GLDisplayEvents::DISPLAY_MESSAGE, _onDisplayMessage, this);
        _eventBus->subscribe(ApplicationEvents::APP_CONFIGURING, _onAppConfiguring, this);
        _eventBus->subscribe(ApplicationEvents::APP_RUNNING, _onAppRunning, this);
        _eventBus->subscribe(ApplicationEvents::PRECONDITION_HEALTH, _onPreconditionHealth, this);
        _eventBus->subscribe(ApplicationEvents::DATA_SOURCE_HEALTH, _onDataSourceHealth, this);
#ifdef WITH_U8G2GL_INPUT
        _eventBus->subscribe("button.click", _onButtonClick, this);
        _eventBus->subscribe("button.long_press", _onButtonLongPress, this);
        _eventBus->subscribe("encoder.rotate", _onEncoderRotate, this);
#endif
    }

    _bootstrapMode = false;
    _lastBootProgress = 0.0f;
    resetActivity();
}

// =============================================================================
// ITickable
// =============================================================================

void U8G2GLDisplayModule::_drainPendingEvents() {
#ifdef WITH_OTA
    const bool otaComplete = _pendingOtaComplete.exchange(false);
    const bool otaUpdate = _pendingOtaUpdate.exchange(false);
    if (otaComplete) {
        bool success = false;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            success = _pendingOtaSuccess;
        }
        _otaInProgress.store(false, std::memory_order_relaxed);
        _otaScreen.setComplete(success);
        if (success) {
            if (_modal == &_otaScreen) {
                clearModal();
            }
        } else {
            showModal(&_otaScreen);
        }
        resetActivity();
    } else if (otaUpdate) {
        float prog = 0.0f;
        char statusBuf[sizeof(_pendingOtaStatus)] = {};
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            prog = _pendingOtaProgress;
            strncpy(statusBuf, _pendingOtaStatus, sizeof(statusBuf) - 1);
            statusBuf[sizeof(statusBuf) - 1] = '\0';
        }
        _otaScreen.setProgress(prog, statusBuf[0] != '\0' ? statusBuf : "Updating...");
        showModal(&_otaScreen);
        resetActivity();
    }
#endif

    if (_pendingMessage.exchange(false)) {
        char msgBuf[sizeof(_pendingMessageText)] = {};
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            strncpy(msgBuf, _pendingMessageText, sizeof(msgBuf) - 1);
            msgBuf[sizeof(msgBuf) - 1] = '\0';
        }
        _bootScreen.showMessage(msgBuf);
        showModal(&_bootScreen);
        resetActivity();
    }

    if (_pendingPreconditionHealth.exchange(false)) {
        std::vector<PreconditionHealthPayload> updates;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            std::swap(updates, _pendingPreconditionUpdates);
        }
        for (const auto& payload : updates) {
            _configuringScreen.updatePrecondition(payload);
        }
    }

    if (_pendingDataSourceHealth.exchange(false)) {
        std::vector<DataSourceHealthPayload> updates;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            std::swap(updates, _dataSourceUpdates);
        }
        for (const auto& payload : updates) {
            ESP_LOGD(TAG, "Data source health: %s state=%d",
                     payload.name ? payload.name : "?", static_cast<int>(payload.state));
        }
    }

    if (_pendingConfiguring.exchange(false)) {
        AppConfiguringPayload p;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            p = _pendingConfiguringPayload;
        }

        _carousel.suspend();
        _configuringScreen.setActionableGateName(p.preconditionName);

        char urlBuf[48] = "";
        if (p.deviceIP != nullptr && p.deviceIP[0] != '\0') {
            snprintf(urlBuf, sizeof(urlBuf), "http://%s", p.deviceIP);
        }
        _configuringScreen.setConnectionInfo(
            p.hostname != nullptr ? p.hostname : "",
            (p.deviceIP != nullptr && p.deviceIP[0] != '\0') ? urlBuf : "");

        showBase(&_configuringScreen);
        clearModal();

        if (p.severity == Severity::NeedsUser) {
            if (p.preconditionName != nullptr &&
                strcmp(p.preconditionName, PreconditionNames::WIFI_STATION) == 0) {
                _wifiWizard.configure(p.hostname, p.deviceIP != nullptr ? p.deviceIP : "192.168.4.1");
                showModal(&_wifiWizard);
            } else {
                _gateHelper.configure(
                    p.preconditionName != nullptr ? p.preconditionName : "Configuration",
                    p.helpText != nullptr ? p.helpText : "",
                    p.deviceIP != nullptr ? p.deviceIP : "");
                showModal(&_gateHelper);
            }
        }
    }

    if (_pendingAppRunning.exchange(false)) {
        clearModal();
        showBase(nullptr);
        _carousel.resume();
    }

    if (_pendingControl.exchange(false, std::memory_order_acq_rel)) {
        std::array<PendingControlCommand, MAX_PENDING_CONTROL_COMMANDS> commands{};
        size_t count = 0;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            count = (_pendingControlCount < MAX_PENDING_CONTROL_COMMANDS)
                        ? _pendingControlCount
                        : MAX_PENDING_CONTROL_COMMANDS;
            for (size_t i = 0; i < count; ++i) {
                commands[i] = _pendingControlQueue[i];
            }
            _pendingControlCount = 0;
        }
        bool needsPersist = false;
        for (size_t i = 0; i < count; ++i) {
            const auto& cmd = commands[i];
            if (cmd.action == ControlAction::Wake) {
                resetActivity();
            } else if (cmd.action == ControlAction::Sleep) {
                _screensaver.forceTimeout();
            }
            if (cmd.hasBrightness) {
                setBrightness(cmd.brightness);
            }
            if (cmd.hasScreensaverEnabled) {
                _screensaver.setEnabled(cmd.screensaverEnabled);
            }
            if (cmd.hasDimTimeout) {
                _screensaver.setDimTimeout(cmd.dimTimeout);
            }
            if (cmd.hasBlankTimeout) {
                _screensaver.setBlankTimeout(cmd.blankTimeout);
            }
            if (cmd.hasFlip) {
                setFlipScreen(cmd.flip);
            }
            if (cmd.hasClockFontSize) {
                setClockFontSize(cmd.clockFontSize);
            }
            if (cmd.hasRotationInterval) {
                setRotationInterval(cmd.rotationInterval);
            }
            if (cmd.hasShowIndex && cmd.showIndex >= 0 && cmd.showIndex < _carousel.screenCount()) {
                _carousel.show(_carousel.getScreen(cmd.showIndex), _currentNowMs());
            }
            if (cmd.persist) {
                needsPersist = true;
            }
        }
        if (needsPersist && _configManager != nullptr) {
            _configManager->saveModuleConfig(this);
        }
    }
}

void U8G2GLDisplayModule::_enqueueControlCommand(const PendingControlCommand& cmd) {
    bool dropped = false;
    {
        std::lock_guard<std::mutex> lock(_pendingEventMutex);
        if (_pendingControlCount >= MAX_PENDING_CONTROL_COMMANDS) {
            dropped = true;
        } else {
            _pendingControlQueue[_pendingControlCount++] = cmd;
        }
    }
    if (dropped) {
        ESP_LOGW(TAG, "Pending control command queue full (%u) — dropping command",
                 static_cast<unsigned>(MAX_PENDING_CONTROL_COMMANDS));
        return;
    }
    _pendingControl.store(true, std::memory_order_release);
}

void U8G2GLDisplayModule::_syncStatusSnapshot() {
    const uint8_t brightness = _brightness;
    const bool flip = _flipScreen;
    const bool screensaverEnabled = _screensaver.isEnabled();
    const bool screensaverActive = _screensaver.isActive();
    const bool dimmed = _screensaver.isDimmed();
    const bool blanked = _screensaver.isBlanked();
    const unsigned long dimTimeout = _screensaver.getDimTimeout();
    const unsigned long blankTimeout = _screensaver.getBlankTimeout();
    const unsigned long rotationInterval = _carousel.getInterval();
    const int count = _carousel.screenCount();
    const int activeIdx = _carousel.activeIndex();
    const bool carouselSuspended = _carousel.isSuspended();
    const uint8_t clockFontSize = _clockFontSize;
    const uint8_t targetFps = _targetFps;
    IU8G2GLScreen* active = visibleScreen();
    const char* activeName = (active != nullptr && active->getScreenName() != nullptr)
                                 ? active->getScreenName()
                                 : "none";

    _cachedBrightness.store(brightness, std::memory_order_relaxed);
    _cachedDimmed.store(dimmed, std::memory_order_relaxed);
    _cachedSleeping.store(blanked, std::memory_order_relaxed);

    std::lock_guard<std::mutex> lock(_statusMutex);
    _statusSnapshot.flip = flip;
    _statusSnapshot.screensaverEnabled = screensaverEnabled;
    _statusSnapshot.dimmed = dimmed;
    _statusSnapshot.blanked = blanked;
    _statusSnapshot.dimTimeout = dimTimeout;
    _statusSnapshot.blankTimeout = blankTimeout;
    _statusSnapshot.rotationInterval = rotationInterval;
    _statusSnapshot.boardCount = count;
    _statusSnapshot.carouselSuspended = carouselSuspended;
    _statusSnapshot.clockFontSize = clockFontSize;
    _statusSnapshot.targetFps = targetFps;
    _copyBoundedString(_statusSnapshot.activeBoard, sizeof(_statusSnapshot.activeBoard), activeName, "none");

    size_t outIdx = 0;
    for (int i = 0; i < count && outIdx < MAX_SNAPSHOT_BOARDS; ++i) {
        IU8G2GLScreen* scr = _carousel.getScreen(i);
        if (scr == nullptr) {
            continue;
        }
        BoardSnapshot& entry = _boardSnapshots[outIdx++];
        entry.index = i;
        _copyBoundedString(entry.name, sizeof(entry.name), scr->getScreenName(), "");
        entry.isActive = (i == activeIdx && _modal == nullptr && _baseScreen == nullptr && !screensaverActive);
        entry.isExpired = scr->isExpired();
    }
    _boardSnapshotCount = outIdx;
}

void U8G2GLDisplayModule::tick(uint32_t now) {
    _drainPendingEvents();
#ifdef WITH_U8G2GL_INPUT
    _drainPendingInput();
#endif
    _syncStatusSnapshot();

    if (_faultMode) {
        return;
    }

    const bool wasBlanked = _screensaver.isBlanked();
    _screensaver.tick(now, _u8g2, _brightness, _displayWidth, _displayHeight);
    const bool isBlanked = _screensaver.isBlanked();

    if (wasBlanked != isBlanked && _eventBus != nullptr) {
        _eventBus->publish(isBlanked ? U8G2GLDisplayEvents::DISPLAY_SLEEP
                                     : U8G2GLDisplayEvents::DISPLAY_WAKE);
    }

    if (isBlanked) {
        _syncStatusSnapshot();
        return;
    }

    if (_modal != nullptr && _modal->isExpired()) {
        clearModal();
    }

    _carousel.tick(now);
    _syncStatusSnapshot();

    IU8G2GLScreen* visible = visibleScreen();
    if (visible == nullptr) {
        return;
    }

    visible->tick(now);

    u8g2gl_screen* target = visible->screen();
    if (target != nullptr && target != u8g2gl_get_active_screen()) {
        u8g2gl_set_active_screen(target);
        _publishBoardChanged(visible);
    }

    const bool intervalElapsed = !_hasRendered || ((now - _lastRenderMs) >= _targetFrameIntervalMs);
    if (!intervalElapsed) {
        return;
    }

    u8g2gl_screen* active = u8g2gl_get_active_screen();
    const bool isDirty = (active != nullptr && active->dirty);
    const bool deadlineDue = (_nextUiDeadlineMs == 0) ||
                             (_nextUiDeadlineMs != U8G2GL_IDLE &&
                              (now - _lastUiHandlerMs) >= _nextUiDeadlineMs);

    if (!_hasRendered || isDirty || deadlineDue) {
        _nextUiDeadlineMs = ui_handler(_u8g2);
        _lastUiHandlerMs = now;
        _lastRenderMs = now;
        _hasRendered = true;
        const bool snapshotChanged = _updateFrameSnapshot();
#ifndef UNIT_TEST
        if (isDirty || snapshotChanged) {
            vTaskDelay(1);
        }
#else
        (void)snapshotChanged;
#endif
    }
}

// =============================================================================
// Layer Management
// =============================================================================

void U8G2GLDisplayModule::showBase(IU8G2GLScreen* screen) {
    if (_baseScreen != nullptr && _baseScreen != screen) {
        _baseScreen->onDeactivate();
    }
    _baseScreen = screen;
    if (screen != nullptr) {
        screen->onActivate();
    }
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::showModal(IU8G2GLScreen* screen) {
    if (_modal != nullptr && _modal != screen) {
        _modal->onDeactivate();
    }
    _modal = screen;
    if (screen != nullptr) {
        screen->onActivate();
    }
    _screensaver.resetActivity();
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::clearModal() {
    if (_modal != nullptr) {
        _modal->onDeactivate();
        _modal = nullptr;
        if (!_screensaver.isActive()) {
            _u8g2.setContrast(_brightness);
        }
    }
    _syncStatusSnapshot();
}

IU8G2GLScreen* U8G2GLDisplayModule::visibleScreen() const {
    if (_modal != nullptr) {
        return _modal;
    }
    if (_baseScreen != nullptr) {
        return _baseScreen;
    }
    if (_screensaver.isActive()) {
        return const_cast<ScreensaverScreenController*>(&_screensaverScreen);
    }
    return _carousel.currentScreen();
}

void U8G2GLDisplayModule::_publishBoardChanged(IU8G2GLScreen* visible) {
    if (_eventBus == nullptr) {
        return;
    }
    int idx = -1;
    if (visible != nullptr) {
        for (int i = 0; i < _carousel.screenCount(); ++i) {
            if (_carousel.getScreen(i) == visible) {
                idx = i;
                break;
            }
        }
    }
    _boardChangedPayload.boardName = (visible != nullptr) ? visible->getScreenName() : "none";
    _boardChangedPayload.boardIndex = idx;
    _eventBus->publish(U8G2GLDisplayEvents::DISPLAY_BOARD_CHANGED, &_boardChangedPayload);
}

bool U8G2GLDisplayModule::_updateFrameSnapshot() {
    const uint8_t* buf = _u8g2.getBufferPtr();
    if (buf == nullptr) {
        return false;
    }
    const size_t tileW = static_cast<size_t>(_u8g2.getBufferTileWidth());
    const size_t tileH = static_cast<size_t>(_u8g2.getBufferTileHeight());
    const size_t snapBytes = tileW * tileH * 8U;
    if (snapBytes == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
    if (_frameSnapshot.size() == snapBytes &&
        memcmp(_frameSnapshot.data(), buf, snapBytes) == 0) {
        return false;
    }
    _frameSnapshot.assign(buf, buf + snapBytes);
    return true;
}

// =============================================================================
// IDisplayModule / IBootReporter
// =============================================================================

uint16_t U8G2GLDisplayModule::getDisplayWidth() const {
    return _displayWidth;
}

uint16_t U8G2GLDisplayModule::getDisplayHeight() const {
    return _displayHeight;
}

void U8G2GLDisplayModule::setBrightness(uint8_t brightness) {
    _brightness = brightness;
    _u8g2.setContrast(_brightness);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::resetActivity() {
    _screensaver.resetActivity();
    _syncStatusSnapshot();
}

bool U8G2GLDisplayModule::isDimmed() const {
    return _cachedDimmed.load(std::memory_order_relaxed);
}

bool U8G2GLDisplayModule::isSleeping() const {
    return _cachedSleeping.load(std::memory_order_relaxed);
}

bool U8G2GLDisplayModule::capturePNG(Print& sink) {
#ifndef UNIT_TEST
    std::vector<uint8_t> localCopy;
    uint16_t w = 0;
    uint16_t h = 0;
    {
        std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
        if (_frameSnapshot.empty()) {
            return false;
        }
        localCopy = _frameSnapshot;
        w = _displayWidth;
        h = _displayHeight;
    }
    return PngWriter::writeGrayscale1bppFromTiles(sink, w, h, localCopy.data());
#else
    (void)sink;
    return false;
#endif
}

bool U8G2GLDisplayModule::captureStoredPNG(Print& sink) {
    // Intentionally unsupported: DeepStackExecutor OOM fallback runs on the
    // 8 KiB BOARD_HTTP_STACK_SIZE httpd stack, where a 2 KiB snapshot copy
    // plus PNG encode risks stack/heap exhaustion under low-heap conditions.
    (void)sink;
    return false;
}

size_t U8G2GLDisplayModule::getFrameSnapshotSize() const {
    std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
    return _frameSnapshot.size();
}

size_t U8G2GLDisplayModule::copyFrameSnapshot(uint8_t* out, size_t maxBytes) const {
    std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
    if (out == nullptr || _frameSnapshot.empty()) {
        return 0;
    }
    const size_t toCopy = (maxBytes < _frameSnapshot.size()) ? maxBytes : _frameSnapshot.size();
    memcpy(out, _frameSnapshot.data(), toCopy);
    return toCopy;
}

void U8G2GLDisplayModule::showSystemState(const SystemDisplayParams& params) {
    if (params.state != nullptr && strcmp(params.state, DisplayState::Normal) == 0) {
        clearModal();
        if (_baseScreen == &_configuringScreen) {
            showBase(nullptr);
        }
    } else if (params.state != nullptr && strcmp(params.state, DisplayState::Error) == 0) {
        _errorScreen.showError(
            params.title != nullptr ? params.title : "ERROR",
            params.message != nullptr ? params.message : "",
            "",
            true);
        showModal(&_errorScreen);
    } else if (params.state != nullptr && strcmp(params.state, DisplayState::Configuring) == 0) {
        if (params.title != nullptr) {
            _configuringScreen.setActionableGateName(params.title);
        }
        if (params.message != nullptr) {
            _configuringScreen.setConnectionInfo("", params.message);
        }
        showBase(&_configuringScreen);
    } else {
        _errorScreen.showError(
            params.title != nullptr ? params.title : "System",
            params.message != nullptr ? params.message : "",
            "",
            false);
        showModal(&_errorScreen);
    }

    resetActivity();
}

void U8G2GLDisplayModule::reportStatus(const char* message, float progress) {
    if (_faultMode) {
        return;
    }

    if (visibleScreen() != &_bootScreen) {
        showModal(&_bootScreen);
    }

    if (_bootstrapMode) {
        u8g2gl_set_active_screen(_bootScreen.screen());
#ifndef UNIT_TEST
        const float delta = progress - _lastBootProgress;
        if (progress >= 0.0f && delta > 0.005f) {
            const int kSteps = 10;
            const uint32_t kStepDelayMs = 12;
            for (int i = 1; i <= kSteps; ++i) {
                const float p = _lastBootProgress + (delta * static_cast<float>(i) / static_cast<float>(kSteps));
                _bootScreen.setStatus(message, p);
                ui_handler(_u8g2);
                delay(kStepDelayMs);
            }
            _lastBootProgress = progress;
        } else {
            _bootScreen.setStatus(message, progress);
            ui_handler(_u8g2);
            if (progress >= 0.0f) {
                _lastBootProgress = progress;
            }
        }
#else
        _bootScreen.setStatus(message, progress);
        ui_handler(_u8g2);
        if (progress >= 0.0f) {
            _lastBootProgress = progress;
        }
#endif
        _updateFrameSnapshot();
    } else {
        _bootScreen.setStatus(message, progress);
    }

    resetActivity();
}

void U8G2GLDisplayModule::reportError(const char* errorMessage) {
    _errorScreen.showError("ERROR", errorMessage, "", true);
    showModal(&_errorScreen);

    if (_bootstrapMode && !_faultMode) {
        u8g2gl_set_active_screen(_errorScreen.screen());
        ui_handler(_u8g2);
        _updateFrameSnapshot();
    }

    resetActivity();
}

void U8G2GLDisplayModule::clearStatus() {
    _bootScreen.setComplete();
    if (_modal == &_bootScreen || visibleScreen() == &_bootScreen) {
        clearModal();
    }

    if (_bootstrapMode && !_faultMode) {
        IU8G2GLScreen* visible = visibleScreen();
        if (visible != nullptr && visible->screen() != nullptr) {
            u8g2gl_set_active_screen(visible->screen());
            ui_handler(_u8g2);
            _updateFrameSnapshot();
        }
    }
}

void U8G2GLDisplayModule::setAppTitle(const char* title) {
    _appTitle = title;
    _bootScreen.setAppTitle(title);
    if (_uiInitialized && title != nullptr) {
        ui_set_sys_app_title(title);
    }
}

// =============================================================================
// IConfigurable (namespace: "display", schema v3)
// =============================================================================

void U8G2GLDisplayModule::applyConfig(const JsonObject& section) {
    int brightness = section["brightness"] | 255;
    if (brightness < 0) {
        brightness = 0;
    } else if (brightness > 255) {
        brightness = 255;
    }
    _brightness = static_cast<uint8_t>(brightness);
    _flipScreen = section["flip"] | false;

    const bool screensaverEnabled = section["screensaverEnabled"] | true;
    _screensaver.setEnabled(screensaverEnabled);

    if (!section["dimTimeout"].isNull() || !section["blankTimeout"].isNull()) {
        const unsigned long dimTimeoutMs = section["dimTimeout"] | 150000UL;
        const unsigned long blankTimeoutMs = section["blankTimeout"] | 300000UL;
        _screensaver.setDimTimeout(dimTimeoutMs);
        _screensaver.setBlankTimeout(blankTimeoutMs);
    } else if (!section["sleepTimeout"].isNull()) {
        const unsigned long sleepTimeoutMs = section["sleepTimeout"] | 300000UL;
        _screensaver.setDimTimeout(sleepTimeoutMs / 2UL);
        _screensaver.setBlankTimeout(sleepTimeoutMs);
    } else {
        _screensaver.setDimTimeout(150000UL);
        _screensaver.setBlankTimeout(300000UL);
    }

    const unsigned long rotationInterval = section["rotationInterval"] | 8000UL;
    _carousel.setInterval(rotationInterval);

    int fps = section["targetFps"] | 30;
    if (fps == 0) {
        fps = 30;
    } else if (fps < 1) {
        fps = 1;
    } else if (fps > 60) {
        fps = 60;
    }
    setTargetFps(static_cast<uint8_t>(fps));

    const int clockSize = section["clockFontSize"] | 2;
    setClockFontSize(static_cast<uint8_t>(clockSize < 1 ? 1 : (clockSize > 3 ? 3 : clockSize)));

    _u8g2.setContrast(_brightness);
    _u8g2.setFlipMode(_flipScreen ? 1 : 0);
    _syncStatusSnapshot();

    ESP_LOGI(TAG, "Config applied (brightness=%u, flip=%u, screensaver=%u, dim=%lu, blank=%lu, fps=%u)",
             static_cast<unsigned>(_brightness),
             static_cast<unsigned>(_flipScreen ? 1 : 0),
             static_cast<unsigned>(screensaverEnabled ? 1 : 0),
             _screensaver.getDimTimeout(),
             _screensaver.getBlankTimeout(),
             static_cast<unsigned>(_targetFps));
}

void U8G2GLDisplayModule::serializeConfig(JsonObject& section) const {
    section["brightness"] = _brightness;
    section["flip"] = _flipScreen;
    section["screensaverEnabled"] = _screensaver.isEnabled();
    section["dimTimeout"] = _screensaver.getDimTimeout();
    section["blankTimeout"] = _screensaver.getBlankTimeout();
    section["rotationInterval"] = _carousel.getInterval();
    section["targetFps"] = _targetFps;
    section["clockFontSize"] = _clockFontSize;
}

void U8G2GLDisplayModule::resetConfig() {
    _brightness = 255;
    _flipScreen = false;
    _screensaver.setEnabled(true);
    _screensaver.setDimTimeout(150000UL);
    _screensaver.setBlankTimeout(300000UL);
    _carousel.setInterval(8000UL);
    setTargetFps(30);
    setClockFontSize(2);

    _u8g2.setContrast(_brightness);
    _u8g2.setFlipMode(_flipScreen ? 1 : 0);
    _syncStatusSnapshot();
}

// =============================================================================
// Runtime Configuration Setters
// =============================================================================

void U8G2GLDisplayModule::setFlipScreen(bool flip) {
    _flipScreen = flip;
    _u8g2.setFlipMode(_flipScreen ? 1 : 0);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setSleepTimeout(unsigned long timeoutMs) {
    _screensaver.setBlankTimeout(timeoutMs);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setRotationInterval(unsigned long intervalMs) {
    _carousel.setInterval(intervalMs);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setTargetFps(uint8_t fps) {
    if (fps == 0) {
        fps = 30;
    } else if (fps > 60) {
        fps = 60;
    }
    _targetFps = fps;
    _targetFrameIntervalMs = 1000UL / static_cast<unsigned long>(_targetFps);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setClockFontSize(uint8_t size) {
    if (size < 1) {
        size = 1;
    } else if (size > 3) {
        size = 3;
    }
    _clockFontSize = size;
    _screensaver.setClockFontSize(_clockFontSize);
    _syncStatusSnapshot();
}

uint8_t U8G2GLDisplayModule::getClockFontSize() const {
    return _clockFontSize;
}

void U8G2GLDisplayModule::setTickCallback(u8g2gl_tick_cb_t cb) {
    _tickCb = cb;
    _screensaver.setTickSource(_tickCb);
    _bootScreen.setTickSource(_tickCb);
    _otaScreen.setTickSource(_tickCb);
    if (_uiInitialized) {
        u8g2gl_set_tick_cb(_tickCb != nullptr ? _tickCb : &_defaultTickCb);
    }
}

// =============================================================================
// IWebContributor
// =============================================================================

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
    _serviceHelper.registerBrightnessRoute(server);
    _serviceHelper.registerScreenshotRoute(server);
#endif

    server.on("/api/display/status", HTTP_GET, [this](PsychicRequest* /*request*/, PsychicResponse* response) {
        DisplayStatusSnapshot snap;
        {
            std::lock_guard<std::mutex> lock(_statusMutex);
            snap = _statusSnapshot;
        }

        JsonDocument doc;
#ifndef UNIT_TEST
        _serviceHelper.populateCommonStatus(doc);
#endif
        doc["flip"] = snap.flip;
        doc["screensaverEnabled"] = snap.screensaverEnabled;
        doc["dimTimeout"] = snap.dimTimeout;
        doc["blankTimeout"] = snap.blankTimeout;
        doc["rotationInterval"] = snap.rotationInterval;
        doc["boardCount"] = snap.boardCount;
        doc["clockFontSize"] = snap.clockFontSize;
        doc["targetFps"] = snap.targetFps;
        doc["activeBoard"] = static_cast<const char*>(snap.activeBoard);

        String output;
        serializeJson(doc, output);
        response->send(200, "application/json", output.c_str());
        return ESP_OK;
    });

    server.on("/api/display/flip", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        const char* body = request->bodyCStr();
        if (!body || strlen(body) == 0) {
            response->send(400, "application/json", "{\"error\":\"body_required\"}");
            return ESP_FAIL;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body);
        if (err || !doc["value"].is<bool>()) {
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
        const char* body = request->bodyCStr();
        if (!body || strlen(body) == 0) {
            response->send(400, "application/json", "{\"error\":\"body_required\"}");
            return ESP_FAIL;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body);
        if (err) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        bool hasCommand = false;
        if (doc["action"].is<const char*>()) {
            const char* action = doc["action"];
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
        if (doc["dimTimeout"].is<unsigned long>()) {
            cmd.hasDimTimeout = true;
            cmd.dimTimeout = doc["dimTimeout"].as<unsigned long>();
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["blankTimeout"].is<unsigned long>()) {
            cmd.hasBlankTimeout = true;
            cmd.blankTimeout = doc["blankTimeout"].as<unsigned long>();
            cmd.persist = true;
            hasCommand = true;
        }
        if (doc["timeout"].is<unsigned long>()) {
            const unsigned long timeout = doc["timeout"].as<unsigned long>();
            cmd.hasDimTimeout = true;
            cmd.dimTimeout = timeout / 2UL;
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
        const char* body = request->bodyCStr();
        if (!body || strlen(body) == 0) {
            response->send(400, "application/json", "{\"error\":\"body_required\"}");
            return ESP_FAIL;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body);
        if (err || !doc["value"].is<unsigned long>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'value'\"}");
            return ESP_FAIL;
        }

        PendingControlCommand cmd;
        cmd.hasRotationInterval = true;
        cmd.rotationInterval = doc["value"].as<unsigned long>();
        cmd.persist = true;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/clockFontSize", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        const char* body = request->bodyCStr();
        if (!body || strlen(body) == 0) {
            response->send(400, "application/json", "{\"error\":\"body_required\"}");
            return ESP_FAIL;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body);
        if (err || !doc["value"].is<int>()) {
            response->send(400, "application/json", "{\"error\":\"Invalid JSON or missing 'value'\"}");
            return ESP_FAIL;
        }

        const int value = doc["value"] | 2;
        PendingControlCommand cmd;
        cmd.hasClockFontSize = true;
        cmd.clockFontSize = static_cast<uint8_t>(value < 1 ? 1 : (value > 3 ? 3 : value));
        cmd.persist = true;
        _enqueueControlCommand(cmd);

        response->send(200, "application/json", "{\"status\":\"ok\"}");
        return ESP_OK;
    });

    server.on("/api/display/show", HTTP_POST, [this](PsychicRequest* request, PsychicResponse* response) {
        const char* body = request->bodyCStr();
        if (!body || strlen(body) == 0) {
            response->send(400, "application/json", "{\"error\":\"body_required\"}");
            return ESP_FAIL;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body);
        if (err || !doc["index"].is<int>()) {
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

// =============================================================================
// IMCPContributor
// =============================================================================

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

#ifndef UNIT_TEST
            self->_serviceHelper.populateCommonMCPStatus(result);
#endif
            result["flip"] = snap.flip;
            result["clockFontSize"] = snap.clockFontSize;
            result["targetFps"] = snap.targetFps;
            result["activeBoard"] = static_cast<const char*>(snap.activeBoard);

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

            JsonObject car = result["carousel"].to<JsonObject>();
            car["boardCount"] = snap.boardCount;
            car["rotationInterval"] = snap.rotationInterval;
            car["suspended"] = snap.carouselSuspended;
        },
        this,
        /* mutatesState = */ false
    );

    static constexpr char kDisplayControlSchema[] =
        R"json({"type":"object","properties":{"action":{"type":"string","description":"Immediate action: 'wake' to reset inactivity, 'sleep' to force screensaver","enum":["wake","sleep"]},"brightness":{"type":"integer","description":"Display brightness level (0-255)","minimum":0,"maximum":255},"screensaverEnabled":{"type":"boolean","description":"Enable or disable the screensaver"},"dimTimeout":{"type":"integer","description":"Milliseconds of inactivity before dimming"},"blankTimeout":{"type":"integer","description":"Milliseconds of inactivity before blanking"},"flip":{"type":"boolean","description":"Flip display 180 degrees"},"clockFontSize":{"type":"integer","description":"Screensaver clock size (1=small, 2=medium, 3=large)","minimum":1,"maximum":3},"rotationInterval":{"type":"integer","description":"Carousel rotation interval in milliseconds"}}})json";

    registry.addTool(
        "display_control",
        "Control display settings: wake/sleep, brightness, screensaver, timeouts, flip, clockFontSize, and rotationInterval",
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
                int val = params["brightness"].as<int>();
                if (val < 0) {
                    val = 0;
                } else if (val > 255) {
                    val = 255;
                }
                cmd.hasBrightness = true;
                cmd.brightness = static_cast<uint8_t>(val);
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["screensaverEnabled"].is<bool>()) {
                cmd.hasScreensaverEnabled = true;
                cmd.screensaverEnabled = params["screensaverEnabled"].as<bool>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["dimTimeout"].is<unsigned long>()) {
                cmd.hasDimTimeout = true;
                cmd.dimTimeout = params["dimTimeout"].as<unsigned long>();
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["blankTimeout"].is<unsigned long>()) {
                cmd.hasBlankTimeout = true;
                cmd.blankTimeout = params["blankTimeout"].as<unsigned long>();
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
                int val = params["clockFontSize"].as<int>();
                cmd.hasClockFontSize = true;
                cmd.clockFontSize = static_cast<uint8_t>(val < 1 ? 1 : (val > 3 ? 3 : val));
                cmd.persist = true;
                hasCommand = true;
            }

            if (params["rotationInterval"].is<unsigned long>()) {
                cmd.hasRotationInterval = true;
                cmd.rotationInterval = params["rotationInterval"].as<unsigned long>();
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

// =============================================================================
// Static EventBus Callbacks (deferred to main loop)
// =============================================================================

#ifdef WITH_OTA
void U8G2GLDisplayModule::_onOtaProgress(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* ota = static_cast<const ApplicationEvents::OtaProgressPayload*>(payload);
    if (ota->complete) {
        {
            std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
            self->_pendingOtaSuccess = ota->success;
            if (ota->status != nullptr) {
                strncpy(self->_pendingOtaStatus, ota->status, sizeof(self->_pendingOtaStatus) - 1);
                self->_pendingOtaStatus[sizeof(self->_pendingOtaStatus) - 1] = '\0';
            } else {
                self->_pendingOtaStatus[0] = '\0';
            }
        }
        self->_pendingOtaComplete.store(true);
    } else {
        self->_otaInProgress.store(true, std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
            self->_pendingOtaProgress = ota->progress;
            if (ota->status != nullptr) {
                strncpy(self->_pendingOtaStatus, ota->status, sizeof(self->_pendingOtaStatus) - 1);
                self->_pendingOtaStatus[sizeof(self->_pendingOtaStatus) - 1] = '\0';
            } else {
                self->_pendingOtaStatus[0] = '\0';
            }
        }
        self->_pendingOtaUpdate.store(true);
    }
}
#endif

void U8G2GLDisplayModule::_onDisplayMessage(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* msg = static_cast<const DisplayMessagePayload*>(payload);
    if (msg->message == nullptr) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        strncpy(self->_pendingMessageText, msg->message, sizeof(self->_pendingMessageText) - 1);
        self->_pendingMessageText[sizeof(self->_pendingMessageText) - 1] = '\0';
    }
    self->_pendingMessage.store(true);
}

void U8G2GLDisplayModule::_onAppConfiguring(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* p = static_cast<const AppConfiguringPayload*>(payload);
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        self->_pendingConfiguringPayload = *p;
    }
    self->_pendingConfiguring.store(true);
}

void U8G2GLDisplayModule::_onAppRunning(const char* /*topic*/, const void* /*payload*/, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr) {
        return;
    }
    self->_pendingAppRunning.store(true);
}

void U8G2GLDisplayModule::_onPreconditionHealth(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* p = static_cast<const PreconditionHealthPayload*>(payload);
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        self->_pendingPreconditionUpdates.push_back(*p);
    }
    self->_pendingPreconditionHealth.store(true);
}

void U8G2GLDisplayModule::_onDataSourceHealth(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* p = static_cast<const DataSourceHealthPayload*>(payload);
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        self->_dataSourceUpdates.push_back(*p);
    }
    self->_pendingDataSourceHealth.store(true);
}

#ifdef WITH_U8G2GL_INPUT
// =============================================================================
// Opt-in Deferred Input Dispatch (WITH_U8G2GL_INPUT)
// =============================================================================

u8g2gl_event_t U8G2GLDisplayModule::mapButtonInputEvent(const char* topic, const char* buttonId) {
    if (topic == nullptr) {
        return U8G2GL_EVENT_NONE;
    }

    if (strcmp(topic, "button.click") == 0) {
        if (buttonId != nullptr) {
            if (strcmp(buttonId, "next") == 0 ||
                strcmp(buttonId, "down") == 0 ||
                strcmp(buttonId, "right") == 0) {
                return U8G2GL_EVENT_BUTTON_NEXT;
            }
            if (strcmp(buttonId, "prev") == 0 ||
                strcmp(buttonId, "previous") == 0 ||
                strcmp(buttonId, "up") == 0 ||
                strcmp(buttonId, "left") == 0) {
                return U8G2GL_EVENT_BUTTON_PREV;
            }
            if (strcmp(buttonId, "encoder") == 0 ||
                strcmp(buttonId, "enc") == 0) {
                return U8G2GL_EVENT_ENCODER_CLICK;
            }
        }
        return U8G2GL_EVENT_BUTTON_PRESS;
    }

    if (strcmp(topic, "button.long_press") == 0) {
        if (buttonId != nullptr &&
            (strcmp(buttonId, "encoder") == 0 ||
             strcmp(buttonId, "enc") == 0)) {
            return U8G2GL_EVENT_ENCODER_LONG_CLICK;
        }
        return U8G2GL_EVENT_BUTTON_LONG_PRESS;
    }

    return U8G2GL_EVENT_NONE;
}

u8g2gl_event_t U8G2GLDisplayModule::mapEncoderInputEvent(int32_t delta) {
    if (delta > 0) {
        return U8G2GL_EVENT_ENCODER_CW;
    }
    if (delta < 0) {
        return U8G2GL_EVENT_ENCODER_CCW;
    }
    return U8G2GL_EVENT_NONE;
}

void U8G2GLDisplayModule::_enqueueInputEvent(u8g2gl_event_t event) {
    if (event == U8G2GL_EVENT_NONE) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(_pendingEventMutex);
        if (_pendingInputCount >= MAX_PENDING_INPUT_EVENTS) {
            return;
        }
        _pendingInputQueue[_pendingInputCount++] = event;
    }
    _pendingInput.store(true, std::memory_order_release);
}

void U8G2GLDisplayModule::_drainPendingInput() {
    if (!_pendingInput.exchange(false, std::memory_order_acq_rel)) {
        return;
    }

    std::array<u8g2gl_event_t, MAX_PENDING_INPUT_EVENTS> localQueue{};
    size_t count = 0;
    {
        std::lock_guard<std::mutex> lock(_pendingEventMutex);
        count = std::min(_pendingInputCount, MAX_PENDING_INPUT_EVENTS);
        for (size_t i = 0; i < count; ++i) {
            localQueue[i] = _pendingInputQueue[i];
        }
        _pendingInputCount = 0;
    }

    if (_faultMode || count == 0) {
        return;
    }

    for (size_t i = 0; i < count; ++i) {
        const bool wasScreensaverActive = _screensaver.isActive();
        resetActivity();
        if (wasScreensaverActive) {
            continue;
        }
        // Call u8g2gl_dispatch() directly rather than generated ui_dispatch():
        // ui_dispatch() is only emitted when a UI project XML defines a focus
        // ring or <event_cb>, and its generated body is a 1-line wrapper around
        // u8g2gl_dispatch(). Calling it directly works identically for both
        // focus-less framework UIs and focus-enabled consumer UIs. When
        // WITH_U8G2GL_INPUT is undefined, zero fields, includes, EventBus
        // subscriptions, or u8g2gl_dispatch() calls are compiled.
        u8g2gl_dispatch(localQueue[i]);
    }
}

void U8G2GLDisplayModule::_onButtonClick(const char* topic, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }
    const auto* evt = static_cast<const ButtonEvent*>(payload);
    self->_enqueueInputEvent(mapButtonInputEvent(topic, evt->id));
}

void U8G2GLDisplayModule::_onButtonLongPress(const char* topic, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }
    const auto* evt = static_cast<const ButtonEvent*>(payload);
    self->_enqueueInputEvent(mapButtonInputEvent(topic, evt->id));
}

void U8G2GLDisplayModule::_onEncoderRotate(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }
    const auto* evt = static_cast<const EncoderEvent*>(payload);
    const u8g2gl_event_t event = mapEncoderInputEvent(evt->delta);
    if (event == U8G2GL_EVENT_NONE) {
        return;
    }
    const int64_t steps = std::min<int64_t>(
        std::abs(static_cast<int64_t>(evt->delta)),
        static_cast<int64_t>(MAX_ENCODER_STEPS_PER_EVENT));
    bool enqueued = false;
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        for (int64_t i = 0; i < steps && self->_pendingInputCount < MAX_PENDING_INPUT_EVENTS; ++i) {
            self->_pendingInputQueue[self->_pendingInputCount++] = event;
            enqueued = true;
        }
    }
    if (enqueued) {
        self->_pendingInput.store(true, std::memory_order_release);
    }
}
#endif
