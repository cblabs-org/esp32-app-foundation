/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/OTAUpdateManager/OTAUpdateManager.cpp
 * Description: Implementation of the full OTA orchestrator. Preserves all legacy
 *              direct-upload functionality (beginUpdate/writeStream/endUpdate) and
 *              adds the manifest-first checkForUpdate/performUpdate pipeline with
 *              a persistent FreeRTOS worker task (created once in begin(), reused
 *              via TaskNotify for every OTA check), IOTAVerifier-based cryptographic
 *              signature verification, and EventBus progress publishing.
 *              This eliminates the per-cycle 16 KB DRAM leak present in the prior
 *              one-shot task pattern, where xTaskCreateWithCaps + vTaskDelete
 *              (wrong API) leaked the DRAM-caps stack on every OTA check.
 *
 * Exported Classes:
 * - OTAUpdateManager: [Class implementation]
 *   - begin():              Store Application reference for dependency access
 *   - checkForUpdate():     Check for new firmware via manifest-first flow
 *   - performUpdate():      Notify the persistent OTA worker task via xTaskNotifyGive
 *   - performUpdateTask():  Execute the full OTA pipeline (runs in task context)
 *   - otaTaskLoop():        Persistent FreeRTOS task entry (blocks on ulTaskNotifyTake)
 *   - publishProgress():    Publish OTAProgressEvent to the EventBus
 *   - getState():           Return the current OTA state machine state
 *   - getLastOtaError():    Return the last error string
 *   - beginUpdate():        Legacy: initiate direct OTA with size and MD5
 *   - writeStream():        Legacy: stream data to the flash partition
 *   - endUpdate():          Legacy: finalize the direct OTA update
 *   - markAppValid():       Bless the running firmware
 *   - rollbackFirmware():   Revert to the previous firmware partition
 *   - handleSignedUpload():  Multipart upload handler with RSA-2048 verification
 *   - registerMCPTools():     Register ota_get_status, ota_check_now, ota_trigger_update MCP tools
 *   - registerRoutes():     Register REST API route handlers
 *   - getConfigNamespace(): Return "ota" (IConfigurable)
 *   - getSchemaVersion():   Return 4 (IConfigurable)
 *   - applyConfig():        Apply OTA config from JSON section (IConfigurable)
 *   - serializeConfig():    Serialize OTA config to JSON section (IConfigurable)
 *   - migrateConfig():      Migrate from older schema version (IConfigurable)
 *   - resetConfig():        Restore OTA config factory defaults (IConfigurable)
 */

#ifdef WITH_OTA

#include "OTAUpdateManager.hpp"
#include "interfaces/IPreconditionRegistry.hpp"
#include "utils/Periodic.hpp"
#include "utils/serveGzipAsset.hpp"
#include "platform/LogShim.h"

static constexpr const char* TAG = "OTAUpdateManager";

// ---------------------------------------------------------------------------
// Platform-conditional includes
// Hardware headers are excluded from the native GoogleTest build.
// Module includes go in the .cpp ONLY (behind native test stub) to
// respect the Hollywood Principle — no cross-module includes in headers.
// ---------------------------------------------------------------------------
#include <PsychicHttp.h>
#include <PsychicUploadHandler.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_app_desc.h>
#include <esp_image_format.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <cmath>
#include <cstddef>
#include <inttypes.h>
#include <optional>
#include <freertos/idf_additions.h>
#ifdef ESP_PLATFORM
#include <sys/socket.h>
#endif
#include "Application.hpp"
#include "OtaBootState.hpp"

#include "OTACerts.h"
#include "OTADownloadEngine.hpp"
#include "MbedTLSSignatureVerifier.hpp"
#include "interfaces/IWebContributor.hpp"
#include "OTAManifest.hpp"
#include "DeepStackExecutor.h"
#include "Audit.h"
#include "MCPToolRegistry.hpp"
#include "types/SemVer.hpp"
#include "portal_assets/ota_js.hpp"
#include "types/FrameworkSecureClient.hpp"

// ---------------------------------------------------------------------------
// Global instance — REMOVED (Application now owns _otaManager)
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

OTAUpdateManager::OTAUpdateManager() {}

/**
 * @brief Destructor — deletes the persistent OTA worker task.
 *
 * vTaskDeleteWithCaps() is the correct paired destructor for tasks created
 * with xTaskCreateWithCaps(). vTaskDelete() cannot free caps-allocated stacks
 * and would leak 16 KB of DRAM. Safe if begin() was never called (_taskHandle
 * will be nullptr and the guard skips the delete).
 */
OTAUpdateManager::~OTAUpdateManager() {
    if (_taskHandle != nullptr) {
        TaskHandle_t handle = _taskHandle;
        clearTaskHandle_();                 // null the member first (no dangling access)
        vTaskDeleteWithCaps(handle);        // free the caps-allocated DRAM stack
    }
    if (_checkDoneSem != nullptr) {
        SemaphoreHandle_t sem = _checkDoneSem;
        _checkDoneSem = nullptr;
        vSemaphoreDelete(sem);
    }
}

// ---------------------------------------------------------------------------
// IConfigurable Implementation
// ---------------------------------------------------------------------------

/**
 * @brief Return the unique config namespace for OTA settings.
 *
 * Maps to /mod/ota.json on the device filesystem, managed exclusively
 * by ConfigManager. Module code never reads or writes this file directly.
 */
const char* OTAUpdateManager::getConfigNamespace() const {
    return "ota";
}

/**
 * @brief Return the current schema version for the OTA config format.
 *
 * Version 5: adds "learnedManifestUrl" for manifest URL resilience.
 * Increment this when a future firmware change requires a config migration.
 */
int OTAUpdateManager::getSchemaVersion() const {
    return 6;
}

/**
 * @brief Apply OTA configuration values from a parsed JSON section.
 *
 * Reads "channel", "autoCheck", "lastCheckedChannel", "updatesEnabled",
 * and "learnedManifestUrl" from the section. Missing keys fall back to
 * safe defaults via ArduinoJson's | operator.
 *
 * @param section Read-only reference to the JSON object containing config keys.
 */
void OTAUpdateManager::applyConfig(const JsonObject& section) {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    _hasAppliedConfig = true;
    const char* ch = section["channel"] | "stable";
    strlcpy(_channel, ch, sizeof(_channel));
    _autoCheck.store(section["autoCheck"] | _defaultAutoCheck);
    _checkOnBoot.store(section["checkOnBoot"] | _defaultCheckOnBoot);
    _updatesEnabled.store(section["updatesEnabled"] | true);
    const char* lcc = section["lastCheckedChannel"] | "";
    strlcpy(_lastCheckedChannel, lcc, sizeof(_lastCheckedChannel));
    uint8_t checkHour = section["checkHour"] | static_cast<uint8_t>(3);
    if (checkHour > 23) checkHour = 3; // Clamp invalid values
    _checkHour.store(checkHour);
    const char* lmu = section["learnedManifestUrl"] | "";
    strlcpy(_learnedManifestUrl, lmu, sizeof(_learnedManifestUrl));
    ESP_LOGI(TAG, "Config applied — channel='%s' autoCheck=%d checkOnBoot=%d updatesEnabled=%d checkHour=%u lastCheckedChannel='%s' learnedManifestUrl='%s'",
             _channel, (int)_autoCheck.load(), (int)_checkOnBoot.load(), (int)_updatesEnabled.load(), (unsigned)_checkHour.load(), _lastCheckedChannel, _learnedManifestUrl);
}

/**
 * @brief Serialize current OTA configuration into a JSON section.
 *
 * Writes "channel", "autoCheck", "lastCheckedChannel", "updatesEnabled",
 * and "learnedManifestUrl" into the provided section for persistence by
 * ConfigManager (stored at /mod/ota.json).
 *
 * @param section Mutable reference to the target JSON object.
 */
void OTAUpdateManager::serializeConfig(JsonObject& section) const {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    section["channel"]            = static_cast<const char*>(_channel);
    section["autoCheck"]          = _autoCheck.load();
    section["checkOnBoot"]        = _checkOnBoot.load();
    section["updatesEnabled"]     = _updatesEnabled.load();
    section["lastCheckedChannel"] = static_cast<const char*>(_lastCheckedChannel);
    section["checkHour"]          = _checkHour.load();
    section["learnedManifestUrl"] = static_cast<const char*>(_learnedManifestUrl);
}

/**
 * @brief Migrate OTA configuration from an older schema version.
 *
 * Handles v1→v2 migration by adding the lastCheckedChannel field.
 *
 * @param section   Mutable reference to the target JSON config section.
 * @param fromVersion The stored schema version being migrated from.
 * @return true on success.
 */
bool OTAUpdateManager::migrateConfig(JsonObject& section, int fromVersion) {
    if (fromVersion < 2) {
        section["lastCheckedChannel"] = "";
        ESP_LOGI(TAG, "Migrated OTA config v%d → v2: added lastCheckedChannel", fromVersion);
    }
    if (fromVersion < 3) {
        section["checkHour"] = 3;
        ESP_LOGI(TAG, "Migrated OTA config v%d → v3: added checkHour=3", fromVersion);
    }
    if (fromVersion < 4) {
        section["updatesEnabled"] = true;
        ESP_LOGI(TAG, "Migrated OTA config v%d → v4: added updatesEnabled=true", fromVersion);
    }
    if (fromVersion < 5) {
        section["learnedManifestUrl"] = "";
        ESP_LOGI(TAG, "Migrated OTA config v%d → v5: added learnedManifestUrl", fromVersion);
    }
    if (fromVersion < 6) {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        section["checkOnBoot"] = _defaultCheckOnBoot;
        ESP_LOGI(TAG, "Migrated OTA config v%d → v6: added checkOnBoot=%d",
                 fromVersion, (int)_defaultCheckOnBoot);
    }
    return true;
}

void OTAUpdateManager::setDefaultAutoCheck(bool enabled) {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    _defaultAutoCheck = enabled;
    if (!_hasAppliedConfig) {
        _autoCheck.store(enabled);
    }
}

void OTAUpdateManager::setDefaultCheckOnBoot(bool enabled) {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    _defaultCheckOnBoot = enabled;
    if (!_hasAppliedConfig) {
        _checkOnBoot.store(enabled);
    }
}

void OTAUpdateManager::applyDefaults() {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    strlcpy(_channel, "stable", sizeof(_channel));
    _autoCheck.store(_defaultAutoCheck);
    _checkOnBoot.store(_defaultCheckOnBoot);
    _updatesEnabled.store(true);
    _lastCheckedChannel[0] = '\0';
    _checkHour.store(3);
    _learnedManifestUrl[0] = '\0';
    ESP_LOGI(TAG, "Defaults applied — channel='stable' autoCheck=%d checkOnBoot=%d updatesEnabled=true checkHour=3 learnedManifestUrl=''",
             (int)_defaultAutoCheck, (int)_defaultCheckOnBoot);
}

/**
 * @brief Reset OTA configuration to factory defaults.
 *
 * Sets channel to "stable", autoCheck and checkOnBoot to consumer defaults,
 * updatesEnabled to true, and clears lastCheckedChannel. ConfigManager calls
 * saveModuleConfig() afterwards to persist the reset state.
 */
void OTAUpdateManager::resetConfig() {
    applyDefaults();
}



/**
 * @brief Initialize the OTA manager with dependencies from the Application.
 *
 * Extracts narrow references to the 3 services this module actually uses,
 * then discards the Application reference (Transient Service Locator, ADR-39).
 */
void OTAUpdateManager::begin(Application& app) {
    _config        = &app.getConfig();
    _configManager = &app.getConfigManager();
    _eventBus      = &app.getEventBus();
    _authManager   = &app.getAuthManager();

    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        String sanitised = Application::sanitiseHostname(app.getAppName());
        strlcpy(_deviceAppName, sanitised.c_str(), sizeof(_deviceAppName));
    }

    const OtaBootState::LatchedState& boot = OtaBootState::latchEarly();
    _maintBootEnteredMs.store(static_cast<uint32_t>(millis()));
    _maintPullTriggered = false;

    if (boot.isOtaMaintenance()) {
        const char* intentStr = (boot.intent == OtaBootIntent::PullUpdate)   ? "pull"
                              : (boot.intent == OtaBootIntent::UploadWindow) ? "upload"
                                                                             : "none";
        ESP_LOGI(TAG, "OTA Maintenance Boot active (intent=%s)", intentStr);
        AUDIT_SYNC("ota", "maintenance_boot_entered", nullptr, intentStr);
        if (boot.intent == OtaBootIntent::PullUpdate &&
            boot.channel[0] != '\0' &&
            isValidChannel(boot.channel)) {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            strlcpy(_channel, boot.channel, sizeof(_channel));
        }
    } else {
        OtaBootOutcome outcome = OtaBootOutcome::None;
        int16_t errCode = 0;
        char errBuf[sizeof(_lastBootErrorMsg)] = {};
        if (OtaBootState::consumeResult(outcome, errCode, errBuf, sizeof(errBuf))) {
            const char* fallback = "OTA maintenance boot failed";
            if (outcome == OtaBootOutcome::WifiTimeout) {
                fallback = "OTA boot: Wi-Fi connection timed out";
            } else if (outcome == OtaBootOutcome::UploadTimeout) {
                fallback = "OTA upload window expired without upload";
            }
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                strlcpy(_lastBootErrorMsg,
                        (errBuf[0] != '\0') ? errBuf : fallback,
                        sizeof(_lastBootErrorMsg));
                _lastBootOutcome.store(static_cast<uint8_t>(outcome));
                _hasUnackedBootError.store(true);
                _lastOtaError.store(_lastBootErrorMsg);
                _state.store(OTAState::Error);
            }
            ESP_LOGE(TAG, "Recovered OTA maintenance boot failure (outcome=%u, code=%d): %s",
                     static_cast<unsigned>(outcome), static_cast<int>(errCode), _lastBootErrorMsg);
            AUDIT("ota", "maintenance_boot_failed", nullptr, _lastBootErrorMsg);
        }
    }

#ifdef OTA_ALLOW_UNSIGNED
    if (_config->otaPublicKey == nullptr) {
        ESP_LOGW(TAG, "SECURITY WARNING: Unsigned OTA is enabled (OTA_ALLOW_UNSIGNED) and otaPublicKey is null. Proceeding without verification.");
    }
#endif

    // --- Create the persistent OTA worker task (once per device lifetime) ---
    // Stack MUST be in DRAM (MALLOC_CAP_INTERNAL) because the OTA pipeline
    // performs SPI flash writes. PSRAM-stack tasks are unsafe for flash I/O
    // (the SPI cache is disabled during flash ops, making PSRAM inaccessible).
    // Pre-flight DRAM check: task creation here — where memory is most abundant
    // — is far safer than dynamic allocation on every performUpdate() call.
    if (_checkDoneSem == nullptr) {
        _checkDoneSem = xSemaphoreCreateBinary();
        if (_checkDoneSem == nullptr) {
            ESP_LOGE(TAG, "Failed to create OTA check completion semaphore");
        }
    }

    if (_taskHandle == nullptr && _checkDoneSem != nullptr) {
        uint32_t freeDram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        ESP_LOGI(TAG, "Creating OTA worker task (stack=%" PRIu32 " B, free DRAM=%" PRIu32 " B)",
                 OTA_TASK_STACK_BYTES, freeDram);

        BaseType_t result = xTaskCreateWithCaps(
            otaTaskLoop,
            "ota_worker",
            OTA_TASK_STACK_BYTES,
            this,
            5,
            &_taskHandle,
            MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT
        );

        if (result != pdPASS) {
            ESP_LOGE(TAG,
                "Failed to create OTA worker task — "
                "free DRAM: %" PRIu32 " B, stack required: %" PRIu32 " B. "
                "OTA checks will not be available until reboot.",
                freeDram, OTA_TASK_STACK_BYTES);
            _taskHandle = nullptr;
            vSemaphoreDelete(_checkDoneSem);
            _checkDoneSem = nullptr;
        } else {
            ESP_LOGI(TAG, "OTA worker task created (persistent, DRAM stack)");
        }
    }
}

/**
 * @brief Periodic tick — handles boot auto-check and daily scheduled check.
 *
 * Called by the Application main loop. Must complete in ≤10ms; all heavy
 * work is deferred to the FreeRTOS task launched by performUpdate().
 *
 * Boot check: fires once on the first tick after Wi-Fi is confirmed
 *   connected (WiFi.status() == WL_CONNECTED) if autoCheck is enabled.
 *
 * Daily check: fires once per calendar day when the wall-clock hour
 *   matches _checkHour and autoCheck is enabled. Requires NTP sync
 *   (time() > 1 000 000) and an active Wi-Fi connection.
 */
void OTAUpdateManager::tick(uint32_t currentMillis) {
    // --- Guard against stalled manual uploads (30s without chunks) ---
    // Fast-path atomic check without locking so tick() on loopTask never contends
    // on _stateMutex during normal operation.
    if (_uploadInProgress.load() && isUploadStallTimedOut(currentMillis, _uploadLastChunkMs.load())) {
        bool timedOut = false;
        bool abortUpdate = false;
        MbedTLSSignatureVerifier* verifierToDelete = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            if (_uploadInProgress.load() && isUploadStallTimedOut(currentMillis, _uploadLastChunkMs.load())) {
                timedOut = true;
                abortUpdate = _uploadUpdateStarted;
                _uploadUpdateStarted = false;
                verifierToDelete = _uploadVerifier;
                _uploadVerifier = nullptr;
                _uploadSigLen = 0;
                memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                _uploadInProgress.store(false);
                _uploadAborted   = true;
                _uploadHttpError = 408;
                _uploadErrorMsg  = "Upload timed out";
                _state.store(OTAState::Error);
                _lastOtaError.store("Upload timed out");
            }
        }
        if (timedOut) {
            ESP_LOGE(TAG, "Upload timed out after 30s without chunks — aborting");
            if (abortUpdate) {
                abortAndScrubInactiveSlot_();
            }
            delete verifierToDelete;
            publishProgress(0.0f, "Upload timed out", true, false);
            AUDIT("ota", "manual_upload_failed", nullptr, "Upload timed out");
            if (OtaBootState::latchEarly().isOtaMaintenance()) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, 408, "Upload timed out");
            }
            return;
        }
    }

    const OtaBootState::LatchedState& boot = OtaBootState::latchEarly();
    if (boot.isOtaMaintenance()) {
        if (boot.intent == OtaBootIntent::PullUpdate) {
            if (_maintPullTriggered) {
                return;
            }
            if (isWifiConnected_()) {
                _maintPullTriggered = true;
                _silentCheck.store(false);
                _automaticUpdate.store(false);
                ESP_LOGI(TAG, "OTA Maintenance Boot (PullUpdate): Wi-Fi connected — starting update");
                performUpdate();
                if (_state.load() != OTAState::Checking) {
                    const char* err = _lastOtaError.load();
                    failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                         err ? err : "OTA worker task unavailable");
                }
                return;
            }
            int32_t elapsed = static_cast<int32_t>(currentMillis - _maintBootEnteredMs.load());
            if (elapsed >= static_cast<int32_t>(OTA_MAINT_WIFI_TIMEOUT_MS)) {
                _maintPullTriggered = true;
                failMaintenanceBoot_(OtaBootOutcome::WifiTimeout, -1,
                                     "OTA boot: Wi-Fi connection timed out");
            }
            return;
        }

        if (boot.intent == OtaBootIntent::UploadWindow) {
            if (_uploadInProgress.load() || _state.load() == OTAState::Complete) {
                return;
            }
            int32_t elapsed = static_cast<int32_t>(currentMillis - _maintBootEnteredMs.load());
            if (elapsed >= static_cast<int32_t>(OTA_MAINT_UPLOAD_WINDOW_MS)) {
                failMaintenanceBoot_(OtaBootOutcome::UploadTimeout, 0,
                                     "OTA upload window expired without upload");
            }
            return;
        }

        return;
    }

    if (!_autoCheck.load() || _uploadInProgress.load() || _workerBusy.load()) return;

    OTAState curState = _state.load();
    if (curState != OTAState::Idle && curState != OTAState::Error) return;

    // Gate: do not attempt any network operation until Wi-Fi is confirmed up.
    // This prevents the boot check from racing the TLS/DNS stack during the
    // first few seconds after association, and prevents the daily check from
    // firing during a temporary network outage.
    if (!isWifiConnected_()) return;

    auto isDeferred = [this](const char* contextLabel) -> bool {
        DeferralCheckFn cb = nullptr;
        void* ctx = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            cb  = _deferralCheck;
            ctx = _deferralCheckCtx;
        }
        if (cb != nullptr && cb(ctx)) {
            if (!_deferralLogged) {
                ESP_LOGI(TAG, "Auto-check: %s deferred by consumer veto", contextLabel);
                _deferralLogged = true;
            }
            return true;
        }
        _deferralLogged = false;
        return false;
    };

    // --- Boot check: fire once, after Wi-Fi is confirmed connected ---
    if (!_hasBootChecked) {
        if (_checkOnBoot.load()) {
            if (isDeferred("boot trigger")) {
                return;
            }
            _hasBootChecked = true;
            _lastOtaError.store(nullptr);
            _silentCheck.store(true);  // Boot checks never show error modals
            _automaticUpdate.store(true);
            ESP_LOGI(TAG, "Auto-check: boot trigger (Wi-Fi confirmed connected)");
            performUpdate();
            return;
        } else {
            _hasBootChecked = true;
            ESP_LOGI(TAG, "Auto-check: boot trigger skipped (checkOnBoot=false)");
        }
    }

    // --- Daily scheduled check at _checkHour ---
    time_t now = time(nullptr);
    if (now < 1000000UL) return; // NTP not yet synced

    struct tm t;
    localtime_r(&now, &t);
    uint32_t today = static_cast<uint32_t>(now / 86400);

    uint8_t checkHour = _checkHour.load();
    if (static_cast<uint8_t>(t.tm_hour) == checkHour && today > _lastCheckDay) {
        if (isDeferred("daily trigger")) {
            return;
        }
        _lastCheckDay = today;
        _lastOtaError.store(nullptr);
        _silentCheck.store(true);  // Scheduled checks never show error modals
        _automaticUpdate.store(true);
        ESP_LOGI(TAG, "Auto-check: daily trigger at hour %u", (unsigned)checkHour);
        performUpdate();
    }
}

static void buildReleaseNotesUrl_(const char* baseTemplate, const char* version,
                                  char* out, size_t outSize) {
    if (out == nullptr || outSize == 0) return;
    out[0] = '\0';
    if (baseTemplate == nullptr || baseTemplate[0] == '\0' ||
        version == nullptr || version[0] == '\0') {
        return;
    }
    const char* placeholder = strstr(baseTemplate, "{version}");
    if (placeholder != nullptr) {
        size_t prefixLen = static_cast<size_t>(placeholder - baseTemplate);
        const char* suffix = placeholder + 9; // strlen("{version}")
        snprintf(out, outSize, "%.*s%s%s",
                 static_cast<int>(prefixLen), baseTemplate, version, suffix);
    } else {
        size_t baseLen = strlen(baseTemplate);
        while (baseLen > 0 && baseTemplate[baseLen - 1] == '/') {
            --baseLen;
        }
        snprintf(out, outSize, "%.*s/%s",
                 static_cast<int>(baseLen), baseTemplate, version);
    }
}

bool OTAUpdateManager::getAvailableUpdateInfo(AvailableUpdateInfo& out) const {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    out = _availableUpdate;
    return out.updateAvailable;
}

bool OTAUpdateManager::hasUpdateAvailable() const {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    return _availableUpdate.updateAvailable;
}

/**
 * @brief Check for a newer firmware version via manifest without downloading or flashing.
 */
bool OTAUpdateManager::checkForUpdate() {
    return runCheckForUpdate_().available;
}

OTAUpdateManager::CheckCallResult OTAUpdateManager::runCheckForUpdate_() {
    CheckCallResult callResult{};

    // Guard: must be initialized
    if (_config == nullptr) {
        ESP_LOGE(TAG, "checkForUpdate() called before begin() — returning false");
        callResult.status = CheckDispatchStatus::Error;
        callResult.error  = "OTA manager not initialized";
        return callResult;
    }

    bool executeInline = false;
    uint32_t mySeq = 0;
    uint32_t waitTimeoutMs = OTA_CHECK_TIMEOUT_MS;
    TaskHandle_t workerHandle = nullptr;

    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        strlcpy(callResult.channel, _channel, sizeof(callResult.channel));
        waitTimeoutMs = _checkTimeoutMs;

        OTAState curState = _state.load();
        if (_uploadInProgress.load() ||
            _workerBusy.load() ||
            (curState != OTAState::Idle && curState != OTAState::Error)) {
            ESP_LOGW(TAG, "checkForUpdate() called while busy (state=%u, workerBusy=%d) — returning false",
                     (unsigned)curState, (int)_workerBusy.load());
            callResult.status = CheckDispatchStatus::Busy;
            return callResult;
        }

        // Fail closed if ota_worker is unavailable — never run TLS on httpd or loopTask
        if (_taskHandle == nullptr || _checkDoneSem == nullptr) {
            ESP_LOGE(TAG, "OTA worker task unavailable — cannot run checkForUpdate()");
            _availableUpdate = AvailableUpdateInfo{};
            _lastOtaError.store("OTA worker task unavailable");
            _state.store(OTAState::Error);
            callResult.status = CheckDispatchStatus::Error;
            callResult.error  = "OTA worker task unavailable";
            return callResult;
        }

        bool hasLearnedUrl    = (_learnedManifestUrl[0] != '\0');
        bool hasConfiguredUrl = (_config->otaManifestUrl != nullptr && _config->otaManifestUrl[0] != '\0');
        if (!hasConfiguredUrl && !hasLearnedUrl) {
            ESP_LOGW(TAG, "checkForUpdate() — no manifest URL configured (compiled-in or learned) — returning false");
            _availableUpdate = AvailableUpdateInfo{};
            if (curState == OTAState::Error) {
                _lastOtaError.store(nullptr);
                _state.store(OTAState::Idle);
            }
            callResult.status    = CheckDispatchStatus::Completed;
            callResult.available = false;
            return callResult;
        }

        // Claim worker atomically under _stateMutex before waking ota_worker
        _workerBusy.store(true);
        _lastOtaError.store(nullptr);
        _state.store(OTAState::Checking);
        workerHandle = _taskHandle;

        bool forceInline = false;
#ifdef UNIT_TEST
        forceInline = _inlineCheckForTesting;
#endif
        if (forceInline || xTaskGetCurrentTaskHandle() == workerHandle) {
            executeInline = true;
        } else {
            xSemaphoreTake(_checkDoneSem, 0);
            _workerOp = WorkerOp::Check;
            mySeq     = ++_checkDispatchedSeq;
        }
    }

    auto collectCompletedLocked = [&](bool available) {
        callResult.available = available;
        callResult.info      = _availableUpdate;
        callResult.error     = _lastOtaError.load();
        strlcpy(callResult.channel, _channel, sizeof(callResult.channel));
        callResult.status    = (!available && callResult.error != nullptr)
            ? CheckDispatchStatus::Error
            : CheckDispatchStatus::Completed;
    };

    if (executeInline) {
        struct InlineBusyGuard {
            OTAUpdateManager& mgr;
            bool committed = false;
            ~InlineBusyGuard() {
                if (!committed) {
                    std::lock_guard<std::recursive_mutex> lock(mgr._stateMutex);
                    mgr._workerBusy.store(false);
                }
            }
        } busyGuard{*this};

        CheckOutcome outcome = checkForUpdateImpl_();
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            commitCheckOutcomeLocked_(outcome);
            _workerBusy.store(false);
            busyGuard.committed = true;
            collectCompletedLocked(outcome.available);
        }
        return callResult;
    }

    ESP_LOGI(TAG, "Dispatching OTA manifest check to ota_worker (seq=%u)", (unsigned)mySeq);
    xTaskNotifyGive(workerHandle);

    const uint32_t deadlineStart = static_cast<uint32_t>(millis());
    for (;;) {
        uint32_t elapsed = static_cast<uint32_t>(millis()) - deadlineStart;
        if (elapsed >= waitTimeoutMs) {
            break;
        }
        uint32_t remaining = waitTimeoutMs - elapsed;
        TickType_t waitTicks = pdMS_TO_TICKS(remaining);
        if (waitTicks == 0) {
            waitTicks = 1;
        }
        bool taken = (xSemaphoreTake(_checkDoneSem, waitTicks) == pdTRUE);
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            if (_checkCompletedSeq == mySeq) {
                collectCompletedLocked(_checkResult);
                return callResult;
            }
        }
        if (!taken) {
            break;
        }
    }

    // Timeout path — re-check under _stateMutex in case ota_worker completed at the boundary.
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (_checkCompletedSeq == mySeq) {
            collectCompletedLocked(_checkResult);
            return callResult;
        }

        // Keep _workerBusy and OTAState::Checking latched while ota_worker is still
        // inside fetchAndVerifyManifest_() so static manifestBuf and worker state remain safe.
        ESP_LOGE(TAG, "OTA update check timed out after %u ms (seq=%u) — worker still busy",
                 (unsigned)waitTimeoutMs, (unsigned)mySeq);
        _availableUpdate = AvailableUpdateInfo{};
        _lastOtaError.store("OTA update check timed out");
        callResult.status    = CheckDispatchStatus::TimedOut;
        callResult.available = false;
        callResult.info      = AvailableUpdateInfo{};
        callResult.error     = "OTA update check timed out";
        strlcpy(callResult.channel, _channel, sizeof(callResult.channel));
    }
    return callResult;
}

void OTAUpdateManager::commitCheckOutcomeLocked_(const CheckOutcome& outcome) {
    _availableUpdate = outcome.available ? outcome.info : AvailableUpdateInfo{};
    _lastOtaError.store(outcome.error);
    _state.store(outcome.targetState);
}

OTAUpdateManager::CheckOutcome OTAUpdateManager::checkForUpdateImpl_() {
    CheckOutcome outcome{};
    if (_config == nullptr) {
        ESP_LOGE(TAG, "checkForUpdateImpl_() called before begin() — returning false");
        outcome.targetState = OTAState::Idle;
        return outcome;
    }

    char channelBuf[sizeof(_channel)];
    char lastCheckedChannelBuf[sizeof(_lastCheckedChannel)];
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        strlcpy(channelBuf, _channel, sizeof(channelBuf));
        strlcpy(lastCheckedChannelBuf, _lastCheckedChannel, sizeof(lastCheckedChannelBuf));
    }

    _lastCheckTimer.reset(millis());
    ESP_LOGI(TAG, "Checking for updates — local: %s, channel: '%s'", BUILD_VERSION, channelBuf);

    std::unique_ptr<OTAManifest> manifest(new (std::nothrow) OTAManifest{});
    if (!manifest) {
        ESP_LOGE(TAG, "checkForUpdate(): failed to allocate OTAManifest on heap");
        outcome.targetState = OTAState::Error;
        outcome.error       = "Manifest allocation failed";
        return outcome;
    }

    const char* fetchError = nullptr;
    if (!fetchAndVerifyManifest_(*manifest, &fetchError)) {
        outcome.targetState = OTAState::Error;
        outcome.error       = (fetchError != nullptr) ? fetchError : "Manifest fetch/verify failed for all URLs";
        return outcome;
    }

    const OTAChannel* channel = findChannel(*manifest, channelBuf);
    if (channel == nullptr) {
        ESP_LOGW(TAG, "Channel '%s' not found in manifest (channels=%d) — no update for this channel",
                 channelBuf, manifest->channelCount);
        outcome.targetState = OTAState::Idle;
        outcome.error       = nullptr;
        return outcome;
    }

    uint32_t storedSecVer = getStoredSecurityVersion();
    if (channel->securityVersion < storedSecVer) {
        ESP_LOGE(TAG, "SECURITY ABORT: Manifest securityVersion %u < stored %u — rejecting rollback",
                 (unsigned)channel->securityVersion, (unsigned)storedSecVer);
        AUDIT("ota", "security_rollback_blocked", nullptr, channel->version);
        outcome.targetState = OTAState::Error;
        outcome.error       = "Security version rollback rejected";
        return outcome;
    }

    const FirmwareVersion local = currentFirmwareVersion();
    FirmwareVersion remote{};
    if (!parseVersionTag(channel->version, remote)) {
        ESP_LOGE(TAG, "Invalid SemVer version in manifest channel '%s': '%s' — rejecting",
                 channelBuf, channel->version);
        AUDIT("ota", "invalid_manifest_version", nullptr, channel->version);
        outcome.targetState = OTAState::Error;
        outcome.error       = "Invalid version string in manifest";
        return outcome;
    }
    bool channelChanged = (strcmp(channelBuf, lastCheckedChannelBuf) != 0 &&
                           lastCheckedChannelBuf[0] != '\0');
    bool isNewer = (remote > local);

    if (!isNewer && !channelChanged) {
        ESP_LOGI(TAG, "No update needed — local %s is current or newer than remote %s (channel='%s')",
                 BUILD_VERSION, channel->version, channelBuf);
        bool saveLastChecked = false;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            if (strcmp(_lastCheckedChannel, channelBuf) != 0) {
                strlcpy(_lastCheckedChannel, channelBuf, sizeof(_lastCheckedChannel));
                saveLastChecked = true;
            }
        }
        if (saveLastChecked && _configManager != nullptr) {
            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
        }
        outcome.targetState = OTAState::Idle;
        outcome.error       = nullptr;
        return outcome;
    }

    const OTAAsset* asset = findAssetForBoard(*channel, BOARD_ID);
    if (asset == nullptr) {
        ESP_LOGE(TAG, "No asset for board '%s' in channel '%s' (assets=%d)",
                 BOARD_ID, channelBuf, channel->assetCount);
        outcome.targetState = OTAState::Error;
        outcome.error       = "No firmware asset for this board in manifest";
        return outcome;
    }

    AvailableUpdateInfo info{};
    info.updateAvailable = true;
    strlcpy(info.version, channel->version, sizeof(info.version));
    strlcpy(info.channel, channelBuf, sizeof(info.channel));
    info.securityVersion = channel->securityVersion;
    info.size = asset->size;
    buildReleaseNotesUrl_(_config->otaReleaseNotesUrl, channel->version,
                          info.releaseNotesUrl, sizeof(info.releaseNotesUrl));

    ESP_LOGI(TAG, "Update available: %s (channel='%s', secVer=%u, size=%u)",
             info.version, info.channel, (unsigned)info.securityVersion, (unsigned)info.size);
    outcome.available   = true;
    outcome.info        = info;
    outcome.targetState = OTAState::Idle;
    outcome.error       = nullptr;
    return outcome;
}

/**
 * @brief Start the full OTA download + verify + flash pipeline.
 *
 * Launches a FreeRTOS task and returns immediately. The task runs
 * performUpdateTask() which handles the complete pipeline. On native
 * builds, sets state to Error (no FreeRTOS available).
 */
void OTAUpdateManager::performUpdate() {
    // Guard: must be initialized (begin() creates the worker task)
    if (_config == nullptr) {
        ESP_LOGE(TAG, "performUpdate() called before begin()");
        _automaticUpdate.store(false);
        _state.store(OTAState::Error);
        _lastOtaError.store("OTA manager not initialized");
        return;
    }

    bool workerMissing = false;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        OTAState curState = _state.load();
        // Guard: must be in Idle or Error state (and no manual upload or worker op active)
        if (_uploadInProgress.load() ||
            _workerBusy.load() ||
            (curState != OTAState::Idle && curState != OTAState::Error)) {
            ESP_LOGW(TAG, "performUpdate() called while busy (state=%u) — ignoring", (unsigned)curState);
            _automaticUpdate.store(false);
            return;
        }

        // Guard: worker task must be running (begin() may have failed to create it)
        if (_taskHandle == nullptr) {
            ESP_LOGE(TAG, "OTA worker task unavailable — begin() not called or task creation failed");
            _automaticUpdate.store(false);
            _state.store(OTAState::Error);
            _lastOtaError.store("OTA worker task unavailable");
            workerMissing = true;
        } else {
            if (curState == OTAState::Error) {
                _lastOtaError.store(nullptr);
            }
            _workerBusy.store(true);
            _workerOp = WorkerOp::Update;
            // Transition state first (before notify, so the task sees Checking on wake)
            _state.store(OTAState::Checking);
            _lastTerminalPublished = false;
            _lastTerminalSuccess = false;
        }
    }

    if (workerMissing) {
        publishProgress(0.0f, "OTA worker task unavailable", true, false);
        return;
    }

    ESP_LOGI(TAG, "Notifying OTA worker task to begin pipeline");

    // Wake the persistent worker task — zero allocation, returns immediately.
    // The task was created with xTaskCreateWithCaps(MALLOC_CAP_INTERNAL) in
    // begin(). Its DRAM stack is reused for every OTA check; no per-cycle
    // heap allocation occurs here.
    xTaskNotifyGive(_taskHandle);
}

void OTAUpdateManager::otaTaskLoop(void* param) {
    auto* self = static_cast<OTAUpdateManager*>(param);
    for (;;) {
        // Block until checkForUpdate() or performUpdate() sends a notification
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        self->runPendingWorkerOp_();
    }
}

void OTAUpdateManager::runPendingWorkerOp_() {
    WorkerOp op = WorkerOp::None;
    uint32_t checkSeq = 0;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        op = _workerOp;
        _workerOp = WorkerOp::None;
        checkSeq = _checkDispatchedSeq;
    }

    if (op == WorkerOp::Check) {
        CheckOutcome outcome = checkForUpdateImpl_();
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            commitCheckOutcomeLocked_(outcome);
            _checkResult       = outcome.available;
            _checkCompletedSeq = checkSeq;
            _workerBusy.store(false);
            if (_checkDoneSem != nullptr) {
                xSemaphoreGive(_checkDoneSem);
            }
        }
    } else if (op == WorkerOp::Update) {
        performUpdateTask();
    }
}

/**
 * @brief Null out _taskHandle.
 *
 * Called from the destructor immediately before vTaskDeleteWithCaps() to
 * ensure the stale handle cannot be read after deletion.
 */
void OTAUpdateManager::clearTaskHandle_() {
    _taskHandle = nullptr;
}

/**
 * @brief Execute the full OTA pipeline inside the FreeRTOS task.
 *
 * Manifest-first flow (WO3 rewire):
 *   1. Fetch + verify manifest via fetchAndVerifyManifest_()
 *   2. Channel lookup via findChannel()
 *   3. SemVer version comparison
 *   4. Board asset lookup via findAssetForBoard()
 *   5. Snapshot config manifest (Active → Previous)
 *   6. Initialize the verifier (if public key configured)
 *   7. Create WiFiClientSecure on the heap
 *   8. Create OTADownloadEngine and configure
 *   9. Fetch signature file via asset URL
 *  10. Download and flash firmware via asset URL
 *  11. Finalize and reboot
 */
void OTAUpdateManager::performUpdateTask() {
    struct WorkerBusyGuard {
        OTAUpdateManager& mgr;
        ~WorkerBusyGuard() {
            std::lock_guard<std::recursive_mutex> lock(mgr._stateMutex);
            mgr._workerOp = WorkerOp::None;
            mgr._workerBusy.store(false);
        }
    } resetWorkerBusy{*this};

    struct AutoFlagReset {
        std::atomic<bool>& flag;
        ~AutoFlagReset() { flag.store(false); }
    } resetAutoFlag{_automaticUpdate};

    ESP_LOGI(TAG, "OTA task started (manifest-first flow)");
    AUDIT("ota", "pipeline_start");

    // NOTE: Do NOT register this task with TWDT here. The OTA pipeline makes
    // multiple blocking HTTPS calls (manifest, signature, firmware) involving
    // TLS handshakes that take 5-15+ seconds each. OTADownloadEngine::downloadAndFlash()
    // manages TWDT strictly around its chunk-streaming loop.

    const FrameworkConfig& cfg = *_config;
    const bool isMaint = OtaBootState::latchEarly().isOtaMaintenance();

    // --- Guard: firmware updates must be enabled (persisted OTA config) ---
    if (!_updatesEnabled.load()) {
        ESP_LOGW(TAG, "Firmware updates are disabled in config");
        publishProgress(0.0f, "Firmware updates disabled", true, false);
        _state.store(OTAState::Error);
        _lastOtaError.store("Firmware updates disabled");
        _silentCheck.store(false);
        if (isMaint) {
            failMaintenanceBoot_(OtaBootOutcome::Failed, -1, "Firmware updates disabled");
        }
        return;
    }

    // Snapshot metadata under _stateMutex before any blocking network or flash I/O.
    char channelBuf[sizeof(_channel)];
    char lastCheckedChannelBuf[sizeof(_lastCheckedChannel)];
    char deviceAppNameBuf[sizeof(_deviceAppName)];
    bool hasLearnedUrl = false;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        strlcpy(channelBuf, _channel, sizeof(channelBuf));
        strlcpy(lastCheckedChannelBuf, _lastCheckedChannel, sizeof(lastCheckedChannelBuf));
        strlcpy(deviceAppNameBuf, _deviceAppName, sizeof(deviceAppNameBuf));
        hasLearnedUrl = (_learnedManifestUrl[0] != '\0');
    }

    // --- Guard: at least one manifest URL must be available ---
    // Check both compiled-in URL and learned URL. fetchAndVerifyManifest_
    // handles the fallback logic; we only reject if neither source exists.
    if (cfg.otaManifestUrl == nullptr && !hasLearnedUrl) {
        if (!isMaint && _silentCheck.load()) {
            // Boot/scheduled checks: suppress error, return to idle
            _state.store(OTAState::Idle);
            _silentCheck.store(false);
            return;
        }
        ESP_LOGE(TAG, "No manifest URL configured (compiled-in or learned)");
        publishProgress(0.0f, "No manifest URL configured", true, false);
        _state.store(OTAState::Error);
        _lastOtaError.store("No manifest URL configured");
        _silentCheck.store(false);
        if (isMaint) {
            failMaintenanceBoot_(OtaBootOutcome::Failed, -1, "No manifest URL configured");
        }
        return;
    }

    // --- Step 1-4: Fetch, verify, and parse manifest in a short-lived heap scope ---
    // OTAManifest is ~10.2 KB; keeping it out of performUpdateTask()'s 16 KB
    // DRAM stack frame avoids stack overflow before TLS and Update.write().
    struct ResolvedOtaAsset {
        char     channelVersion[kMaxVersionTagLen];
        uint32_t securityVersion;
        char     board[kMaxBoardIdLen];
        char     firmwareUrl[kMaxUrlLen];
        char     signatureUrl[kMaxUrlLen];
        uint32_t size;
        char     sha256[kMaxSha256Len];
    };

    _lastCheckTimer.reset(millis());
    ESP_LOGI(TAG, "Fetching manifest — channel: '%s', local: %s", channelBuf, BUILD_VERSION);

    ResolvedOtaAsset resolved{};
    {
        std::unique_ptr<OTAManifest> manifest(new (std::nothrow) OTAManifest{});
        if (!manifest) {
            ESP_LOGE(TAG, "Failed to allocate OTAManifest on heap");
            _state.store(OTAState::Error);
            _lastOtaError.store("Manifest allocation failed");
            publishProgress(0.0f, "Manifest allocation failed", true, false);
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1, "Manifest allocation failed");
            }
            return;
        }

        if (!fetchAndVerifyManifest_(*manifest)) {
            // fetchAndVerifyManifest_ already sets _state, _lastOtaError, and
            // publishes a progress event on failure.
            if (!isMaint && _silentCheck.load()) {
                // Silent check: suppress error modal, return to idle
                _state.store(OTAState::Idle);
                _lastOtaError.store(nullptr);
            }
            _silentCheck.store(false);
            if (isMaint) {
                const char* err = _lastOtaError.load();
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                     err ? err : "Manifest fetch/verify failed for all URLs");
            }
            return;
        }

        // --- Step 2: Channel lookup — direct, no risk-floor scanning ---
        // The deploy script (WO4) ensures each channel entry in the manifest
        // already contains the best available version for that risk floor.
        const OTAChannel* channel = findChannel(*manifest, channelBuf);
        if (channel == nullptr) {
            ESP_LOGW(TAG, "Channel '%s' not found in manifest (channels=%d) — no update for this channel",
                     channelBuf, manifest->channelCount);
            // Fail-closed: if the manifest doesn't contain our channel, do not
            // attempt any update. This is not an error — it just means no release
            // has been published for this channel yet.
            _state.store(OTAState::Idle);
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                     "OTA channel not found in manifest");
            }
            return;
        }

        ESP_LOGI(TAG, "Channel '%s' found — manifest version: %s, securityVersion: %u",
                 channelBuf, channel->version, (unsigned)channel->securityVersion);

        // --- Pre-flash anti-rollback security version check ---
        uint32_t storedSecVer = getStoredSecurityVersion();
        if (channel->securityVersion < storedSecVer) {
            ESP_LOGE(TAG, "SECURITY ABORT: Manifest securityVersion %u < stored %u — rejecting rollback",
                     (unsigned)channel->securityVersion, (unsigned)storedSecVer);
            AUDIT("ota", "security_rollback_blocked", nullptr, channel->version);
            _state.store(OTAState::Error);
            _lastOtaError.store("Security version rollback rejected");
            publishProgress(0.0f, "Security version rollback rejected", true, false);
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                     "Security version rollback rejected");
            }
            return;
        }

        // --- Step 3: SemVer comparison — only proceed if remote > local ---
        const FirmwareVersion local = currentFirmwareVersion();
        FirmwareVersion remote{};
        if (!parseVersionTag(channel->version, remote)) {
            ESP_LOGE(TAG, "Invalid SemVer version in manifest channel '%s': '%s' — rejecting",
                     channelBuf, channel->version);
            AUDIT("ota", "invalid_manifest_version", nullptr, channel->version);
            _state.store(OTAState::Error);
            _lastOtaError.store("Invalid version string in manifest");
            publishProgress(0.0f, "Invalid version string in manifest", true, false);
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                     "Invalid version string in manifest");
            }
            return;
        }

        if (!(remote > local)) {
            // Check for implicit downgrade: channel changed since last check
            // e.g., switched from beta to stable — allow "downgrade" to the latest stable
            if (strcmp(channelBuf, lastCheckedChannelBuf) != 0 && lastCheckedChannelBuf[0] != '\0') {
                ESP_LOGI(TAG, "Channel changed ('%s' → '%s') — allowing implicit version change",
                         lastCheckedChannelBuf, channelBuf);
                // Do NOT persist _lastCheckedChannel before downloadAndFlash() succeeds (#104)
            } else {
                ESP_LOGI(TAG, "No update needed — local %s is current or newer than remote %s (channel='%s')",
                         BUILD_VERSION, channel->version, channelBuf);
                bool saveLastChecked = false;
                {
                    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                    _availableUpdate.updateAvailable = false;
                    if (strcmp(_lastCheckedChannel, channelBuf) != 0) {
                        strlcpy(_lastCheckedChannel, channelBuf, sizeof(_lastCheckedChannel));
                        saveLastChecked = true;
                    }
                }
                if (saveLastChecked && _configManager != nullptr) {
                    _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                }
                _state.store(OTAState::Idle);
                _silentCheck.store(false);
                if (isMaint) {
                    failMaintenanceBoot_(OtaBootOutcome::Failed, 0,
                                         "No update available in maintenance boot");
                }
                return;
            }
        } else {
            ESP_LOGI(TAG, "Update available: %s > %s (channel='%s') — proceeding",
                     channel->version, BUILD_VERSION, channelBuf);
        }

        // --- Step 4: Board asset lookup ---
        const OTAAsset* asset = findAssetForBoard(*channel, BOARD_ID);
        if (asset == nullptr) {
            ESP_LOGE(TAG, "No asset for board '%s' in channel '%s' (assets=%d)",
                     BOARD_ID, channelBuf, channel->assetCount);
            publishProgress(0.0f, "No firmware for this board", true, false);
            _state.store(OTAState::Error);
            _lastOtaError.store("No firmware asset for this board in manifest");
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                     "No firmware asset for this board in manifest");
            }
            return;
        }

        strlcpy(resolved.channelVersion, channel->version, sizeof(resolved.channelVersion));
        resolved.securityVersion = channel->securityVersion;
        strlcpy(resolved.board, asset->board, sizeof(resolved.board));
        strlcpy(resolved.firmwareUrl, asset->firmwareUrl, sizeof(resolved.firmwareUrl));
        strlcpy(resolved.signatureUrl, asset->signatureUrl, sizeof(resolved.signatureUrl));
        resolved.size = asset->size;
        strlcpy(resolved.sha256, asset->sha256, sizeof(resolved.sha256));
    }

    ESP_LOGI(TAG, "Asset resolved — board: '%s', firmware: %s, signature: %s, size: %u",
             resolved.board, resolved.firmwareUrl, resolved.signatureUrl, (unsigned)resolved.size);

    if (_automaticUpdate.load()) {
        DeferralCheckFn deferralCb = nullptr;
        void* deferralCtx = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            deferralCb  = _deferralCheck;
            deferralCtx = _deferralCheckCtx;
        }
        if (deferralCb != nullptr && deferralCb(deferralCtx)) {
            ESP_LOGI(TAG, "Automatic OTA download/flash deferred by consumer veto — returning to Idle");
            _state.store(OTAState::Idle);
            _automaticUpdate.store(false);
            _silentCheck.store(false);
            if (isMaint) {
                failMaintenanceBoot_(OtaBootOutcome::Failed, 0,
                                     "OTA deferred in maintenance boot");
            }
            return;
        }
    }
    _automaticUpdate.store(false);

    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        _availableUpdate.updateAvailable = false;
    }

    if (!isMaint) {
        // Normal Boot: manifest-check-only. Hand off to Dedicated OTA Maintenance
        // Boot without erasing or writing flash in Normal runtime.
        _silentCheck.store(false);
        OtaBootState::armPullUpdate(channelBuf, resolved.channelVersion);
        publishProgress(0.0f, "Rebooting into OTA maintenance mode...", false, false);
        AUDIT_SYNC("ota", "rebooting_for_pull_ota", nullptr, resolved.channelVersion);
        ESP_LOGI(TAG, "Update confirmed (%s) — rebooting into OTA maintenance mode",
                 resolved.channelVersion);
#ifdef ESP_PLATFORM
        delay(150);
#endif
        if (_preRebootHook) {
            _preRebootHook(_preRebootHookCtx);
        }
        esp_restart();
        return;
    }

    // Maintenance Boot: transition to Downloading and execute download/verify/flash
    _state.store(OTAState::Downloading);
    publishProgress(0.0f, "Update found — preparing download...", false, false);
    _silentCheck.store(false);

    // --- Step 5: Snapshot config manifest: Active → Previous before download ---
    _configManager->getManifest().snapshotActiveToPrevious();
    _configManager->getManifest().save();
    ESP_LOGI(TAG, "Config manifest: Active → Previous snapshot saved");

    // --- Step 6: Initialize the verifier (if public key configured) ---
    MbedTLSSignatureVerifier verifier;
    bool verifierReady = false;

    if (cfg.otaPublicKey != nullptr) {
        _state.store(OTAState::Verifying);
        if (!verifier.begin(cfg.otaPublicKey)) {
            ESP_LOGE(TAG, "Failed to initialize MbedTLS verifier with public key");
            publishProgress(0.0f, "Verifier initialization failed", true, false);
            _state.store(OTAState::Error);
            _lastOtaError.store("Verifier initialization failed");
            failMaintenanceBoot_(OtaBootOutcome::Failed, -1, "Verifier initialization failed");
            return;
        }
        verifierReady = true;
        ESP_LOGI(TAG, "Verifier initialized with public key");
        _state.store(OTAState::Downloading);
    }

    // --- Step 7: Create FrameworkSecureClient on the heap ---
    std::unique_ptr<FrameworkSecureClient> client(new (std::nothrow) FrameworkSecureClient());
    if (!client) {
        ESP_LOGE(TAG, "Failed to allocate FrameworkSecureClient on heap");
        publishProgress(0.0f, "Memory allocation failed", true, false);
        _state.store(OTAState::Error);
        _lastOtaError.store("FrameworkSecureClient heap allocation failed");
        failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                             "FrameworkSecureClient heap allocation failed");
        return;
    }
    // Use ESP-IDF root CA bundle for TLS certificate validation.
    // This protects the optional otaToken bearer token from MitM exposure.
    client->useDefaultCertBundle();
    ESP_LOGI(TAG, "FrameworkSecureClient allocated on heap");

    // --- Step 8: Create OTADownloadEngine and configure ---
    OTADownloadEngine engine;
    engine.setDeviceIdentity(deviceAppNameBuf, BUILD_VERSION);
    if (verifierReady) {
        engine.setVerifier(&verifier);
    }

    // Set progress callback to forward to EventBus
    // Download progress maps to 2%-100% range (0%-2% covers manifest/sig phases)
    engine.setProgressCallback([](void* ctx, size_t bytesWritten, size_t totalSize) {
        auto* self = static_cast<OTAUpdateManager*>(ctx);
        float rawProgress = (totalSize > 0)
            ? static_cast<float>(bytesWritten) / static_cast<float>(totalSize)
            : 0.0f;
        float progress = 0.02f + (rawProgress * 0.98f); // 2% .. 100%
        self->publishProgress(progress, "Downloading firmware...", false, false);
    }, this);
    engine.setPreCommitCallback(&OTAUpdateManager::onPreCommitHook_, this);
    ESP_LOGI(TAG, "Download engine configured");

    // --- Step 9: Fetch signature file using manifest asset URL ---
    uint8_t sigBuf[512];
    size_t sigLen = 0;
    std::string token = cfg.otaToken ? cfg.otaToken : "";

    if (resolved.signatureUrl[0] != '\0') {
        std::string sigUrlStr(resolved.signatureUrl);
        sigLen = engine.fetchSignature(*client, sigUrlStr, token, sigBuf, sizeof(sigBuf));
        if (sigLen == 0 && cfg.otaPublicKey != nullptr) {
            ESP_LOGE(TAG, "SECURITY ABORT: Signature fetch returned 0 bytes — refusing update");
            publishProgress(0.0f, "Signature fetch failed — update rejected", true, false);
            _state.store(OTAState::Error);
            _lastOtaError.store("Signature empty — update rejected (fail-closed)");
            failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                                 "Signature empty — update rejected (fail-closed)");
            return;
        } else if (sigLen > 0) {
            ESP_LOGI(TAG, "Fetched firmware signature: %u bytes", (unsigned)sigLen);
        }
    } else if (cfg.otaPublicKey != nullptr) {
        ESP_LOGE(TAG, "SECURITY ABORT: No signature URL in manifest but otaPublicKey is configured — refusing unsigned firmware");
        publishProgress(0.0f, "Missing signature URL — update rejected", true, false);
        _state.store(OTAState::Error);
        _lastOtaError.store("No signature URL in manifest — update rejected (fail-closed)");
        failMaintenanceBoot_(OtaBootOutcome::Failed, -1,
                             "No signature URL in manifest — update rejected (fail-closed)");
        return;
    }

    publishProgress(0.02f, "Downloading firmware...", false, false);

    // --- Step 10: Download and flash firmware using manifest asset URL ---
    // Set expected version for pre-flash binary validation safety gate.
    // resolved.channelVersion contains the SemVer string (e.g. "v0.0.11-dev.14")
    // from the signed manifest. The engine strips the leading 'v' and
    // compares against the esp_app_desc_t.version field in the first chunk
    // of the downloaded binary before any flash writes occur.
    engine.setExpectedVersion(resolved.channelVersion);
    engine.setExpectedSize(resolved.size);
    engine.setExpectedSha256(resolved.sha256);

    std::string binUrlStr(resolved.firmwareUrl);

    // OTADownloadEngine::downloadAndFlash() registers/feeds/unregisters TWDT
    // strictly around the chunk-streaming loop (after Update.begin() and before
    // post-download verification / Update.end()), keeping blocking TLS handshakes
    // and redirects outside TWDT scope.
    OTAError result = engine.downloadAndFlash(*client, binUrlStr, token, sigBuf, sigLen);

    if (result != OTAError::None) {
        const char* errStr = engine.getLastErrorString();
        _lastOtaError.store(errStr);
        ESP_LOGE(TAG, "OTA download failed: %s", errStr);
        AUDIT("ota", "pipeline_failed", nullptr, errStr);
        publishProgress(0.0f, errStr, true, false);
        _state.store(OTAState::Error);
        failMaintenanceBoot_(OtaBootOutcome::Failed, -1, errStr);
        return;
    }

    ESP_LOGI(TAG, "Firmware downloaded and verified successfully");

    // --- Step 11: Persist channel + Finalize ---
    bool saveLastChecked = false;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (strcmp(_lastCheckedChannel, channelBuf) != 0) {
            strlcpy(_lastCheckedChannel, channelBuf, sizeof(_lastCheckedChannel));
            saveLastChecked = true;
        }
    }
    if (saveLastChecked && _configManager != nullptr) {
        _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
    }
    clearUnackedBootError_();
    _state.store(OTAState::Complete);
    publishProgress(1.0f, "Update complete — rebooting...", true, true);
    ESP_LOGI(TAG, "OTA update complete — rebooting in 2 seconds");
    AUDIT_SYNC("ota", "pipeline_complete", nullptr, "rebooting");

    // SAFETY: OTADownloadEngine::downloadAndFlash() already deregistered TWDT
    // before returning. Do not subscribe to TWDT around this post-OTA delay.
    delay(2000);  // Allow event propagation and display update

    if (_preRebootHook) {
        ESP_LOGI(TAG, "Executing pre-reboot hook before restart");
        _preRebootHook(_preRebootHookCtx);
    }

    ESP_LOGI(TAG, "OTA task stack high-water mark: %u bytes free",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr) * sizeof(StackType_t)));

    esp_restart();
}

/**
 * @brief Publish an OTA progress event to the EventBus.
 *
 * Creates an OTAProgressEvent on the stack and dispatches it via the
 * Application's EventBus on the "ota.progress" topic. The struct is
 * layout-compatible with OTAProgressPayload in u8g2DisplayModule.
 */
void OTAUpdateManager::publishProgress(float progress, const char* status,
                                        bool complete, bool success) {
    _lastProgress.store(progress, std::memory_order_relaxed);

    const char* safeStatus = (status != nullptr) ? status : "";
    uint32_t nowMs = static_cast<uint32_t>(millis());

    const OTAProgressEvent* payloadPtr = nullptr;
    EventBus* bus = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        bool shouldPublish = complete ||
                             !_hasPublishedProgress ||
                             (strcmp(safeStatus, _lastPublishedStatus) != 0) ||
                             (fabsf(progress - _lastPublishedProgress) >= 0.02f) ||
                             ((nowMs - _lastProgressPublishMs) >= 250u);
        if (!shouldPublish) {
            return;
        }

        if (complete) {
            OTAProgressEvent& slot = _terminalProgressRing[_terminalRingHead];
            slot.progress = progress;
            slot.status   = status;
            slot.complete = true;
            slot.success  = success;
            _terminalRingHead = (_terminalRingHead + 1) % OTA_TERMINAL_RING_SIZE;

            // Reset _hasPublishedProgress so the next cycle's initial 0% event always publishes.
            _hasPublishedProgress  = false;
            _lastTerminalPublished = true;
            _lastTerminalSuccess   = success;
            _lastPublishedProgress = progress;
            _lastProgressPublishMs = nowMs;
            strlcpy(_lastPublishedStatus, safeStatus, sizeof(_lastPublishedStatus));
            payloadPtr = &slot;
        } else {
            OTAProgressEvent& slot = _progressRing[_progressRingHead];
            slot.progress = progress;
            slot.status   = status;
            slot.complete = false;
            slot.success  = false;
            _progressRingHead = (_progressRingHead + 1) % OTA_PROGRESS_RING_SIZE;

            _hasPublishedProgress  = true;
            _lastTerminalPublished = false;
            _lastTerminalSuccess   = false;
            _lastPublishedProgress = progress;
            _lastProgressPublishMs = nowMs;
            strlcpy(_lastPublishedStatus, safeStatus, sizeof(_lastPublishedStatus));
            payloadPtr = &slot;
        }
        bus = _eventBus;
    }

    if (bus != nullptr && payloadPtr != nullptr) {
        bus->publish(ApplicationEvents::OTA_PROGRESS, payloadPtr);
    }
    ESP_LOGD(TAG, "OTA progress: %.1f%% — %s (complete=%d, success=%d)",
             progress * 100.0f, safeStatus, complete, success);
}

bool OTAUpdateManager::isWifiConnected_() const {
#ifdef UNIT_TEST
    if (_wifiOverrideEnabledForTesting) {
        return _wifiOverrideConnectedForTesting;
    }
#endif
    return WiFi.status() == WL_CONNECTED;
}

void OTAUpdateManager::populateMaintenanceStatus_(JsonObject& obj, uint32_t nowMs) const {
    const OtaBootState::LatchedState& boot = OtaBootState::latchEarly();
    const bool isMaint = boot.isOtaMaintenance();
    const char* intentStr = "none";
    uint32_t remainingSec = 0;

    if (isMaint) {
        if (boot.intent == OtaBootIntent::PullUpdate) {
            intentStr = "pull";
        } else if (boot.intent == OtaBootIntent::UploadWindow) {
            intentStr = "upload";
            uint32_t entered = _maintBootEnteredMs.load();
            int32_t elapsed = static_cast<int32_t>(nowMs - entered);
            uint32_t remainingMs = OTA_MAINT_UPLOAD_WINDOW_MS;
            if (elapsed > 0) {
                remainingMs = (static_cast<uint32_t>(elapsed) >= OTA_MAINT_UPLOAD_WINDOW_MS)
                                ? 0u
                                : (OTA_MAINT_UPLOAD_WINDOW_MS - static_cast<uint32_t>(elapsed));
            }
            remainingSec = (remainingMs > 0u) ? ((remainingMs + 999u) / 1000u) : 0u;
        }
    }

    obj["otaMaintenanceMode"]       = isMaint;
    obj["otaBootIntent"]            = intentStr;
    obj["uploadWindowRemainingSec"] = remainingSec;
}

static const char* otaBootOutcomeToString_(uint8_t rawOutcome) {
    switch (static_cast<OtaBootOutcome>(rawOutcome)) {
        case OtaBootOutcome::Failed:        return "failed";
        case OtaBootOutcome::WifiTimeout:   return "wifi_timeout";
        case OtaBootOutcome::UploadTimeout: return "upload_timeout";
        case OtaBootOutcome::None:
        default:                            return "none";
    }
}

void OTAUpdateManager::clearUnackedBootError_() {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    _hasUnackedBootError.store(false);
    _lastBootOutcome.store(static_cast<uint8_t>(OtaBootOutcome::None));
}

void OTAUpdateManager::populateErrorStatus_(JsonObject& obj) const {
    const char* lastOtaErr = _lastOtaError.load();
    bool hasBootErr = false;
    uint8_t bootOutcome = static_cast<uint8_t>(OtaBootOutcome::None);
    char bootErrCopy[sizeof(_lastBootErrorMsg)] = "";
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (_hasUnackedBootError.load() && _lastBootErrorMsg[0] != '\0') {
            hasBootErr = true;
            bootOutcome = _lastBootOutcome.load();
            strlcpy(bootErrCopy, _lastBootErrorMsg, sizeof(bootErrCopy));
        }
    }
    if (hasBootErr) {
        obj["lastBootError"]   = static_cast<const char*>(bootErrCopy);
        obj["lastBootOutcome"] = otaBootOutcomeToString_(bootOutcome);
    }
    if (lastOtaErr != nullptr) {
        obj["lastError"] = lastOtaErr;
    } else if (hasBootErr) {
        obj["lastError"] = static_cast<const char*>(bootErrCopy);
    }
}

void OTAUpdateManager::failMaintenanceBoot_(OtaBootOutcome outcome, int16_t errorCode, const char* msg) {
    const char* safeMsg = (msg != nullptr && msg[0] != '\0') ? msg : "OTA maintenance boot failed";
    ESP_LOGE(TAG, "OTA Maintenance Boot failing back to Normal (outcome=%u, code=%d): %s",
             static_cast<unsigned>(outcome), static_cast<int>(errorCode), safeMsg);
    OtaBootState::writeResult(outcome, errorCode, safeMsg);
    AUDIT_SYNC("ota", "maintenance_boot_failed", nullptr, safeMsg);
#ifdef ESP_PLATFORM
    delay(150);
#endif
    if (_preRebootHook) {
        _preRebootHook(_preRebootHookCtx);
    }
    esp_restart();
}

// ---------------------------------------------------------------------------
// Manifest Fetcher + Signature Verification (WO2)
// ---------------------------------------------------------------------------

/**
 * @brief Download a raw file via HTTPS into a caller-supplied buffer.
 *
 * Uses the CA-pinned → insecure fallback pattern used throughout the OTA
 * pipeline: try with the OTA root CA bundle first; if the TLS handshake
 * fails, create a fresh WiFiClientSecure in insecure mode and retry.
 * The firmware/manifest signature is the real trust anchor, not transport.
 *
 * @param url     Null-terminated HTTPS URL to fetch.
 * @param token   Optional Bearer token (empty string = no auth header).
 * @param buf     Destination buffer (must be large enough for the payload).
 * @param bufSize Size of the destination buffer.
 * @param outLen  [out] Number of bytes written into buf on success.
 * @return true on success, false on any network or sizing error.
 */
static bool downloadRawFile_(const char* url, const char* token, const char* userAgent,
                             char* buf, size_t bufSize, size_t& outLen) {
    std::string currentUrl = url;
    String initialHost = OTADownloadEngine::extractHost(url);
    const char* ua = (userAgent != nullptr && userAgent[0] != '\0') ? userAgent : "ESP32-http-Update";

    // Lifetime invariant: HTTPClient holds a raw non-owning NetworkClient* (_client)
    // and calls _client->stop() in ~HTTPClient(). HTTPClient::end() does not clear
    // _client when connected() is already false (e.g. HTTP/1.0 Connection: close or
    // failed TLS handshake). Declare `client` before `http` and reset `http` before
    // every `client.reset(...)` so ~HTTPClient() never dereferences a freed client.
    std::unique_ptr<FrameworkSecureClient> client;
    std::optional<HTTPClient> http;
    int httpCode = 0;

    for (int hop = 0; hop < 5; hop++) {
        http.reset();
        client.reset(new (std::nothrow) FrameworkSecureClient());
        if (!client) {
            ESP_LOGE(TAG, "downloadRawFile_: FrameworkSecureClient allocation failed");
            return false;
        }
        client->setCACert(OTA_CA_BUNDLE);

        http.emplace();
        http->setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

        if (!http->begin(*client, String(currentUrl.c_str()))) {
            ESP_LOGE(TAG, "downloadRawFile_: HTTPClient.begin() failed");
            return false;
        }

        http->useHTTP10(true);
        http->setTimeout(8000);
        http->setUserAgent(ua);
        http->addHeader("Accept", "application/octet-stream");
        String currentHost = OTADownloadEngine::extractHost(currentUrl);
        if (token[0] != '\0' && currentHost.length() > 0 && currentHost == initialHost) {
            http->addHeader("Authorization", String((std::string("Bearer ") + token).c_str()));
        }

        httpCode = http->GET();

        if (httpCode < 0) {
            char errBuf[100];
            int tlsErr = client->lastError(errBuf, sizeof(errBuf));
            // Check if it's a TLS certificate error (mbedtls errors <= -0x2000 are crypto/x509/ssl)
            if (tlsErr > -0x2000) {
                ESP_LOGE(TAG, "downloadRawFile_: Transport failed (err=%d, tlsErr=-0x%04x)", httpCode, -tlsErr);
                http->end();
                return false;
            }

            ESP_LOGW(TAG, "downloadRawFile_: CA-pinned fetch failed (tlsErr=-0x%04x) — retrying with CA bundle", -tlsErr);
            http->end();
            http.reset();

            client.reset(new (std::nothrow) FrameworkSecureClient());
            if (!client) return false;

            client->useDefaultCertBundle();

            http.emplace();
            http->setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

            if (!http->begin(*client, String(currentUrl.c_str()))) {
                return false;
            }
            http->useHTTP10(true);
            http->setTimeout(8000);
            http->setUserAgent(ua);
            http->addHeader("Accept", "application/octet-stream");
            if (token[0] != '\0' && currentHost.length() > 0 && currentHost == initialHost) {
                http->addHeader("Authorization", String((std::string("Bearer ") + token).c_str()));
            }
            httpCode = http->GET();
        }

        if (httpCode == HTTP_CODE_MOVED_PERMANENTLY || httpCode == HTTP_CODE_FOUND ||
            httpCode == HTTP_CODE_TEMPORARY_REDIRECT || httpCode == HTTP_CODE_PERMANENT_REDIRECT) {
            String newUrl = http->getLocation();
            http->end();
            if (newUrl.length() == 0) return false;
            currentUrl = newUrl.c_str();
            continue;
        }
        break;
    }

    if (httpCode != 200) {
        ESP_LOGE(TAG, "downloadRawFile_: HTTP %d — url=%s", httpCode, currentUrl.c_str());
        if (http) http->end();
        return false;
    }

    int payloadLen = http->getSize();
    if (payloadLen <= 0 || static_cast<size_t>(payloadLen) >= bufSize) {
        ESP_LOGE(TAG, "downloadRawFile_: payload size invalid: %d (bufSize=%u)", payloadLen, (unsigned)bufSize);
        http->end();
        return false;
    }

    WiFiClient* stream = http->getStreamPtr();
    if (stream == nullptr) {
        ESP_LOGE(TAG, "downloadRawFile_: null stream pointer");
        http->end();
        return false;
    }

    size_t totalRead = 0;
    uint32_t lastActivityMs = static_cast<uint32_t>(millis());
    while (totalRead < static_cast<size_t>(payloadLen) &&
           (static_cast<uint32_t>(millis()) - lastActivityMs) < 8000u) {
        if (stream->available()) {
            size_t remaining = static_cast<size_t>(payloadLen) - totalRead;
            size_t avail = static_cast<size_t>(stream->available());
            size_t toRead = (avail < remaining) ? avail : remaining;
            size_t got = stream->readBytes(buf + totalRead, toRead);
            if (got > 0) {
                totalRead += got;
                lastActivityMs = static_cast<uint32_t>(millis());
            } else if (!http->connected()) {
                break;
            } else {
                delay(1);
            }
        } else if (!http->connected()) {
            break;
        } else {
            delay(1);
        }
    }
    http->end();

    if (totalRead != static_cast<size_t>(payloadLen)) {
        ESP_LOGE(TAG, "downloadRawFile_: incomplete read (%u of %d bytes) — url=%s",
                 static_cast<unsigned>(totalRead), payloadLen, url);
        return false;
    }

    buf[totalRead] = '\0';
    outLen = totalRead;
    ESP_LOGI(TAG, "downloadRawFile_: fetched %u bytes from %s", static_cast<unsigned>(totalRead), url);
    return true;
}

/**
 * @brief Fetch manifest.json + manifest.json.sig, verify signature, and parse.
 *
 * Implements the URL fallback mechanism:
 *   1. If _learnedManifestUrl is non-empty, try it first.
 *   2. Fall back to the compiled-in URL (_config->otaManifestUrl).
 *
 * For each URL attempt:
 *   a. Download manifest.json into a static 4096-byte buffer.
 *   b. Download manifest.json.sig into a 256-byte signature buffer
 *      (URL = manifest URL + ".sig").
 *   c. Verify the signature using MbedTLSSignatureVerifier:
 *      begin(publicKey), update(manifest bytes), verify(sig bytes).
 *   d. On pass → parseManifest() → return true.
 *   e. On fail → log warning, try next URL.
 *
 * After successful verification: if manifest.manifestUrl differs from
 * the current _learnedManifestUrl, update and persist via config save.
 */
bool OTAUpdateManager::fetchAndVerifyManifest_(OTAManifest& manifest, const char** outError) {
    if (outError != nullptr) {
        *outError = nullptr;
    }
    const FrameworkConfig& cfg = *_config;
    const char* token = cfg.otaToken ? cfg.otaToken : "";

    // Snapshot metadata under _stateMutex before blocking HTTP/TLS calls.
    char learnedUrlBuf[sizeof(_learnedManifestUrl)];
    char deviceAppNameBuf[sizeof(_deviceAppName)];
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        strlcpy(learnedUrlBuf, _learnedManifestUrl, sizeof(learnedUrlBuf));
        strlcpy(deviceAppNameBuf, _deviceAppName, sizeof(deviceAppNameBuf));
    }

    // --- Build URL attempt list (learned first, compiled-in second) ---
    const char* urls[2] = { nullptr, nullptr };
    int urlCount = 0;

    if (learnedUrlBuf[0] != '\0') {
        urls[urlCount++] = learnedUrlBuf;
    }
    if (cfg.otaManifestUrl != nullptr && cfg.otaManifestUrl[0] != '\0') {
        // Only add compiled-in URL if it differs from the learned URL
        if (urlCount == 0 || strcmp(urls[0], cfg.otaManifestUrl) != 0) {
            urls[urlCount++] = cfg.otaManifestUrl;
        }
    }

    if (urlCount == 0) {
        ESP_LOGE(TAG, "fetchAndVerifyManifest_: no manifest URLs configured");
        if (outError != nullptr) {
            *outError = "No manifest URL configured";
        } else {
            _state.store(OTAState::Error);
            _lastOtaError.store("No manifest URL configured");
            publishProgress(0.0f, "No manifest URL configured", true, false);
        }
        return false;
    }

    // Static buffer — only one OTA pipeline runs at a time (enforced by _state guard).
    // Saves stack headroom on the 16 KB OTA task.
    static char manifestBuf[4096];
    uint8_t sigBuf[257];  // 256-byte RSA-2048 sig + 1 for null terminator appended by downloadRawFile_()

    char userAgent[96];
    if (deviceAppNameBuf[0] != '\0') {
        snprintf(userAgent, sizeof(userAgent), "%s/%s (ESP32-http-Update)", deviceAppNameBuf, BUILD_VERSION);
    } else {
        strlcpy(userAgent, "ESP32-http-Update", sizeof(userAgent));
    }

    for (int i = 0; i < urlCount; ++i) {
        const char* manifestUrl = urls[i];
        bool isLearnedUrl = (i == 0 && learnedUrlBuf[0] != '\0');

        ESP_LOGI(TAG, "fetchAndVerifyManifest_: attempting URL %d/%d (%s) — %s",
                 i + 1, urlCount, isLearnedUrl ? "learned" : "compiled-in", manifestUrl);

        // --- (a) Download manifest.json ---
        size_t manifestLen = 0;
        if (!downloadRawFile_(manifestUrl, token, userAgent, manifestBuf, sizeof(manifestBuf), manifestLen)) {
            ESP_LOGW(TAG, "fetchAndVerifyManifest_: manifest download failed for URL: %s", manifestUrl);
            continue;  // Try next URL
        }

        // --- (b) Download manifest.json.sig ---
        // Construct sig URL by appending ".sig" to the manifest URL
        char sigUrl[280];
        snprintf(sigUrl, sizeof(sigUrl), "%s.sig", manifestUrl);

        size_t sigLen = 0;
        if (!downloadRawFile_(sigUrl, token, userAgent, reinterpret_cast<char*>(sigBuf), sizeof(sigBuf), sigLen)) {
            ESP_LOGW(TAG, "fetchAndVerifyManifest_: signature download failed for URL: %s", sigUrl);
            if (cfg.otaPublicKey != nullptr) {
                // Signature is mandatory when a public key is configured
                continue;  // Try next URL
            }
            // If no public key configured, proceed without signature (unsigned mode)
        }

        // --- (c) Verify signature ---
        if (cfg.otaPublicKey != nullptr) {
            MbedTLSSignatureVerifier verifier;
            if (!verifier.begin(cfg.otaPublicKey)) {
                ESP_LOGE(TAG, "fetchAndVerifyManifest_: verifier init failed with public key");
                continue;  // Try next URL
            }
            verifier.update(reinterpret_cast<const uint8_t*>(manifestBuf), manifestLen);
            if (!verifier.verify(sigBuf, sigLen)) {
                ESP_LOGW(TAG, "fetchAndVerifyManifest_: SIGNATURE VERIFICATION FAILED for URL: %s "
                              "— manifest is untrusted", manifestUrl);
                continue;  // Try next URL
            }
            ESP_LOGI(TAG, "fetchAndVerifyManifest_: signature verified successfully");
        } else {
#ifndef OTA_ALLOW_UNSIGNED
            ESP_LOGE(TAG, "fetchAndVerifyManifest_: SECURITY ABORT: otaPublicKey missing and unsigned OTA is disabled");
            continue;
#else
            ESP_LOGW(TAG, "fetchAndVerifyManifest_: no otaPublicKey configured — skipping signature verification");
#endif
        }

        // --- (d) Parse manifest ---
        memset(&manifest, 0, sizeof(manifest));
        if (!parseManifest(manifestBuf, manifestLen, manifest)) {
            ESP_LOGE(TAG, "fetchAndVerifyManifest_: manifest parse failed for URL: %s", manifestUrl);
            continue;  // Try next URL
        }

        ESP_LOGI(TAG, "fetchAndVerifyManifest_: manifest parsed — version=%d, channels=%d",
                 manifest.manifestVersion, manifest.channelCount);

        // --- Log fallback if learned URL failed but compiled-in succeeded ---
        if (i > 0 && learnedUrlBuf[0] != '\0') {
            ESP_LOGW(TAG, "fetchAndVerifyManifest_: learned URL failed, fell back to compiled-in URL");
        }

        // --- Update learned URL if manifest contains a new manifestUrl ---
        bool learnedUrlChanged = false;
        if (manifest.manifestUrl[0] != '\0') {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            if (strcmp(manifest.manifestUrl, _learnedManifestUrl) != 0) {
                ESP_LOGI(TAG, "fetchAndVerifyManifest_: updating learned URL '%s' → '%s'",
                         _learnedManifestUrl, manifest.manifestUrl);
                strlcpy(_learnedManifestUrl, manifest.manifestUrl, sizeof(_learnedManifestUrl));
                learnedUrlChanged = true;
            }
        }
        if (learnedUrlChanged && _configManager != nullptr) {
            // Persist the updated learned URL via config save (outside _stateMutex)
            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
            ESP_LOGI(TAG, "fetchAndVerifyManifest_: persisted updated learned manifest URL");
        }

        return true;  // Success!
    }

    // --- All URLs exhausted — fail-closed ---
    ESP_LOGE(TAG, "fetchAndVerifyManifest_: all manifest URL attempts exhausted — aborting");
    if (outError != nullptr) {
        *outError = "Manifest fetch/verify failed for all URLs";
    } else {
        _state.store(OTAState::Error);
        _lastOtaError.store("Manifest fetch/verify failed for all URLs");
        publishProgress(0.0f, "Manifest fetch failed", true, false);
    }
    return false;

}



/**
 * @brief Get the current OTA state machine state.
 */
OTAState OTAUpdateManager::getState() const {
    return _state.load();
}

/**
 * @brief Get the last OTA error string.
 */
const char* OTAUpdateManager::getLastOtaError() const {
    const char* err = _lastOtaError.load();
    if (err != nullptr) {
        return err;
    }
    if (_hasUnackedBootError.load()) {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (_hasUnackedBootError.load() && _lastBootErrorMsg[0] != '\0') {
            return _lastBootErrorMsg;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Legacy Direct-Upload API (preserved for web upload route)
// ---------------------------------------------------------------------------

/**
 * @brief Initiates the OTA update process with size and MD5 validation.
 *
 * Used by the web server's direct firmware upload route. On native builds,
 * always returns false.
 */
bool OTAUpdateManager::beginUpdate(size_t size, const char* expectedMD5) {
    ESP_LOGI(TAG, "Beginning OTA update: size=%u, MD5=%s",
             (unsigned)size, expectedMD5 ? expectedMD5 : "(none)");
    // --- Step 1: Initialize the Update library ---
    // Ensure no screenshots or other deep stack jobs are mid-flight.
    DeepStackExecutor::awaitAllIdle();

    if (!Update.begin(size)) {
        ESP_LOGE(TAG, "Update.begin() failed for size %u", (unsigned)size);
        return false;
    }

    // --- Step 2: Set the expected MD5 hash ---
    // The Update library will automatically hash the written data
    // and compare it to this string when Update.end() is called.
    if (expectedMD5 != nullptr) {
        Update.setMD5(expectedMD5);
    }

    _expectedSize = size;
    return true;
}

/**
 * @brief Writes data from the provided stream directly into the OTA partition.
 */
size_t OTAUpdateManager::writeStream(Stream& dataStream) {
    size_t written = Update.writeStream(dataStream);
    ESP_LOGD(TAG, "writeStream: %u bytes written", (unsigned)written);
    return written;
}

/**
 * @brief Finalizes the OTA update. Checks that total bytes and MD5 match.
 */
bool OTAUpdateManager::endUpdate() {
    if (!recordPredecessorSnapshot()) {
        ESP_LOGW(TAG, "Direct upload pre-commit: failed to record rollback predecessor snapshot");
    }
    if (Update.end()) {
        ESP_LOGI(TAG, "OTA update finalized successfully");
        return true;
    }
    ESP_LOGE(TAG, "OTA update finalization failed");
    return false;
}

/**
 * @brief Blesses the current running firmware by cancelling auto-rollback.
 */
void OTAUpdateManager::markAppValid() {
    if (OtaBootState::latchEarly().isOtaMaintenance()) {
        ESP_LOGI(TAG, "OTA Maintenance Boot: skipping markAppValid() (app blessing reserved for Normal boot)");
        return;
    }
    ESP_LOGI(TAG, "Marking firmware as valid (blessing app)");
    if (!checkSecurityVersion()) {
        ESP_LOGE(TAG, "Security version check failed — refusing to bless firmware, triggering rollback");
        rollbackFirmware(true);
        return;
    }
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    esp_ota_mark_app_valid_cancel_rollback();
#endif
    // Snapshot config manifest: Active → Golden after firmware blessing
    if (_configManager != nullptr) {
        _configManager->getManifest().snapshotActiveToGolden();
        _configManager->getManifest().save();
        ESP_LOGI(TAG, "Config manifest: Active → Golden snapshot saved (firmware blessed)");
    }
}

void OTAUpdateManager::setPreRebootHook(PreRebootHook hook, void* ctx) {
    _preRebootHook = hook;
    _preRebootHookCtx = ctx;
}

void OTAUpdateManager::setDeferralCheck(DeferralCheckFn cb, void* ctx) {
    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
    _deferralCheck    = cb;
    _deferralCheckCtx = ctx;
    _deferralLogged   = false;
}

uint32_t OTAUpdateManager::getStoredSecurityVersion() const {
    Preferences prefs;
    if (!prefs.begin("ota_security", true)) {
        return 0;
    }
    uint32_t stored = prefs.getUInt("sec_ver", 0);
    prefs.end();
    return stored;
}

bool OTAUpdateManager::isValidChannel(const char* ch) {
    if (ch == nullptr) return false;
    return strcmp(ch, "stable") == 0 ||
           strcmp(ch, "beta") == 0 ||
           strcmp(ch, "rc") == 0 ||
           strcmp(ch, "dev") == 0;
}

/**
 * @brief Check and update the NVS security version counter.
 *
 * Compares the compile-time SECURITY_VERSION macro against the value
 * stored in NVS under the "ota_security" namespace. If the compiled
 * version is higher, it updates the stored value. If lower, fails closed.
 */
bool OTAUpdateManager::checkSecurityVersion() {
    Preferences prefs;
    if (!prefs.begin("ota_security", false)) {
        ESP_LOGE(TAG, "Failed to open ota_security NVS namespace");
        return false;
    }
    uint32_t stored = prefs.getUInt("sec_ver", 0);

    if (static_cast<uint32_t>(SECURITY_VERSION) < stored) {
        ESP_LOGE(TAG, "SECURITY ABORT: Compiled SECURITY_VERSION (%u) < stored (%u) — rolling back",
                 static_cast<unsigned>(SECURITY_VERSION), static_cast<unsigned>(stored));
        AUDIT_SYNC("ota", "security_version_rollback", nullptr, "rolling_back");
        prefs.end();
        return false;
    }

    if (static_cast<uint32_t>(SECURITY_VERSION) > stored) {
        prefs.putUInt("sec_ver", SECURITY_VERSION);
        ESP_LOGI(TAG, "Security version updated: %u → %u",
                 static_cast<unsigned>(stored), static_cast<unsigned>(SECURITY_VERSION));
    } else {
        ESP_LOGD(TAG, "Security version OK: stored=%u compiled=%u",
                 static_cast<unsigned>(stored), static_cast<unsigned>(SECURITY_VERSION));
    }
    prefs.end();
    return true;
}

static constexpr const char* kOtaRollbackNvsNamespace = "ota_rollback";

static const char* rollbackCheckErrorMessage_(RollbackCheckError err) {
    switch (err) {
        case RollbackCheckError::None:
            return nullptr;
        case RollbackCheckError::NoTargetPartition:
            return "No inactive OTA partition available";
        case RollbackCheckError::InvalidTargetImage:
            return "Target rollback partition has no valid bootable image";
        case RollbackCheckError::NoPredecessorRecord:
            return "No verified predecessor firmware record for rollback";
        case RollbackCheckError::ProjectMismatch:
            return "Rollback target project name does not match running firmware";
        case RollbackCheckError::SecurityVersionRegression:
            return "Rollback blocked: target security version is below stored minimum";
        case RollbackCheckError::PredecessorShaMismatch:
            return "Rollback blocked: target partition does not match recorded predecessor";
    }
    return "Rollback validation failed";
}

RollbackCheckError OTAUpdateManager::evaluateRollbackEligibility(const RollbackCandidate& candidate,
                                                                   bool securityBypass) {
    if (!candidate.hasTargetPartition) {
        return RollbackCheckError::NoTargetPartition;
    }
    if (!candidate.targetAppDescValid ||
        !candidate.targetHeaderMagicValid ||
        !candidate.targetImageVerified) {
        return RollbackCheckError::InvalidTargetImage;
    }
    if (securityBypass) {
        return RollbackCheckError::None;
    }
    if (!candidate.hasPredecessorRecord) {
        return RollbackCheckError::NoPredecessorRecord;
    }
    if (candidate.hasRunningProjectName && candidate.runningProjectName[0] != '\0') {
        if (strncmp(candidate.targetProjectName, candidate.runningProjectName,
                    sizeof(candidate.targetProjectName)) != 0) {
            return RollbackCheckError::ProjectMismatch;
        }
    }
    if (candidate.recordedProjectName[0] != '\0') {
        if (strncmp(candidate.targetProjectName, candidate.recordedProjectName,
                    sizeof(candidate.targetProjectName)) != 0) {
            return RollbackCheckError::ProjectMismatch;
        }
    }
    if (candidate.targetSecureVersion > 0) {
        if (candidate.targetSecureVersion < candidate.storedSecurityVersion) {
            return RollbackCheckError::SecurityVersionRegression;
        }
    } else if (candidate.storedSecurityVersion > 0) {
        if (!candidate.hasRecordedSecurityVersion ||
            candidate.recordedSecurityVersion < candidate.storedSecurityVersion) {
            return RollbackCheckError::SecurityVersionRegression;
        }
    }
    if (!candidate.hasTargetSha256 ||
        memcmp(candidate.targetSha256, candidate.recordedSha256, sizeof(candidate.targetSha256)) != 0) {
        return RollbackCheckError::PredecessorShaMismatch;
    }
    return RollbackCheckError::None;
}

bool OTAUpdateManager::recordPredecessorSnapshot() const {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running == nullptr) {
        ESP_LOGW(TAG, "recordPredecessorSnapshot: no running partition");
        return false;
    }

    uint8_t sha256[32] = {};
    if (esp_partition_get_sha256(running, sha256) != ESP_OK) {
        ESP_LOGW(TAG, "recordPredecessorSnapshot: esp_partition_get_sha256 failed");
        return false;
    }

    esp_app_desc_t desc{};
    if (esp_ota_get_partition_description(running, &desc) != ESP_OK) {
        ESP_LOGW(TAG, "recordPredecessorSnapshot: esp_ota_get_partition_description failed");
        return false;
    }

    char projectName[sizeof(desc.project_name) + 1] = {};
    memcpy(projectName, desc.project_name, sizeof(desc.project_name));
    char version[sizeof(desc.version) + 1] = {};
    memcpy(version, desc.version, sizeof(desc.version));

    Preferences prefs;
    if (!prefs.begin(kOtaRollbackNvsNamespace, false)) {
        ESP_LOGW(TAG, "recordPredecessorSnapshot: failed to open '%s' NVS namespace",
                 kOtaRollbackNvsNamespace);
        return false;
    }

    // Invalidate any prior snapshot before overwriting individual fields so a partial
    // write or power loss can never leave "valid"=1 with mixed fields from two snapshots.
    if (prefs.isKey("valid")) {
        prefs.remove("valid");
    }

    bool ok = true;
    ok = (prefs.putBytes("sha256", sha256, sizeof(sha256)) == sizeof(sha256)) && ok;
    size_t projWritten = prefs.putString("proj", projectName);
    if (projectName[0] != '\0') {
        ok = (projWritten > 0) && ok;
    }
    size_t verWritten = prefs.putString("ver", version);
    if (version[0] != '\0') {
        ok = (verWritten > 0) && ok;
    }
    ok = (prefs.putUInt("sec_ver", static_cast<uint32_t>(SECURITY_VERSION)) == sizeof(uint32_t)) && ok;
    // Write "valid" last so a partial write never marks an incomplete record valid.
    ok = (prefs.putUInt("valid", 1u) == sizeof(uint32_t)) && ok;
    prefs.end();

    if (!ok) {
        ESP_LOGW(TAG, "recordPredecessorSnapshot: failed to write one or more NVS keys");
        return false;
    }

    ESP_LOGI(TAG, "Recorded rollback predecessor snapshot (proj='%s', ver='%s', sec_ver=%u)",
             projectName, version, static_cast<unsigned>(SECURITY_VERSION));
    return true;
}

void OTAUpdateManager::onPreCommitHook_(void* ctx) {
    auto* self = static_cast<OTAUpdateManager*>(ctx);
    if (self == nullptr) {
        return;
    }
    if (!self->recordPredecessorSnapshot()) {
        ESP_LOGW(TAG, "Pull-OTA pre-commit: failed to record rollback predecessor snapshot");
    }
}

void OTAUpdateManager::abortAndScrubInactiveSlot_() {
    Update.abort();
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    if (next != nullptr && next->size >= 4096u) {
        esp_err_t err = esp_partition_erase_range(next, 0, 4096u);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "abortAndScrubInactiveSlot_: failed to erase first sector of '%s' (%d)",
                     next->label ? next->label : "unknown", static_cast<int>(err));
        }
    }
}

const esp_partition_t* OTAUpdateManager::gatherRollbackCandidate_(RollbackCandidate& candidate) const {
    candidate = RollbackCandidate{};

    const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(nullptr);
    if (updatePartition == nullptr) {
        return nullptr;
    }
    candidate.hasTargetPartition = true;

    esp_app_desc_t targetDesc{};
    if (esp_ota_get_partition_description(updatePartition, &targetDesc) == ESP_OK &&
        targetDesc.magic_word == ESP_APP_DESC_MAGIC_WORD) {
        candidate.targetAppDescValid  = true;
        candidate.targetSecureVersion = targetDesc.secure_version;
        memcpy(candidate.targetProjectName, targetDesc.project_name, sizeof(targetDesc.project_name));
        candidate.targetProjectName[sizeof(candidate.targetProjectName) - 1] = '\0';
    }

    uint8_t firstByte = 0;
    if (esp_partition_read(updatePartition, 0, &firstByte, 1) == ESP_OK &&
        firstByte == ESP_IMAGE_HEADER_MAGIC) {
        candidate.targetHeaderMagicValid = true;
    }

    // ESP-IDF dereferences the metadata pointer unconditionally inside esp_image_verify().
    esp_partition_pos_t pos{};
    pos.offset = updatePartition->address;
    pos.size   = updatePartition->size;
    esp_image_metadata_t meta{};
    if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta) == ESP_OK) {
        candidate.targetImageVerified = true;
    }

    if (esp_partition_get_sha256(updatePartition, candidate.targetSha256) == ESP_OK) {
        candidate.hasTargetSha256 = true;
    }

    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running != nullptr) {
        esp_app_desc_t runningDesc{};
        if (esp_ota_get_partition_description(running, &runningDesc) == ESP_OK) {
            candidate.hasRunningProjectName = true;
            memcpy(candidate.runningProjectName, runningDesc.project_name, sizeof(runningDesc.project_name));
            candidate.runningProjectName[sizeof(candidate.runningProjectName) - 1] = '\0';
        }
    }

    candidate.storedSecurityVersion = getStoredSecurityVersion();

    Preferences prefs;
    if (prefs.begin(kOtaRollbackNvsNamespace, true)) {
        if (prefs.getUInt("valid", 0u) == 1u &&
            prefs.getBytesLength("sha256") == sizeof(candidate.recordedSha256) &&
            prefs.getBytes("sha256", candidate.recordedSha256, sizeof(candidate.recordedSha256)) == sizeof(candidate.recordedSha256)) {
            candidate.hasPredecessorRecord = true;
            prefs.getString("proj", candidate.recordedProjectName, sizeof(candidate.recordedProjectName));
            candidate.recordedProjectName[sizeof(candidate.recordedProjectName) - 1] = '\0';
            if (prefs.isKey("sec_ver")) {
                candidate.hasRecordedSecurityVersion = true;
                candidate.recordedSecurityVersion = prefs.getUInt("sec_ver", 0u);
            }
        }
        prefs.end();
    }

    return updatePartition;
}

bool OTAUpdateManager::canRollback() const {
    RollbackCandidate candidate{};
    (void)gatherRollbackCandidate_(candidate);
    return evaluateRollbackEligibility(candidate, false) == RollbackCheckError::None;
}

bool OTAUpdateManager::selectRollbackPartition(const char** errOut,
                                               uint16_t* httpStatusOut,
                                               bool securityBypass,
                                               const char** targetLabelOut) {
    if (errOut != nullptr) {
        *errOut = nullptr;
    }
    if (httpStatusOut != nullptr) {
        *httpStatusOut = 0;
    }
    if (targetLabelOut != nullptr) {
        *targetLabelOut = nullptr;
    }

    RollbackCandidate candidate{};
    const esp_partition_t* updatePartition = gatherRollbackCandidate_(candidate);
    RollbackCheckError checkErr = evaluateRollbackEligibility(candidate, securityBypass);
    if (checkErr != RollbackCheckError::None) {
        const char* msg = rollbackCheckErrorMessage_(checkErr);
        ESP_LOGE(TAG, "Rollback rejected (err=%u): %s",
                 static_cast<unsigned>(checkErr), msg ? msg : "unknown");
        if (errOut != nullptr) {
            *errOut = msg;
        }
        if (httpStatusOut != nullptr) {
            *httpStatusOut = 409;
        }
        return false;
    }

    const char* label = (updatePartition != nullptr && updatePartition->label != nullptr)
        ? updatePartition->label
        : "unknown";
    esp_err_t err = esp_ota_set_boot_partition(updatePartition);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Rollback failed: esp_ota_set_boot_partition('%s') failed (%d)",
                 label, static_cast<int>(err));
        if (errOut != nullptr) {
            *errOut = "Failed to set rollback boot partition";
        }
        if (httpStatusOut != nullptr) {
            *httpStatusOut = 500;
        }
        return false;
    }

    if (!securityBypass) {
        Preferences prefs;
        if (prefs.begin(kOtaRollbackNvsNamespace, false)) {
            if (!prefs.clear()) {
                ESP_LOGW(TAG, "Rollback succeeded, but failed to clear '%s' NVS namespace",
                         kOtaRollbackNvsNamespace);
            }
            prefs.end();
        } else {
            ESP_LOGW(TAG, "Rollback succeeded, but failed to open '%s' NVS namespace for clear",
                     kOtaRollbackNvsNamespace);
        }
    }

    if (targetLabelOut != nullptr) {
        *targetLabelOut = label;
    }
    return true;
}

void OTAUpdateManager::finishRollbackReboot_(const char* targetLabel) {
    AUDIT_SYNC("ota", "rollback", nullptr, (targetLabel != nullptr) ? targetLabel : "unknown");
    if (_preRebootHook) {
        ESP_LOGI(TAG, "Executing pre-reboot hook before rollback restart");
        _preRebootHook(_preRebootHookCtx);
    }
    delay(500);
    esp_restart();
}

/**
 * @brief Triggers a rollback to the previous firmware partition and reboots.
 */
bool OTAUpdateManager::rollbackFirmware(bool securityBypass) {
    ESP_LOGW(TAG, "Firmware rollback triggered (securityBypass=%d)", static_cast<int>(securityBypass));
    const char* targetLabel = nullptr;
    if (!selectRollbackPartition(nullptr, nullptr, securityBypass, &targetLabel)) {
        return false;
    }
    finishRollbackReboot_(targetLabel);
    return true;
}

// ---------------------------------------------------------------------------
// IWebContributor — REST API Routes
// ---------------------------------------------------------------------------

/**
 * @brief Register all REST API route handlers for OTA management.
 *
 * Routes:
 *   GET  /api/ota                          → status JSON
 *   POST /api/ota { "action": "rollback" } → trigger rollback
 *   POST /api/ota { "action": "markValid" }→ bless firmware
 *   POST /api/ota { "action": "checkGithub" } → check + perform update
 *   POST /api/ota { "action": "status" }   → current state + error
 */
// ---------------------------------------------------------------------------
// Signed Web Upload — POST /api/ota/upload (multipart: firmware + signature)
// ---------------------------------------------------------------------------

/**
 * @brief Per-chunk multipart handler for signed firmware uploads.
 *
 * ESPAsyncWebServer invokes this callback once per chunk for each multipart
 * field. The handler distinguishes between the "firmware" field (streamed
 * directly into the Update partition with verifier accumulation) and the
 * "signature" field (collected into uploadSigBuf_).
 *
 * Security contract (fail-closed):
 *   - If otaPublicKey is configured and no signature bytes arrive → 400.
 *   - If verify() returns false → 403, Update.abort() called.
 *   - If the binary header magic (0xE9) is wrong → 400, Update.abort().
 *
 * State is reset at index == 0 of the "firmware" field so that the handler
 * is safe across repeated upload attempts without a server restart.
 *
 * @param request  Incoming HTTP request context (used only for error responses).
 * @param filename Multipart field name ("firmware" or "signature").
 * @param index    Byte offset of this chunk within the field (0 = first chunk).
 * @param data     Pointer to this chunk's bytes.
 * @param len      Number of bytes in this chunk.
 * @param final    True when this is the last chunk for this field.
 */
static constexpr size_t kExpectedRsa2048SigLen = 256u;

esp_err_t OTAUpdateManager::handleSignedUpload(PsychicRequest* request,
                                           const String& filename,
                                           uint64_t index, uint8_t* data,
                                           size_t len, bool final) {
    if (_config == nullptr) {
        ESP_LOGE(TAG, "Upload: module not initialized (begin() not called)");
        return ESP_FAIL;
    }
    if (!OtaBootState::latchEarly().isOtaMaintenance()) {
        if (index == 0) {
            ESP_LOGW(TAG, "Upload rejected: POST /api/ota/upload requires OTA maintenance boot");
        }
        return ESP_FAIL;
    }
    const FrameworkConfig& cfg = *_config;

    // --- Identify field by file extension ---
    // NOTE: PsychicHTTP's MultipartProcessor passes the actual filename from
    // Content-Disposition (e.g. "firmware-esp32dev.bin"), NOT the form field
    // name ("firmware" / "signature"). Match on extension.
    const bool isSigField = filename.endsWith(".sig");
    const bool isBinField = filename.endsWith(".bin");

    String requestContentType;
    if (index == 0 && request != nullptr) {
        requestContentType = request->header("Content-Type");
    }

    // --- Concurrency guard & session initialization at start of new upload ---
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (index == 0 && _uploadAborted) {
            bool sameAbortedRequest = false;
            if (_uploadInProgress.load()) {
                // Synchronous abort while this request is still active — drain trailing parts.
                sameAbortedRequest = true;
            } else if (request != nullptr && request == _uploadActiveRequest) {
                // Post-timeout abort: verify this is the same request, not a new request
                // reusing the httpd task stack address (PsychicRequest is stack-allocated).
                if (_uploadSessionContentType[0] != '\0' && !requestContentType.isEmpty()) {
                    sameAbortedRequest = (strcmp(_uploadSessionContentType, requestContentType.c_str()) == 0);
                } else {
                    sameAbortedRequest = true;
                }
            } else if (request == nullptr && isSigField && _uploadBinSize > 0) {
                sameAbortedRequest = true;
            }
            if (sameAbortedRequest) {
                return ESP_OK; // Drain trailing parts without wiping _uploadBinSize / _uploadAborted / _uploadErrorMsg
            }
        }
        if (!_uploadInProgress.load() && !_uploadConflict.load() && index == 0) {
            OTAState currentState = _state.load();
            if (_workerBusy.load() || (currentState != OTAState::Idle && currentState != OTAState::Error)) {
                ESP_LOGW(TAG, "Upload rejected: OTA already in progress (state=%u)", (unsigned)currentState);
                _uploadConflict.store(true);
                return ESP_OK;
            }
            _uploadInProgress.store(true);
            _uploadConflict.store(false);
            _uploadActiveRequest     = request;
            strlcpy(_uploadSessionContentType, requestContentType.c_str(), sizeof(_uploadSessionContentType));
            _uploadAborted           = false;
            _uploadUpdateStarted     = false;
            _uploadHttpError         = 500;
            _uploadErrorMsg          = nullptr;
            _uploadBinSize           = 0;
            _uploadSigLen            = 0;
            memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
            _uploadLastReportedBytes = 0;
            _lastTerminalPublished   = false;
            _lastTerminalSuccess     = false;
            _uploadLastChunkMs.store(static_cast<uint32_t>(millis()));
            clearUnackedBootError_();
        }
    }

    if (_uploadConflict.load()) {
        return ESP_OK; // Drain rejected request cleanly so finaliseSignedUpload returns HTTP 409
    }

    const uint32_t nowChunkMs = static_cast<uint32_t>(millis());
    _uploadLastChunkMs.store(nowChunkMs);
    _maintBootEnteredMs.store(nowChunkMs);

    // ---- Signature field: collect bytes into _uploadSigBuf ----
    if (isSigField) {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (_uploadAborted || !_uploadInProgress.load()) {
            return ESP_OK; // Already aborted — drain silently
        }
        if (index == 0) {
            _uploadSigLen = 0;
            memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
            ESP_LOGI(TAG, "Upload: receiving signature file '%s'", filename.c_str());
        }
        size_t space = sizeof(_uploadSigBuf) - _uploadSigLen;
        size_t toCopy = (len < space) ? len : space;
        if (toCopy > 0 && data != nullptr) {
            memcpy(_uploadSigBuf + _uploadSigLen, data, toCopy);
        }
        _uploadSigLen += toCopy;
        if (final) {
            ESP_LOGI(TAG, "Upload: signature received — %u bytes", (unsigned)_uploadSigLen);
        }
        return ESP_OK;
    }

    // ---- Firmware field ----
    if (!isBinField) {
        ESP_LOGW(TAG, "Upload: ignoring unknown field '%s'", filename.c_str());
        return ESP_OK;
    }

    // CRITICAL ORDERING: reset _uploadAborted at index == 0 BEFORE checking it,
    // so a previously failed upload does not permanently brick subsequent uploads.
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        if (index == 0) {
            _uploadAborted           = false;
            _uploadBinSize           = 0;
            _uploadLastReportedBytes = 0;
        }
        if (_uploadAborted) {
            return ESP_OK; // Already failed — drain remaining chunks cleanly
        }
    }

    // --- First chunk: lifecycle transition, security checks, and flash begin ---
    if (index == 0) {
        ESP_LOGI(TAG, "Upload: receiving firmware '%s'", filename.c_str());

        bool needAbort = false;
        MbedTLSSignatureVerifier* oldVerifier = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            needAbort = _uploadUpdateStarted;
            _uploadUpdateStarted = false;
            oldVerifier = _uploadVerifier;
            _uploadVerifier = nullptr;
        }
        if (needAbort) {
            abortAndScrubInactiveSlot_();
        }
        delete oldVerifier;

#ifndef OTA_ALLOW_UNSIGNED
        if (cfg.otaPublicKey == nullptr) {
            ESP_LOGE(TAG, "Upload SECURITY ABORT: otaPublicKey missing and unsigned OTA is disabled");
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                _uploadAborted   = true;
                _uploadHttpError = 400;
                _uploadErrorMsg  = "OTA public key not configured";
                _state.store(OTAState::Error);
                _lastOtaError.store(_uploadErrorMsg);
            }
            publishProgress(0.0f, "OTA public key not configured", true, false);
            return ESP_OK;
        }
#else
        if (cfg.otaPublicKey == nullptr) {
            ESP_LOGW(TAG, "Upload SECURITY WARNING: Unsigned OTA is enabled (OTA_ALLOW_UNSIGNED) and otaPublicKey is null. Proceeding without verification.");
        }
#endif

        // Enforce that a valid-length RSA-2048 signature part (.sig) arrived before .bin chunk 0
        if (cfg.otaPublicKey != nullptr) {
            size_t receivedSigLen = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                receivedSigLen = _uploadSigLen;
            }
            if (receivedSigLen == 0) {
                ESP_LOGE(TAG, "Upload: SECURITY ABORT — no signature provided before firmware binary");
                {
                    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                    _uploadSigLen    = 0;
                    memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                    _uploadAborted   = true;
                    _uploadHttpError = 400;
                    _uploadErrorMsg  = "Signature file required";
                    _state.store(OTAState::Error);
                    _lastOtaError.store(_uploadErrorMsg);
                }
                publishProgress(0.0f, "Signature file required", true, false);
                return ESP_OK;
            } else if (receivedSigLen != kExpectedRsa2048SigLen) {
                ESP_LOGE(TAG, "Upload: SECURITY ABORT — invalid signature length %u (expected %u)",
                         (unsigned)receivedSigLen, (unsigned)kExpectedRsa2048SigLen);
                {
                    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                    _uploadSigLen    = 0;
                    memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                    _uploadAborted   = true;
                    _uploadHttpError = 400;
                    _uploadErrorMsg  = "Invalid signature length (expected 256 bytes)";
                    _state.store(OTAState::Error);
                    _lastOtaError.store(_uploadErrorMsg);
                }
                publishProgress(0.0f, "Invalid signature length (expected 256 bytes)", true, false);
                return ESP_OK;
            }
        }

        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            _state.store(OTAState::Downloading);
            _lastOtaError.store(nullptr);
        }
        publishProgress(0.0f, "Uploading firmware...", false, false);

        // Initialise MbedTLS verifier if a public key is configured
        MbedTLSSignatureVerifier* newVerifier = nullptr;
        if (cfg.otaPublicKey != nullptr) {
            newVerifier = new (std::nothrow) MbedTLSSignatureVerifier();
            if (!newVerifier || !newVerifier->begin(cfg.otaPublicKey)) {
                ESP_LOGE(TAG, "Upload: verifier init failed");
                delete newVerifier;
                {
                    std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                    _uploadAborted   = true;
                    _uploadHttpError = 500;
                    _uploadErrorMsg  = "Verifier initialization failed";
                    _state.store(OTAState::Error);
                    _lastOtaError.store(_uploadErrorMsg);
                }
                publishProgress(0.0f, "Verifier initialization failed", true, false);
                return ESP_OK;
            }
            ESP_LOGI(TAG, "Upload: signature verifier initialized");
        }

        // Validate ESP32 binary magic byte
        if (len > 0 && data != nullptr && data[0] != 0xE9) {
            ESP_LOGE(TAG, "Upload: invalid binary header 0x%02X (expected 0xE9)", data[0]);
            delete newVerifier;
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                _uploadSigLen    = 0;
                memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                _uploadAborted   = true;
                _uploadHttpError = 400;
                _uploadErrorMsg  = "Invalid firmware binary header (expected 0xE9)";
                _state.store(OTAState::Error);
                _lastOtaError.store(_uploadErrorMsg);
            }
            publishProgress(0.0f, "Invalid firmware binary header (expected 0xE9)", true, false);
            return ESP_OK;
        }

        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            _uploadVerifier = newVerifier;
        }

        // Begin the flash update — size is unknown at this point so use UPDATE_SIZE_UNKNOWN
        // Ensure no screenshots or other deep stack jobs are mid-flight (outside _stateMutex).
        DeepStackExecutor::awaitAllIdle();

        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            ESP_LOGE(TAG, "Upload: Update.begin() failed");
            MbedTLSSignatureVerifier* verifierToDelete = nullptr;
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                verifierToDelete = _uploadVerifier;
                _uploadVerifier  = nullptr;
                _uploadSigLen    = 0;
                memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                _uploadAborted   = true;
                _uploadHttpError = 500;
                _uploadErrorMsg  = "Update.begin() failed";
                _state.store(OTAState::Error);
                _lastOtaError.store(_uploadErrorMsg);
            }
            delete verifierToDelete;
            publishProgress(0.0f, "Update.begin() failed", true, false);
            return ESP_OK;
        }

        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            _uploadUpdateStarted = true;
        }
        ESP_LOGI(TAG, "Upload: flash write started (OTA partition ready)");
    }

    // --- Accumulate firmware bytes into verifier and flash ---
    if (len > 0 && data != nullptr) {
        size_t offsetBeforeWrite = 0;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            if (_uploadAborted || !_uploadInProgress.load()) {
                return ESP_OK;
            }
            offsetBeforeWrite = _uploadBinSize;
            if (_uploadVerifier != nullptr) {
                _uploadVerifier->update(data, len);
            }
        }

        // Flash write executes outside _stateMutex
        if (Update.write(data, len) != len) {
            ESP_LOGE(TAG, "Upload: flash write failed at offset %u",
                     (unsigned)offsetBeforeWrite);
            abortAndScrubInactiveSlot_();
            MbedTLSSignatureVerifier* verifierToDelete = nullptr;
            {
                std::lock_guard<std::recursive_mutex> lock(_stateMutex);
                _uploadUpdateStarted = false;
                verifierToDelete = _uploadVerifier;
                _uploadVerifier  = nullptr;
                _uploadSigLen    = 0;
                memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
                _uploadAborted   = true;
                _uploadHttpError = 500;
                _uploadErrorMsg  = "Flash write failed";
                _state.store(OTAState::Error);
                _lastOtaError.store(_uploadErrorMsg);
            }
            delete verifierToDelete;
            publishProgress(0.0f, "Flash write failed", true, false);
            return ESP_OK;
        }
    }

    size_t currentBinSize = 0;
    bool shouldPublishChunkProgress = false;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        _uploadBinSize += len;
        currentBinSize = _uploadBinSize;
        if ((_uploadBinSize - _uploadLastReportedBytes) >= 65536u) {
            _uploadLastReportedBytes = _uploadBinSize;
            shouldPublishChunkProgress = true;
        }
    }

    // Publish progress every >= 64 KB so UI and displays track upload progress
    if (shouldPublishChunkProgress) {
        float p = 0.0f;
        if (request != nullptr) {
            size_t total = request->contentLength();
            if (total > 0) {
                p = static_cast<float>(currentBinSize) / static_cast<float>(total);
                if (p < 0.0f) p = 0.0f;
                if (p > 0.95f) p = 0.95f;
            }
        }
        publishProgress(p, "Uploading firmware...", false, false);
    }

    // Log progress every 128 KB
    if (len > 0 && (currentBinSize % (128 * 1024)) < len) {
        ESP_LOGI(TAG, "Upload: %u KB written to flash", (unsigned)(currentBinSize / 1024));
    }

    // --- Final firmware chunk: just log, verification deferred to onRequest ---
    if (final) {
        ESP_LOGI(TAG, "Upload: firmware transfer complete — %u bytes received", (unsigned)currentBinSize);
    }
    return ESP_OK;
}

// =============================================================================
// Signed Upload Finalisation — called by onRequest after ALL multipart fields
// =============================================================================
/**
 * @brief Verify signature and finalise the OTA update after all multipart
 *        fields have been received.
 *
 * PsychicHTTP's onRequest callback fires after the multipart parser has
 * processed every field. This guarantees that both the .bin and .sig data
 * are available before we attempt verification.
 *
 * @param response  The PsychicResponse to send the result on.
 * @return ESP_OK on success or 409 conflict flush, ESP_FAIL on upload error.
 */
esp_err_t OTAUpdateManager::finaliseSignedUpload(PsychicResponse* response) {
    if (_config == nullptr) {
        ESP_LOGE(TAG, "Upload: module not initialized (begin() not called)");
        if (response != nullptr) {
            response->send(500, "application/json",
                           "{\"status\":\"error\",\"msg\":\"OTA module not initialized\"}");
        }
        return ESP_FAIL;
    }

    if (!OtaBootState::latchEarly().isOtaMaintenance()) {
        ESP_LOGW(TAG, "Upload rejected: POST /api/ota/upload requires OTA maintenance boot");
        if (response != nullptr) {
            response->send(409, "application/json",
                           "{\"status\":\"error\",\"code\":\"ota_boot_required\",\"msg\":\"Call POST /api/ota {\\\"action\\\":\\\"prepareUpload\\\"} first\"}");
        }
        return ESP_OK;
    }

    if (_uploadConflict.exchange(false)) {
        if (response != nullptr) {
            response->send(409, "application/json",
                           "{\"status\":\"error\",\"msg\":\"OTA update already in progress\"}");
        }
        return ESP_OK;
    }

    auto cleanupUpload = [this](bool abortUpdate) {
        bool needAbort = false;
        MbedTLSSignatureVerifier* verifierToDelete = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            needAbort = (abortUpdate && _uploadUpdateStarted);
            _uploadUpdateStarted = false;
            verifierToDelete = _uploadVerifier;
            _uploadVerifier = nullptr;
            _uploadSigLen = 0;
            memset(_uploadSigBuf, 0, sizeof(_uploadSigBuf));
            _uploadInProgress.store(false);
            _uploadActiveRequest = nullptr;
            _uploadSessionContentType[0] = '\0';
            _uploadBinSize = 0;
        }
        if (needAbort) {
            abortAndScrubInactiveSlot_();
        }
        delete verifierToDelete;
    };

    // Check if the upload was already aborted during chunk processing
    bool wasAborted = false;
    uint16_t errCode = 500;
    const char* errMsg = "Upload failed during transfer";
    size_t binSize = 0;
    size_t sigLen = 0;
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        wasAborted = _uploadAborted;
        if (wasAborted) {
            errCode = (_uploadHttpError != 0) ? _uploadHttpError : 500;
            if (_uploadErrorMsg != nullptr) {
                errMsg = _uploadErrorMsg;
            }
        }
        binSize = _uploadBinSize;
        sigLen = _uploadSigLen;
    }

    if (wasAborted) {
        ESP_LOGE(TAG, "Upload: finalisation skipped — upload was aborted during transfer");
        cleanupUpload(true);
        bool needTerminalEvent = false;
        const char* terminalMsg = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            _state.store(OTAState::Error);
            if (_lastOtaError.load() == nullptr) {
                _lastOtaError.store(errMsg);
            }
            terminalMsg = _lastOtaError.load();
            needTerminalEvent = (!_lastTerminalPublished || _lastTerminalSuccess);
            _uploadAborted   = false;
            _uploadHttpError = 500;
            _uploadErrorMsg  = nullptr;
        }
        if (needTerminalEvent) {
            publishProgress(0.0f, terminalMsg, true, false);
        }
        AUDIT("ota", "manual_upload_failed", nullptr, terminalMsg);
        if (response != nullptr) {
            char body[192];
            snprintf(body, sizeof(body), "{\"status\":\"error\",\"msg\":\"%s\"}", errMsg);
            response->send(errCode, "application/json", body);
        }
#ifdef ESP_PLATFORM
        delay(200);
#endif
        failMaintenanceBoot_(OtaBootOutcome::Failed, static_cast<int16_t>(errCode), terminalMsg);
        return ESP_FAIL;
    }

    // No firmware received at all
    if (binSize == 0) {
        ESP_LOGE(TAG, "Upload: no firmware data received");
        cleanupUpload(true);
        _state.store(OTAState::Error);
        _lastOtaError.store("No firmware binary received");
        publishProgress(0.0f, "No firmware binary received", true, false);
        if (response != nullptr) {
            response->send(400, "application/json",
                           "{\"status\":\"error\",\"msg\":\"No firmware binary received\"}");
        }
#ifdef ESP_PLATFORM
        delay(200);
#endif
        failMaintenanceBoot_(OtaBootOutcome::Failed, 400, "No firmware binary received");
        return ESP_FAIL;
    }

    const FrameworkConfig& cfg = *_config;

    // Fail-closed: public key configured → signature is mandatory
    if (cfg.otaPublicKey != nullptr) {
        if (sigLen == 0) {
            ESP_LOGE(TAG, "Upload: SECURITY ABORT — no signature provided");
            cleanupUpload(true);
            _state.store(OTAState::Error);
            _lastOtaError.store("Signature file required");
            publishProgress(0.0f, "Signature file required", true, false);
            AUDIT("ota", "manual_upload_failed", nullptr, "Signature file required");
            if (response != nullptr) {
                response->send(400, "application/json",
                               "{\"status\":\"error\",\"msg\":\"Signature file required — upload both .bin and .sig\"}");
            }
#ifdef ESP_PLATFORM
            delay(200);
#endif
            failMaintenanceBoot_(OtaBootOutcome::Failed, 400, "Signature file required");
            return ESP_FAIL;
        }

        _state.store(OTAState::Verifying);
        ESP_LOGI(TAG, "Upload: verifying RSA-2048 signature (%u sig bytes, %u firmware bytes)...",
                 (unsigned)sigLen, (unsigned)binSize);

        bool verified = false;
        {
            std::lock_guard<std::recursive_mutex> lock(_stateMutex);
            verified = (_uploadVerifier != nullptr &&
                        _uploadVerifier->verify(_uploadSigBuf, _uploadSigLen));
        }

        if (!verified) {
            ESP_LOGE(TAG, "Upload: RSA-2048 verification FAILED — firmware rejected");
            cleanupUpload(true);
            _state.store(OTAState::Error);
            _lastOtaError.store("Signature verification failed");
            publishProgress(0.0f, "Signature verification failed", true, false);
            AUDIT("ota", "manual_upload_failed", nullptr, "Signature verification failed");
            if (response != nullptr) {
                response->send(403, "application/json",
                               "{\"status\":\"error\",\"msg\":\"Signature verification failed — firmware rejected\"}");
            }
#ifdef ESP_PLATFORM
            delay(200);
#endif
            failMaintenanceBoot_(OtaBootOutcome::Failed, 403, "Signature verification failed");
            return ESP_FAIL;
        }

        ESP_LOGI(TAG, "Upload: RSA-2048 verification PASSED ✓");
    } else {
        ESP_LOGW(TAG, "Upload: no public key configured — signature check SKIPPED");
    }

    if (_configManager != nullptr) {
        _configManager->getManifest().snapshotActiveToPrevious();
        _configManager->getManifest().save();
    }

    if (!recordPredecessorSnapshot()) {
        ESP_LOGW(TAG, "Upload pre-commit: failed to record rollback predecessor snapshot");
    }

    if (!Update.end(true /* set boot partition */)) {
        ESP_LOGE(TAG, "Upload: Update.end() failed — firmware not applied");
        cleanupUpload(true);
        _state.store(OTAState::Error);
        _lastOtaError.store("Update finalisation failed");
        publishProgress(0.0f, "Update finalisation failed", true, false);
        AUDIT("ota", "manual_upload_failed", nullptr, "Update finalisation failed");
        if (response != nullptr) {
            response->send(500, "application/json",
                           "{\"status\":\"error\",\"msg\":\"Update finalisation failed\"}");
        }
#ifdef ESP_PLATFORM
        delay(200);
#endif
        failMaintenanceBoot_(OtaBootOutcome::Failed, 500, "Update finalisation failed");
        return ESP_FAIL;
    }

    cleanupUpload(false);
    {
        std::lock_guard<std::recursive_mutex> lock(_stateMutex);
        _availableUpdate = AvailableUpdateInfo{};
    }
    clearUnackedBootError_();
    _state.store(OTAState::Complete);
    publishProgress(1.0f, "Update complete — rebooting...", true, true);
    ESP_LOGI(TAG, "Upload: firmware flashed successfully — rebooting in 500ms");
    AUDIT_SYNC("ota", "manual_upload_complete", nullptr, "rebooting");
    if (_preRebootHook) {
        _preRebootHook(_preRebootHookCtx);
    }
    if (response != nullptr) {
        response->send(200, "application/json",
                       "{\"status\":\"ok\",\"msg\":\"Firmware verified and flashed — rebooting\"}");
    }
    delay(500);
    esp_restart();
    return ESP_OK; // unreachable but keeps compiler happy
}

esp_err_t OTAUpdateManager::handleCheckRequest_(PsychicResponse* response) {
    CheckCallResult res = this->runCheckForUpdate_();
    if (res.status == CheckDispatchStatus::Busy) {
        if (response != nullptr) {
            response->send(409, "application/json",
                           "{\"status\":\"error\",\"msg\":\"OTA update already in progress\"}");
        }
        return ESP_OK;
    }
    this->clearUnackedBootError_();

    JsonDocument resp;
    if (res.status == CheckDispatchStatus::TimedOut ||
        res.status == CheckDispatchStatus::Error ||
        (!res.available && res.error != nullptr)) {
        resp["status"]           = "error";
        resp["update_available"] = false;
        resp["version"]          = BUILD_VERSION;
        resp["error"]            = (res.error != nullptr) ? res.error : "OTA update check failed";
        std::string output;
        serializeJson(resp, output);
        if (response != nullptr) {
            response->send(500, "application/json", output.c_str());
        }
        return ESP_OK;
    }

    resp["status"]            = "ok";
    resp["update_available"]  = res.info.updateAvailable;
    resp["version"]           = BUILD_VERSION;
    resp["available_version"] = res.info.updateAvailable ? static_cast<const char*>(res.info.version) : "";
    resp["channel"]           = res.info.updateAvailable ? static_cast<const char*>(res.info.channel) : static_cast<const char*>(res.channel);
    resp["security_version"]  = res.info.securityVersion;
    resp["size"]              = res.info.size;
    if (res.info.releaseNotesUrl[0] != '\0') {
        resp["release_notes_url"] = static_cast<const char*>(res.info.releaseNotesUrl);
    } else if (_config != nullptr &&
               _config->otaReleaseNotesUrl != nullptr &&
               _config->otaReleaseNotesUrl[0] != '\0') {
        resp["release_notes_url"] = _config->otaReleaseNotesUrl;
    }

    std::string output;
    serializeJson(resp, output);
    if (response != nullptr) {
        response->send(200, "application/json", output.c_str());
    }
    return ESP_OK;
}

static void populateAvailableUpdateJson_(JsonObject& doc, const AvailableUpdateInfo& avail) {
    doc["update_available"] = avail.updateAvailable;
    if (avail.updateAvailable) {
        doc["available_version"]          = static_cast<const char*>(avail.version);
        doc["available_channel"]          = static_cast<const char*>(avail.channel);
        doc["available_security_version"] = avail.securityVersion;
        doc["available_size"]             = avail.size;
        if (avail.releaseNotesUrl[0] != '\0') {
            doc["available_release_notes_url"] = static_cast<const char*>(avail.releaseNotesUrl);
        }
    }
}

void OTAUpdateManager::registerRoutes(PsychicHttpServer& server) {
    server.on("/ota.js", HTTP_GET, [](PsychicRequest* request, PsychicResponse* response) {
        return serveGzipAsset(request, response, ota_js_gz, ota_js_gz_len, ota_js_gz_etag, "application/javascript");
    });

    // --- GET: status endpoint ---
    server.on("/api/ota", HTTP_GET, [this](PsychicRequest* /*request*/, PsychicResponse* response) {
        JsonDocument doc;
        doc["status"] = "ready";
        AvailableUpdateInfo avail{};
        this->getAvailableUpdateInfo(avail);
        JsonObject root = doc.as<JsonObject>();
        populateAvailableUpdateJson_(root, avail);
        this->populateMaintenanceStatus_(root, static_cast<uint32_t>(millis()));
        if (this->_config != nullptr &&
            this->_config->otaReleaseNotesUrl != nullptr &&
            this->_config->otaReleaseNotesUrl[0] != '\0') {
            doc["release_notes_url"] = this->_config->otaReleaseNotesUrl;
        }
        this->populateErrorStatus_(root);
        std::string output;
        serializeJson(doc, output);
        response->send(200, "application/json", output.c_str());
        return ESP_OK;
    });

    // --- POST /api/ota/check: non-flashing manifest check ---
    server.on("/api/ota/check", HTTP_POST, [this](PsychicRequest* /*request*/, PsychicResponse* response) {
        return this->handleCheckRequest_(response);
    });

    // --- POST: action dispatcher ---
    server.on("/api/ota", HTTP_POST,
        [this](PsychicRequest *request, PsychicResponse* response) {
            const char* body = request->bodyCStr();
            if (!body || strlen(body) == 0) {
                response->send(400, "application/json", "{\"error\":\"body_required\"}");
                return ESP_FAIL;
            }

            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, body);
            if (!error) {
                const char* action = doc["action"] | "";

                if (strcmp(action, "rollback") == 0) {
                    const char* confirm = doc["confirm"] | "";
                    if (strcmp(confirm, "ROLLBACK") != 0) {
                        response->send(403, "application/json",
                                      "{\"status\":\"error\",\"msg\":\"Missing or invalid confirmation token\"}");
                        return ESP_FAIL;
                    }
                    const char* errMsg = nullptr;
                    uint16_t httpStatus = 409;
                    const char* targetLabel = nullptr;
                    if (!this->selectRollbackPartition(&errMsg, &httpStatus, false, &targetLabel)) {
                        JsonDocument errDoc;
                        errDoc["status"] = "error";
                        errDoc["msg"] = (errMsg != nullptr) ? errMsg : "Rollback unavailable";
                        std::string errBody;
                        serializeJson(errDoc, errBody);
                        response->send(httpStatus != 0 ? httpStatus : 409, "application/json", errBody.c_str());
                        return ESP_OK;
                    }
                    response->send(200, "application/json", "{\"status\":\"ok\"}");
                    this->finishRollbackReboot_(targetLabel);
                    return ESP_OK;
                } else if (strcmp(action, "markValid") == 0) {
                    this->markAppValid();
                    response->send(200, "application/json", "{\"status\":\"ok\"}");
                    return ESP_OK;
                } else if (strcmp(action, "check") == 0) {
                    return this->handleCheckRequest_(response);
                } else if (strcmp(action, "install") == 0 || strcmp(action, "checkGithub") == 0) {
                    const bool isInstall = (strcmp(action, "install") == 0);
                    bool cachedAvailable = false;
                    char cachedChannel[sizeof(this->_channel)] = "";
                    char cachedVersion[sizeof(AvailableUpdateInfo::version)] = "";
                    {
                        std::lock_guard<std::recursive_mutex> lock(this->_stateMutex);
                        OTAState st = this->_state.load();
                        if (this->_uploadInProgress.load() ||
                            this->_workerBusy.load() ||
                            (st != OTAState::Idle && st != OTAState::Error)) {
                            response->send(409, "application/json",
                                           "{\"status\":\"error\",\"msg\":\"OTA update already in progress\"}");
                            return ESP_OK;
                        }
                        if (isInstall && !OtaBootState::latchEarly().isOtaMaintenance() &&
                            this->_availableUpdate.updateAvailable) {
                            if (!this->_updatesEnabled.load()) {
                                response->send(403, "application/json",
                                               "{\"status\":\"error\",\"msg\":\"Firmware updates disabled\"}");
                                return ESP_OK;
                            }
                            cachedAvailable = true;
                            strlcpy(cachedChannel,
                                    (this->_availableUpdate.channel[0] != '\0') ? this->_availableUpdate.channel : this->_channel,
                                    sizeof(cachedChannel));
                            strlcpy(cachedVersion, this->_availableUpdate.version, sizeof(cachedVersion));
                            this->_availableUpdate.updateAvailable = false;
                            this->clearUnackedBootError_();
                        } else {
                            ESP_LOGI(TAG, "%s triggered via API",
                                     isInstall ? "OTA install" : "GitHub OTA check");
                            if (st == OTAState::Error) {
                                this->_state.store(OTAState::Idle);
                                this->_lastOtaError.store(nullptr);
                            }
                            this->clearUnackedBootError_();
                            this->_silentCheck.store(false);
                            this->_automaticUpdate.store(false);
                        }
                    }
                    if (cachedAvailable) {
                        OtaBootState::armPullUpdate(cachedChannel, cachedVersion);
                        AUDIT_SYNC("ota", "rebooting_for_pull_ota", nullptr, cachedVersion);
                        response->send(202, "application/json", "{\"status\":\"rebooting_for_ota\"}");
#ifdef ESP_PLATFORM
                        delay(150);
#endif
                        if (this->_preRebootHook) {
                            this->_preRebootHook(this->_preRebootHookCtx);
                        }
                        esp_restart();
                        return ESP_OK;
                    }
                    this->performUpdate();
                    response->send(200, "application/json",
                                  isInstall ? "{\"status\":\"ok\",\"msg\":\"OTA update started\"}"
                                            : "{\"status\":\"ok\",\"msg\":\"OTA check started\"}");
                    return ESP_OK;
                } else if (strcmp(action, "prepareUpload") == 0) {
                    DeferralCheckFn deferralCb = nullptr;
                    void* deferralCtx = nullptr;
                    {
                        std::lock_guard<std::recursive_mutex> lock(this->_stateMutex);
                        OTAState st = this->_state.load();
                        if (this->_uploadInProgress.load() ||
                            this->_workerBusy.load() ||
                            (st != OTAState::Idle && st != OTAState::Error)) {
                            response->send(409, "application/json",
                                           "{\"status\":\"error\",\"msg\":\"OTA update already in progress\"}");
                            return ESP_OK;
                        }
                        deferralCb  = this->_deferralCheck;
                        deferralCtx = this->_deferralCheckCtx;
                    }
                    if (deferralCb != nullptr && deferralCb(deferralCtx)) {
                        response->send(409, "application/json",
                                       "{\"status\":\"error\",\"code\":\"ota_deferred\",\"msg\":\"Device busy — OTA upload deferred\"}");
                        return ESP_OK;
                    }
                    const OtaBootState::LatchedState& boot = OtaBootState::latchEarly();
                    if (boot.isOtaMaintenance() && boot.intent == OtaBootIntent::UploadWindow) {
                        this->_maintBootEnteredMs.store(static_cast<uint32_t>(millis()));
                        response->send(200, "application/json",
                                       "{\"status\":\"ready\",\"otaMaintenanceMode\":true}");
                        return ESP_OK;
                    }
                    uint8_t sessionTok[16] = {};
                    const bool hasToken = (this->_authManager != nullptr) &&
                                          this->_authManager->copySessionToken(sessionTok);
                    OtaBootState::armUploadWindow(hasToken ? sessionTok : nullptr, hasToken);
                    memset(sessionTok, 0, sizeof(sessionTok));
                    AUDIT_SYNC("ota", "rebooting_for_upload", nullptr,
                               hasToken ? "session_preserved" : "no_session");
                    response->send(202, "application/json",
                                   "{\"status\":\"rebooting_for_upload\",\"timeoutSec\":120}");
#ifdef ESP_PLATFORM
                    delay(150);
#endif
                    if (this->_preRebootHook) {
                        this->_preRebootHook(this->_preRebootHookCtx);
                    }
                    esp_restart();
                    return ESP_OK;
                } else if (strcmp(action, "setChannel") == 0) {
                    const char* ch = doc["channel"] | "";
                    if (isValidChannel(ch) && strlen(ch) < sizeof(this->_channel)) {
                        {
                            std::lock_guard<std::recursive_mutex> lock(this->_stateMutex);
                            strlcpy(this->_channel, ch, sizeof(this->_channel));
                        }
                        if (_configManager != nullptr) {
                            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                        }
                        ESP_LOGI(TAG, "Channel changed to: %s", ch);
                        response->send(200, "application/json", "{\"status\":\"ok\"}");
                    } else {
                        response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Invalid channel\"}");
                    }
                    return ESP_OK;
                } else if (strcmp(action, "setAutoCheck") == 0) {
                    if (doc["autoCheck"].is<bool>()) {
                        bool val = doc["autoCheck"].as<bool>();
                        this->_autoCheck.store(val);
                        if (_configManager != nullptr) {
                            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                        }
                        ESP_LOGI(TAG, "Auto-check changed to: %d", (int)val);
                        response->send(200, "application/json", "{\"status\":\"ok\"}");
                    } else {
                        response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Missing autoCheck boolean\"}");
                    }
                    return ESP_OK;
                } else if (strcmp(action, "setCheckOnBoot") == 0) {
                    if (doc["checkOnBoot"].is<bool>()) {
                        bool val = doc["checkOnBoot"].as<bool>();
                        this->_checkOnBoot.store(val);
                        if (_configManager != nullptr) {
                            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                        }
                        ESP_LOGI(TAG, "Check-on-boot changed to: %d", (int)val);
                        response->send(200, "application/json", "{\"status\":\"ok\"}");
                    } else {
                        response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Missing checkOnBoot boolean\"}");
                    }
                    return ESP_OK;
                } else if (strcmp(action, "setUpdatesEnabled") == 0) {
                    if (doc["updatesEnabled"].is<bool>()) {
                        bool val = doc["updatesEnabled"].as<bool>();
                        this->_updatesEnabled.store(val);
                        if (_configManager != nullptr) {
                            _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                        }
                        ESP_LOGI(TAG, "Updates-enabled changed to: %d", (int)val);
                        response->send(200, "application/json", "{\"status\":\"ok\"}");
                    } else {
                        response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Missing updatesEnabled boolean\"}");
                    }
                    return ESP_OK;
                } else if (strcmp(action, "setCheckHour") == 0) {
                    if (doc["checkHour"].is<int>()) {
                        int h = doc["checkHour"].as<int>();
                        if (h >= 0 && h <= 23) {
                            uint8_t hour = static_cast<uint8_t>(h);
                            this->_checkHour.store(hour);
                            if (_configManager != nullptr) {
                                _configManager->saveModuleConfig(static_cast<IConfigurable*>(this));
                            }
                            ESP_LOGI(TAG, "Check hour changed to: %u", (unsigned)hour);
                            response->send(200, "application/json", "{\"status\":\"ok\"}");
                        } else {
                            response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"checkHour must be 0-23\"}");
                        }
                    } else {
                        response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Missing checkHour integer\"}");
                    }
                    return ESP_OK;
                } else if (strcmp(action, "status") == 0) {
                    JsonDocument resp;
                    const char* stateStr = "unknown";
                    switch (this->_state.load()) {
                        case OTAState::Idle:        stateStr = "idle"; break;
                        case OTAState::Checking:    stateStr = "checking"; break;
                        case OTAState::Downloading: stateStr = "downloading"; break;
                        case OTAState::Verifying:   stateStr = "verifying"; break;
                        case OTAState::Complete:    stateStr = "complete"; break;
                        case OTAState::Error:       stateStr = "error"; break;
                    }
                    char channelBuf[sizeof(this->_channel)];
                    {
                        std::lock_guard<std::recursive_mutex> lock(this->_stateMutex);
                        strlcpy(channelBuf, this->_channel, sizeof(channelBuf));
                    }
                    resp["state"]          = stateStr;
                    resp["version"]        = BUILD_VERSION;
                    resp["channel"]        = static_cast<const char*>(channelBuf);
                    resp["boardId"]        = BOARD_ID;
                    resp["autoCheck"]      = this->_autoCheck.load();
                    resp["checkOnBoot"]    = this->_checkOnBoot.load();
                    resp["updatesEnabled"] = this->_updatesEnabled.load();
                    resp["checkHour"]      = this->_checkHour.load();
                    resp["dram_free_bytes"]      = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
                    resp["dram_max_alloc_bytes"] = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
                    resp["ota_stack_bytes"]      = OTA_TASK_STACK_BYTES;
                    resp["progress"]             = this->_lastProgress.load();
                    AvailableUpdateInfo avail{};
                    this->getAvailableUpdateInfo(avail);
                    JsonObject respObj = resp.as<JsonObject>();
                    populateAvailableUpdateJson_(respObj, avail);
                    this->populateMaintenanceStatus_(respObj, static_cast<uint32_t>(millis()));
                    if (this->_config != nullptr &&
                        this->_config->otaReleaseNotesUrl != nullptr &&
                        this->_config->otaReleaseNotesUrl[0] != '\0') {
                        resp["release_notes_url"] = this->_config->otaReleaseNotesUrl;
                    }
                    this->populateErrorStatus_(respObj);
                    std::string output;
                    serializeJson(resp, output);
                    response->send(200, "application/json", output.c_str());
                    return ESP_OK;
                }
            }
            response->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Invalid action\"}");
            return ESP_FAIL;
        }
    );

    // --- POST /api/ota/upload — signed multipart firmware upload ---
    if (!OtaBootState::latchEarly().isOtaMaintenance()) {
        class NormalBootUploadRejectHandler : public PsychicHandler {
        public:
            bool canHandle(PsychicRequest* /*request*/) override { return true; }
            esp_err_t handleRequest(PsychicRequest* /*request*/, PsychicResponse* response) override {
                ESP_LOGW(TAG, "Upload rejected: POST /api/ota/upload requires OTA maintenance boot");
                if (response != nullptr) {
                    response->addHeader("Connection", "close");
                    esp_err_t sendErr = response->send(409, "application/json",
                                   "{\"status\":\"error\",\"code\":\"ota_boot_required\",\"msg\":\"Call POST /api/ota {\\\"action\\\":\\\"prepareUpload\\\"} first\"}");
#ifdef ESP_PLATFORM
                    // Half-close TX before returning ESP_FAIL so lwIP transitions
                    // ESTABLISHED -> FIN_WAIT_1 and sends the queued 409 JSON body + FIN.
                    // Without SHUT_WR, httpd_sess_delete()->close() calls
                    // tcp_close_shutdown(pcb, rst_on_unacked_data=1), which emits an
                    // immediate TCP RST whenever unread multipart bytes sit in RX
                    // (racing the client's read of the 409 body, e.g. curl rc=56).
                    // Note: RFC 7230 §6.6 still permits RST if the client keeps sending
                    // data segments after the socket is closed.
                    if (sendErr == ESP_OK) {
                        httpd_req_t* rawReq = response->request();
                        int fd = (rawReq != nullptr) ? httpd_req_to_sockfd(rawReq) : -1;
                        if (fd >= 0) {
                            shutdown(fd, SHUT_WR);
                        }
                    }
#else
                    (void)sendErr;
#endif
                }
                return ESP_FAIL; // Close underlying keep-alive socket so unread multipart body cannot jam httpd (matches PsychicWebHandler.cpp:33-34)
            }
        };
        NormalBootUploadRejectHandler* rejectHandler = new (std::nothrow) NormalBootUploadRejectHandler();
        if (rejectHandler == nullptr) {
            ESP_LOGE(TAG, "Failed to allocate NormalBootUploadRejectHandler");
            return;
        }
        server.on("/api/ota/upload", HTTP_POST, rejectHandler);
        return;
    }

    PsychicUploadHandler* otaUploadHandler = new (std::nothrow) PsychicUploadHandler();
    if (otaUploadHandler == nullptr) {
        ESP_LOGE(TAG, "Failed to allocate PsychicUploadHandler");
        return;
    }
    otaUploadHandler->onRequest([this](PsychicRequest* request, PsychicResponse* response) {
        // Called after ALL multipart fields have been processed.
        // Verify the signature and finalise the OTA update here.
        return this->finaliseSignedUpload(response);
    });
#ifdef ARDUINO
    // EXTERNAL CONSTRAINT: PsychicHttp API requires const String& in onUpload callback signature
    otaUploadHandler->onUpload([this](PsychicRequest* request, const String& filename,
                                      uint64_t index, uint8_t* data, size_t len, bool final) {
        return this->handleSignedUpload(request, filename, index, data, len, final);
    });
#else
    otaUploadHandler->onUpload([this](PsychicRequest* request, const char* filename,
                                      uint64_t index, uint8_t* data, size_t len, bool final) {
        return this->handleSignedUpload(request, String(filename), index, data, len, final);
    });
#endif
    server.on("/api/ota/upload", HTTP_POST, otaUploadHandler);
}

// =============================================================================
// IMCPContributor Implementation
// =============================================================================

/**
 * @brief Convert OTAState enum to a human-readable string.
 *
 * Used by ota_get_status MCP tool. Defined as a file-local helper to avoid
 * polluting the class interface.
 *
 * @param state The OTAState value to convert.
 * @return Null-terminated C-string label.
 */
static const char* otaStateToString(OTAState state) {
    switch (state) {
        case OTAState::Idle:        return "Idle";
        case OTAState::Checking:    return "Checking";
        case OTAState::Downloading: return "Downloading";
        case OTAState::Verifying:   return "Verifying";
        case OTAState::Complete:    return "Complete";
        case OTAState::Error:       return "Error";
        default:                    return "Unknown";
    }
}


void OTAUpdateManager::registerPreconditions(IPreconditionRegistry& registry) {
    registry.add("ota_signature", PreconditionRole::Operational,
        [](void* ctx) -> PreconditionStatus {
            auto* self = static_cast<OTAUpdateManager*>(ctx);
            if (self == nullptr || self->_config == nullptr) {
                return {false, Cause::Indeterminate};
            }
            if (self->_config->otaPublicKey == nullptr || self->_config->otaPublicKey[0] == '\0') {
#ifdef OTA_ALLOW_UNSIGNED
                return {false, Cause::FallbackEngaged};
#else
                return {false, Cause::NotConfigured};
#endif
            }
            return {true, Cause::Met};
        },
        [](Cause c, char* buf, size_t len, void*) {
            if (c == Cause::FallbackEngaged) {
                snprintf(buf, len, "OTA signature verification disabled (OTA_ALLOW_UNSIGNED).");
            } else if (c == Cause::NotConfigured) {
                snprintf(buf, len, "OTA public key not configured — signed OTA unavailable.");
            } else if (c == Cause::Indeterminate) {
                snprintf(buf, len, "OTA module not initialized.");
            } else {
                snprintf(buf, len, "OTA security healthy");
            }
        },
        this
    );
}

void OTAUpdateManager::registerMCPTools(MCPToolRegistry& registry) {
    // --- ota_get_status: read-only status snapshot ---
    registry.addTool("ota_get_status", "Get OTA update manager status, firmware version, channel, and timing",
        [](void* context, JsonObject& args, JsonObject& result) {
            OTAUpdateManager* self = static_cast<OTAUpdateManager*>(context);
            char channelBuf[sizeof(self->_channel)];
            {
                std::lock_guard<std::recursive_mutex> lock(self->_stateMutex);
                strlcpy(channelBuf, self->_channel, sizeof(channelBuf));
            }
            result["state"]           = otaStateToString(self->_state.load());
            result["version"]         = BUILD_VERSION;
            result["channel"]         = static_cast<const char*>(channelBuf);
            result["last_check_ms"]   = (self->_lastCheckTimer.getLastFire() > 0)
                                        ? static_cast<long>(millis() - self->_lastCheckTimer.getLastFire())
                                        : -1;
            result["auto_check"]      = self->_autoCheck.load();
            result["check_on_boot"]   = self->_checkOnBoot.load();
            result["updates_enabled"] = self->_updatesEnabled.load();
            AvailableUpdateInfo avail{};
            self->getAvailableUpdateInfo(avail);
            populateAvailableUpdateJson_(result, avail);
            const char* lastErr = self->getLastOtaError();
            if (lastErr) {
                result["last_error"] = lastErr;
            }
        }, this, false);

    // --- ota_check_now: force a non-flashing manifest check ---
    registry.addTool("ota_check_now", "Force an immediate OTA update check against GitHub releases",
        [](void* context, JsonObject& args, JsonObject& result) {
            OTAUpdateManager* self = static_cast<OTAUpdateManager*>(context);
            (void)args;

            CheckCallResult res = self->runCheckForUpdate_();
            if (res.status == CheckDispatchStatus::Busy) {
                result["update_available"] = false;
                result["latest_version"]   = "";
                result["error"]            = "OTA pipeline is busy";
                result["isError"]          = true;
                return;
            }
            self->clearUnackedBootError_();

            result["update_available"] = res.available;
            result["latest_version"]   = res.available ? static_cast<const char*>(res.info.version) : BUILD_VERSION;
            result["channel"]          = res.available ? static_cast<const char*>(res.info.channel) : static_cast<const char*>(res.channel);
            result["security_version"] = res.info.securityVersion;
            result["size"]             = res.info.size;
            if (res.info.releaseNotesUrl[0] != '\0') {
                result["release_notes_url"] = static_cast<const char*>(res.info.releaseNotesUrl);
            }
            if (res.error != nullptr ||
                res.status == CheckDispatchStatus::Error ||
                res.status == CheckDispatchStatus::TimedOut) {
                result["error"]   = (res.error != nullptr) ? res.error : "OTA update check failed";
                result["isError"] = true;
            }
        }, this, true);

    // --- ota_trigger_update: begin the full OTA pipeline ---
    static constexpr char kOtaTriggerUpdateSchema[] =
        R"json({"type":"object","properties":{"version":{"type":"string","description":"Optional target version string (reserved for future use)"}}})json";

    registry.addTool("ota_trigger_update",
        "Trigger the full OTA download, verify, and flash pipeline",
        kOtaTriggerUpdateSchema,
        [](void* context, JsonObject& args, JsonObject& result) {
            OTAUpdateManager* self = static_cast<OTAUpdateManager*>(context);
            (void)args;

            {
                std::lock_guard<std::recursive_mutex> lock(self->_stateMutex);
                OTAState curState = self->_state.load();
                if (self->_uploadInProgress.load() ||
                    self->_workerBusy.load() ||
                    (curState != OTAState::Idle && curState != OTAState::Error)) {
                    result["status"] = "OTA pipeline is busy";
                    return;
                }
                // Reset error state if stuck
                if (curState == OTAState::Error) {
                    self->_state.store(OTAState::Idle);
                    self->_lastOtaError.store(nullptr);
                }
                self->clearUnackedBootError_();

                // Note: 'version' param accepted but not consumed yet.
                // The pipeline always targets the latest release for the
                // configured channel. Version-pinned OTA is a future feature.
                self->_silentCheck.store(false);
                self->_automaticUpdate.store(false);
            }
            self->performUpdate();
            result["status"] = "Update initiated";
        }, this, true);
}

#endif // WITH_OTA
