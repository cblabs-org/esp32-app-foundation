/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/U8G2GLDisplay/U8G2GLDisplay.cpp
 * Description: Standalone U8G2GL display module core lifecycle, tick-driven
 *              rendering, tear-free 1bpp tile snapshot capture, deferred
 *              EventBus dispatch, and schema v3 configuration persistence.
 */

// Generated UI header first (via U8G2GLDisplay.hpp) so u8g2gl_generated_config.h precedes defaults.
#include "U8G2GLDisplay.hpp"

#include "widgets/xbm/u8g2gl_xbm.h"
#include "Application.hpp"
#include "ConfigManager.hpp"
#include "EventBus.hpp"
#include "interfaces/IPrecondition.hpp"
#include "platform/LogShim.h"

#include <Arduino.h>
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
#include <SPI.h>
#endif

static constexpr const char* TAG = "U8G2GLDisplayModule";

// =============================================================================
// Static Helpers
// =============================================================================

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

uint8_t U8G2GLDisplayModule::_clampBrightness(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return static_cast<uint8_t>(value);
}

uint8_t U8G2GLDisplayModule::_clampClockFontSize(int value) {
    if (value < 1) {
        return 1;
    }
    if (value > 3) {
        return 3;
    }
    return static_cast<uint8_t>(value);
}

uint8_t U8G2GLDisplayModule::_clampTargetFps(int value) {
    if (value == 0) {
        return 30;
    }
    if (value < 1) {
        return 1;
    }
    if (value > 60) {
        return 60;
    }
    return static_cast<uint8_t>(value);
}

const char* U8G2GLDisplayModule::_policyToString(U8G2GLScreensaverPolicy policy) {
    return (policy == U8G2GLScreensaverPolicy::DimOnly) ? "DimOnly" : "FullSleep";
}

bool U8G2GLDisplayModule::_parsePolicy(const char* str, U8G2GLScreensaverPolicy& out) {
    if (str == nullptr) {
        return false;
    }
    if (strcmp(str, "DimOnly") == 0) {
        out = U8G2GLScreensaverPolicy::DimOnly;
        return true;
    }
    if (strcmp(str, "FullSleep") == 0) {
        out = U8G2GLScreensaverPolicy::FullSleep;
        return true;
    }
    return false;
}

uint32_t U8G2GLDisplayModule::_currentNowMs() const {
    return (_tickCb != nullptr) ? _tickCb() : static_cast<uint32_t>(millis());
}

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
#ifdef WITH_U8G2GL_INPUT
        _eventBus->unsubscribe("button.click", _onButtonClick, this);
        _eventBus->unsubscribe("button.long_press", _onButtonLongPress, this);
        _eventBus->unsubscribe("encoder.rotate", _onEncoderRotate, this);
#endif
        _eventBus = nullptr;
    }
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

    if (_bootLogo != nullptr && _bootLogo->bits != nullptr) {
        ui_sys_boot_boot_logo.set_src(_bootLogo->bits);
        if (_bootLogo->width > 0 && _bootLogo->height > 0) {
            const int16_t logoX = (static_cast<int32_t>(_displayWidth) > static_cast<int32_t>(_bootLogo->width))
                ? static_cast<int16_t>((static_cast<int32_t>(_displayWidth) - static_cast<int32_t>(_bootLogo->width)) / 2)
                : 0;
            ui_sys_boot_boot_logo.set_coords(
                logoX,
                18,
                static_cast<int16_t>(_bootLogo->width),
                static_cast<int16_t>(_bootLogo->height));
        }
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
    const uint32_t kFadeDurationMs = 1000U;
    const uint32_t kHoldDurationMs = 2000U;
    const int kFadeSteps = 250;
    const uint32_t kStepMs = kFadeDurationMs / static_cast<uint32_t>(kFadeSteps);
    for (int i = 1; i <= kFadeSteps; ++i) {
        const uint8_t level = static_cast<uint8_t>(
            (static_cast<uint32_t>(_brightness) * static_cast<uint32_t>(i)) /
            static_cast<uint32_t>(kFadeSteps));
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

void U8G2GLDisplayModule::_drainPendingEvents(uint32_t now) {
#ifdef WITH_OTA
    const bool otaComplete = _pendingOtaComplete.exchange(false, std::memory_order_acq_rel);
    const bool otaUpdate = _pendingOtaUpdate.exchange(false, std::memory_order_acq_rel);
    if (otaComplete) {
        bool success = false;
        char statusBuf[sizeof(_pendingOtaStatus)] = {};
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            success = _pendingOtaSuccess;
            _copyBoundedString(statusBuf, sizeof(statusBuf), _pendingOtaStatus);
        }
        _otaInProgress.store(false, std::memory_order_relaxed);
        _otaScreen.setComplete(success, statusBuf);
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
            _copyBoundedString(statusBuf, sizeof(statusBuf), _pendingOtaStatus);
        }
        _otaScreen.setProgress(prog, statusBuf[0] != '\0' ? statusBuf : "Updating...");
        showModal(&_otaScreen);
        resetActivity();
    }
#endif

    if (_pendingMessage.exchange(false, std::memory_order_acq_rel)) {
        char msgBuf[sizeof(_pendingMessageText)] = {};
        uint32_t durationMs = 0U;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            _copyBoundedString(msgBuf, sizeof(msgBuf), _pendingMessageText);
            durationMs = _pendingMessageDurationMs;
        }
        _bootScreen.showMessage(msgBuf, durationMs, now);
        showModal(&_bootScreen);
        resetActivity();
    }

    if (_pendingPreconditionHealth.exchange(false, std::memory_order_acq_rel)) {
        std::array<PendingPreconditionSnapshot, MAX_PENDING_PRECONDITION_UPDATES> updates{};
        size_t count = 0;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            count = (_pendingPreconditionCount < MAX_PENDING_PRECONDITION_UPDATES)
                        ? _pendingPreconditionCount
                        : MAX_PENDING_PRECONDITION_UPDATES;
            for (size_t i = 0; i < count; ++i) {
                updates[i] = _pendingPreconditionQueue[i];
            }
            _pendingPreconditionCount = 0;
        }
        for (size_t i = 0; i < count; ++i) {
            const auto& u = updates[i];
            _configuringScreen.updatePrecondition(u.name, u.cause, u.severity, u.everMet, u.role);
        }
    }

    if (_pendingConfiguring.exchange(false, std::memory_order_acq_rel)) {
        PendingConfiguringSnapshot p;
        {
            std::lock_guard<std::mutex> lock(_pendingEventMutex);
            p = _pendingConfiguringPayload;
        }

        _carousel.suspend();

        char urlBuf[48] = "";
        if (p.deviceIP[0] != '\0') {
            snprintf(urlBuf, sizeof(urlBuf), "http://%s", p.deviceIP);
        }
        _configuringScreen.setConnectionInfo(
            p.hostname,
            (p.deviceIP[0] != '\0') ? urlBuf : "");

        showBase(&_configuringScreen);
        clearModal();

        if (p.severity == Severity::NeedsUser) {
            if (p.preconditionName[0] != '\0' &&
                strcmp(p.preconditionName, PreconditionNames::WIFI_STATION) == 0) {
                _wifiWizard.configure(p.hostname, p.deviceIP[0] != '\0' ? p.deviceIP : "192.168.4.1");
                showModal(&_wifiWizard);
            } else {
                _gateHelper.configure(
                    p.preconditionName[0] != '\0' ? p.preconditionName : "Configuration",
                    p.helpText,
                    p.deviceIP);
                showModal(&_gateHelper);
            }
        }
    }

    if (_pendingAppRunning.exchange(false, std::memory_order_acq_rel)) {
        clearModal();
        showBase(nullptr);
        _carousel.resume(now);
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
            if (cmd.hasScreensaverPolicy) {
                _screensaver.setPolicy(cmd.screensaverPolicy);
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
                _carousel.show(_carousel.getScreen(cmd.showIndex), now);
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
    const U8G2GLScreensaverPolicy screensaverPolicy = _screensaver.getPolicy();
    const bool screensaverActive = _screensaver.isActive();
    const bool dimmed = _screensaver.isDimmed();
    const bool blanked = _screensaver.isBlanked();
    const uint32_t dimTimeout = _screensaver.getDimTimeout();
    const uint32_t blankTimeout = _screensaver.getBlankTimeout();
    const uint32_t rotationInterval = _carousel.getInterval();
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

    {
        std::lock_guard<std::mutex> lock(_statusMutex);
        _statusSnapshot.brightness = brightness;
        _statusSnapshot.flip = flip;
        _statusSnapshot.screensaverEnabled = screensaverEnabled;
        _statusSnapshot.screensaverPolicy = screensaverPolicy;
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

    _statusDirty = false;
    _lastCarouselRev = _carousel.revision();
    _lastScreensaverRev = _screensaver.revision();
    _lastVisibleScreen = active;
}

void U8G2GLDisplayModule::_syncStatusSnapshotIfNeeded() {
    const uint32_t carRev = _carousel.revision();
    const uint32_t ssRev = _screensaver.revision();
    const IU8G2GLScreen* vis = visibleScreen();
    if (!_statusDirty &&
        carRev == _lastCarouselRev &&
        ssRev == _lastScreensaverRev &&
        vis == _lastVisibleScreen) {
        return;
    }
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::tick(uint32_t now) {
    struct SnapshotSyncGuard {
        U8G2GLDisplayModule* self;
        ~SnapshotSyncGuard() { self->_syncStatusSnapshotIfNeeded(); }
    } syncGuard{this};

    _drainPendingEvents(now);

    if (_faultMode) {
#ifdef WITH_U8G2GL_INPUT
        _drainPendingInput();
#endif
        return;
    }

    if (_modal != nullptr && _modal->isExpired()) {
        clearModal();
    }

#ifdef WITH_U8G2GL_INPUT
    {
        IU8G2GLScreen* preInputVisible = visibleScreen();
        if (preInputVisible != nullptr &&
            preInputVisible->screen() != nullptr &&
            preInputVisible->screen() != u8g2gl_get_active_screen()) {
            u8g2gl_set_active_screen(preInputVisible->screen());
            _publishBoardChanged(preInputVisible);
        }
    }
    _drainPendingInput();
#endif

    const bool wasBlanked = _screensaver.isBlanked();
    _screensaver.tick(now, _u8g2, _brightness, _displayWidth, _displayHeight);
    const bool isBlanked = _screensaver.isBlanked();

    if (wasBlanked != isBlanked) {
        _syncStatusSnapshotIfNeeded();
        if (_eventBus != nullptr) {
            _eventBus->publish(isBlanked ? U8G2GLDisplayEvents::DISPLAY_SLEEP
                                         : U8G2GLDisplayEvents::DISPLAY_WAKE);
        }
    }

    if (isBlanked) {
        return;
    }

    _carousel.tick(now);

    IU8G2GLScreen* visible = visibleScreen();
    if (visible != nullptr) {
        visible->tick(now);
    }

    if (_modal != nullptr && _modal->isExpired()) {
        clearModal();
        IU8G2GLScreen* nextVisible = visibleScreen();
        if (nextVisible != nullptr && nextVisible != visible) {
            nextVisible->tick(now);
        }
        visible = nextVisible;
    }

    if (visible == nullptr) {
        return;
    }

    u8g2gl_screen* target = visible->screen();
    if (target != nullptr && target != u8g2gl_get_active_screen()) {
        u8g2gl_set_active_screen(target);
        _publishBoardChanged(visible);
    }

    const bool intervalElapsed = !_hasRendered || (u8g2glElapsedMs(now, _lastRenderMs) >= _targetFrameIntervalMs);
    if (!intervalElapsed) {
        return;
    }

    u8g2gl_screen* active = u8g2gl_get_active_screen();
    const bool isDirty = (active != nullptr && active->dirty);
    const bool deadlineDue = (_nextUiDeadlineMs == 0U) ||
                             (_nextUiDeadlineMs != U8G2GL_IDLE &&
                              u8g2glElapsedMs(now, _lastUiHandlerMs) >= _nextUiDeadlineMs);

    if (!_hasRendered || isDirty || deadlineDue) {
        _nextUiDeadlineMs = ui_handler(_u8g2);
        _lastUiHandlerMs = now;
        _lastRenderMs = now;
        _hasRendered = true;
        _updateFrameSnapshot();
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
#ifndef UNIT_TEST
    // PngWriter::writeGrayscale1bppFromTiles() writes an uncompressed stored
    // DEFLATE block byte-by-byte (~40 B stack, 0 B heap). Streaming directly
    // under _frameSnapshotMutex avoids a 2 KiB copy and is safe on the
    // 8 KiB BOARD_HTTP_STACK_SIZE httpd stack for zero-PSRAM boards (esp32dev).
    std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
    if (_frameSnapshot.empty()) {
        return false;
    }
    return PngWriter::writeGrayscale1bppFromTiles(
        sink, _displayWidth, _displayHeight, _frameSnapshot.data());
#else
    // PngWriter is in env:native lib_ignore; validate snapshot availability
    // so unit tests verify the uninitialized vs initialized contract.
    (void)sink;
    std::lock_guard<std::mutex> lock(_frameSnapshotMutex);
    return !_frameSnapshot.empty();
#endif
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
    _brightness = _clampBrightness(section["brightness"] | 255);
    _flipScreen = section["flip"] | false;

    const bool screensaverEnabled = section["screensaverEnabled"] | true;
    _screensaver.setEnabled(screensaverEnabled);

    U8G2GLScreensaverPolicy policy = U8G2GLScreensaverPolicy::FullSleep;
    if (section["screensaverPolicy"].is<const char*>()) {
        _parsePolicy(section["screensaverPolicy"].as<const char*>(), policy);
    }
    _screensaver.setPolicy(policy);

    if (!section["dimTimeout"].isNull() || !section["blankTimeout"].isNull()) {
        const uint32_t dimTimeoutMs = section["dimTimeout"] | U8G2GLScreensaverController::DEFAULT_DIM_TIMEOUT_MS;
        const uint32_t blankTimeoutMs = section["blankTimeout"] | U8G2GLScreensaverController::DEFAULT_BLANK_TIMEOUT_MS;
        _screensaver.setDimTimeout(dimTimeoutMs);
        _screensaver.setBlankTimeout(blankTimeoutMs);
    } else if (!section["sleepTimeout"].isNull()) {
        const uint32_t sleepTimeoutMs = section["sleepTimeout"] | U8G2GLScreensaverController::DEFAULT_BLANK_TIMEOUT_MS;
        _screensaver.setDimTimeout(sleepTimeoutMs / 2U);
        _screensaver.setBlankTimeout(sleepTimeoutMs);
    } else {
        _screensaver.setDimTimeout(U8G2GLScreensaverController::DEFAULT_DIM_TIMEOUT_MS);
        _screensaver.setBlankTimeout(U8G2GLScreensaverController::DEFAULT_BLANK_TIMEOUT_MS);
    }

    const uint32_t rotationInterval = section["rotationInterval"] | U8G2GLCarouselEngine::DEFAULT_INTERVAL_MS;
    _carousel.setInterval(rotationInterval);

    setTargetFps(_clampTargetFps(section["targetFps"] | 30));
    setClockFontSize(_clampClockFontSize(section["clockFontSize"] | 2));

    _u8g2.setContrast(_brightness);
    _u8g2.setFlipMode(_flipScreen ? 1 : 0);
    _syncStatusSnapshot();

    ESP_LOGI(TAG, "Config applied (brightness=%u, flip=%u, screensaver=%u, policy=%s, dim=%lu, blank=%lu, fps=%u)",
             static_cast<unsigned>(_brightness),
             static_cast<unsigned>(_flipScreen ? 1 : 0),
             static_cast<unsigned>(screensaverEnabled ? 1 : 0),
             _policyToString(_screensaver.getPolicy()),
             static_cast<unsigned long>(_screensaver.getDimTimeout()),
             static_cast<unsigned long>(_screensaver.getBlankTimeout()),
             static_cast<unsigned>(_targetFps));
}

void U8G2GLDisplayModule::serializeConfig(JsonObject& section) const {
    section["brightness"] = _brightness;
    section["flip"] = _flipScreen;
    section["screensaverEnabled"] = _screensaver.isEnabled();
    section["screensaverPolicy"] = _policyToString(_screensaver.getPolicy());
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
    _screensaver.setPolicy(U8G2GLScreensaverPolicy::FullSleep);
    _screensaver.setDimTimeout(U8G2GLScreensaverController::DEFAULT_DIM_TIMEOUT_MS);
    _screensaver.setBlankTimeout(U8G2GLScreensaverController::DEFAULT_BLANK_TIMEOUT_MS);
    _carousel.setInterval(U8G2GLCarouselEngine::DEFAULT_INTERVAL_MS);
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

void U8G2GLDisplayModule::setSleepTimeout(uint32_t timeoutMs) {
    _screensaver.setDimTimeout(timeoutMs / 2U);
    _screensaver.setBlankTimeout(timeoutMs);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setRotationInterval(uint32_t intervalMs) {
    _carousel.setInterval(intervalMs);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setTargetFps(uint8_t fps) {
    _targetFps = _clampTargetFps(static_cast<int>(fps));
    _targetFrameIntervalMs = 1000U / static_cast<uint32_t>(_targetFps);
    _syncStatusSnapshot();
}

void U8G2GLDisplayModule::setClockFontSize(uint8_t size) {
    _clockFontSize = _clampClockFontSize(static_cast<int>(size));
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
            _copyBoundedString(self->_pendingOtaStatus, sizeof(self->_pendingOtaStatus), ota->status);
        }
        self->_pendingOtaComplete.store(true, std::memory_order_release);
    } else {
        self->_otaInProgress.store(true, std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
            self->_pendingOtaProgress = ota->progress;
            _copyBoundedString(self->_pendingOtaStatus, sizeof(self->_pendingOtaStatus), ota->status);
        }
        self->_pendingOtaUpdate.store(true, std::memory_order_release);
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
        _copyBoundedString(self->_pendingMessageText, sizeof(self->_pendingMessageText), msg->message);
        self->_pendingMessageDurationMs = msg->durationMs;
    }
    self->_pendingMessage.store(true, std::memory_order_release);
}

void U8G2GLDisplayModule::_onAppConfiguring(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* p = static_cast<const AppConfiguringPayload*>(payload);
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        _copyBoundedString(self->_pendingConfiguringPayload.preconditionName,
                           sizeof(self->_pendingConfiguringPayload.preconditionName),
                           p->preconditionName);
        _copyBoundedString(self->_pendingConfiguringPayload.hostname,
                           sizeof(self->_pendingConfiguringPayload.hostname),
                           p->hostname);
        _copyBoundedString(self->_pendingConfiguringPayload.deviceIP,
                           sizeof(self->_pendingConfiguringPayload.deviceIP),
                           p->deviceIP);
        _copyBoundedString(self->_pendingConfiguringPayload.helpText,
                           sizeof(self->_pendingConfiguringPayload.helpText),
                           p->helpText);
        self->_pendingConfiguringPayload.severity = p->severity;
    }
    self->_pendingConfiguring.store(true, std::memory_order_release);
}

void U8G2GLDisplayModule::_onAppRunning(const char* /*topic*/, const void* /*payload*/, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr) {
        return;
    }
    self->_pendingAppRunning.store(true, std::memory_order_release);
}

void U8G2GLDisplayModule::_onPreconditionHealth(const char* /*topic*/, const void* payload, void* ctx) {
    auto* self = static_cast<U8G2GLDisplayModule*>(ctx);
    if (self == nullptr || payload == nullptr) {
        return;
    }

    const auto* p = static_cast<const PreconditionHealthPayload*>(payload);
    if (p->name == nullptr || p->name[0] == '\0') {
        return;
    }

    bool dropped = false;
    {
        std::lock_guard<std::mutex> lock(self->_pendingEventMutex);
        bool coalesced = false;
        for (size_t i = 0; i < self->_pendingPreconditionCount; ++i) {
            if (strcmp(self->_pendingPreconditionQueue[i].name, p->name) == 0) {
                self->_pendingPreconditionQueue[i].role = p->role;
                self->_pendingPreconditionQueue[i].cause = p->cause;
                self->_pendingPreconditionQueue[i].severity = p->severity;
                self->_pendingPreconditionQueue[i].everMet = p->everMet;
                coalesced = true;
                break;
            }
        }
        if (!coalesced) {
            if (self->_pendingPreconditionCount >= MAX_PENDING_PRECONDITION_UPDATES) {
                dropped = true;
            } else {
                PendingPreconditionSnapshot& slot = self->_pendingPreconditionQueue[self->_pendingPreconditionCount++];
                _copyBoundedString(slot.name, sizeof(slot.name), p->name);
                slot.role = p->role;
                slot.cause = p->cause;
                slot.severity = p->severity;
                slot.everMet = p->everMet;
            }
        }
    }
    if (dropped) {
        ESP_LOGW(TAG, "Pending precondition queue full (%u) — dropping '%s'",
                 static_cast<unsigned>(MAX_PENDING_PRECONDITION_UPDATES), p->name);
        return;
    }
    self->_pendingPreconditionHealth.store(true, std::memory_order_release);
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

    const bool wasScreensaverActive = _screensaver.isActive();
    resetActivity();
    if (wasScreensaverActive) {
        return;
    }

    for (size_t i = 0; i < count; ++i) {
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
