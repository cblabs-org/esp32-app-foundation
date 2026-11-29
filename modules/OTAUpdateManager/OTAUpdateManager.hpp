/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/OTAUpdateManager/OTAUpdateManager.hpp
 * Description: Full OTA orchestrator for firmware updates via manifest-first
 *              pipeline. Implements IMCPContributor to expose ota_get_status,
 *              ota_check_now, and ota_trigger_update MCP tools.
 *              Wires the OTADownloadEngine (redirect-aware download + flash),
 *              IOTAVerifier (cryptographic signature verification via MbedTLS),
 *              and manifest-based release channel resolution into a single,
 *              event-driven pipeline. Supports both direct web-upload OTA
 *              (legacy beginUpdate/writeStream/endUpdate) and the manifest-first
 *              checkForUpdate/performUpdate workflow.
 *
 *              Download runs in a persistent FreeRTOS task created once in
 *              begin() and reused for every check via TaskNotify. This
 *              eliminates the per-cycle 16 KB DRAM leak that occurred when a
 *              one-shot task was created with xTaskCreateWithCaps but deleted
 *              with vTaskDelete (which cannot free caps-allocated stacks).
 *              Progress events are published to the EventBus on the
 *              "ota.progress" topic using OTAProgressEvent, which is
 *              layout-compatible with OTAProgressPayload in u8g2DisplayModule.
 *
 * Exported Classes:
 * - OTAState: Lifecycle state enum for the OTA pipeline
 * - OTAProgressEvent: EventBus payload struct for OTA progress events
 * - OTAUpdateManager: Full OTA orchestrator service class
 *
 *   Orchestrator API:
 *   - begin():                Initialize with Application dependencies
 *   - checkForUpdate():       Check for a newer firmware version via manifest
 *   - performUpdate():        Launch the full download→verify→flash pipeline in a FreeRTOS task
 *   - getState():             Query the current OTA state machine state
 *   - getLastOtaError():      Retrieve the last OTA error string
 *
 *   Legacy Direct-Upload API:
 *   - beginUpdate():          Initiate direct OTA update with size and MD5
 *   - writeStream():          Stream firmware data to the flash partition
 *   - endUpdate():            Finalize the direct OTA update
 *   - markAppValid():         Bless the running firmware, cancelling auto-rollback
 *   - rollbackFirmware():     Revert to the previous firmware partition and reboot
 *
 *   IMCPContributor:
 *   - registerMCPTools():     Register ota_get_status, ota_check_now, ota_trigger_update
 *
 *   IWebContributor (tab: "OTA", parent: "System", order: 50):
 *   - registerRoutes():       Register REST API routes
 *   - registerTabs():         Register "OTA" tab (parent: "System", order: 50) via ITabRegistry.
 *
 *   IConfigurable (namespace: "ota", schema v5):
 *   - getConfigNamespace():   Return "ota"
 *   - getSchemaVersion():     Return 5
 *   - applyConfig():          Apply OTA config from JSON section
 *   - serializeConfig():      Serialize OTA config to JSON section
 *   - migrateConfig():        Migrate from older schema version
 *   - resetConfig():          Restore OTA config factory defaults
 */

#pragma once

#ifdef WITH_OTA

#include <Arduino.h>
#include <Stream.h>
#include <freertos/task.h>
#include <atomic>
#include <mutex>


#include "interfaces/IWebContributor.hpp"
#include "interfaces/IConfigurable.hpp"
#include "interfaces/ITickable.hpp"
#include "interfaces/IMCPContributor.hpp"
#include "interfaces/IPreconditionContributor.hpp"
#include "utils/Periodic.hpp"

// ---------------------------------------------------------------------------
// Forward declarations — Hollywood Principle: never include other module headers
// ---------------------------------------------------------------------------
class Application;
class MCPToolRegistry;
struct FrameworkConfig;
struct OTAManifest;
class ConfigManager;
class EventBus;

class OTADownloadEngine;
class IOTAVerifier;
class MbedTLSSignatureVerifier;
class PsychicRequest;
class PsychicResponse;
class PsychicHttpServer;

// ---------------------------------------------------------------------------
// OTA State Machine
// ---------------------------------------------------------------------------

/**
 * @brief Lifecycle state for the OTA pipeline state machine.
 *
 * Transitions: Idle → Checking → Idle (no update)
 *              Idle → Downloading → Verifying → Complete → (reboot)
 *              Any → Error (on failure)
 */
enum class OTAState : uint8_t {
    Idle,         // No OTA activity — ready to accept a check or update
    Checking,     // Querying GitHub for latest release
    Downloading,  // FreeRTOS task running the download pipeline
    Verifying,    // Signature verification in progress
    Complete,     // Update finalized — waiting for reboot
    Error,        // An error occurred
};// ---------------------------------------------------------------------------
// EventBus Payload
// ---------------------------------------------------------------------------

struct OTAProgressEvent {
    float progress;       // 0.0 to 1.0 download fraction
    const char* status;   // Human-readable status message
    bool complete;        // True when OTA cycle is finished
    bool success;         // True if OTA succeeded (only valid when complete)
};

// ---------------------------------------------------------------------------
// OTA Task Sizing Constants
// ---------------------------------------------------------------------------

/** Stack size (bytes) for the OTA FreeRTOS task. TLS requires 12–16 KB minimum.
 *  Stack MUST reside in DRAM (not PSRAM) because the OTA pipeline performs SPI
 *  flash writes. 16 KB fits within the typical largest free DRAM block (~31 KB)
 *  on a running device. Used in performUpdate() and exposed via the status API. */
static constexpr uint32_t OTA_TASK_STACK_BYTES = 16384;     ///< 16 KB — headroom for TLS handshake + signature verification

/** Minimum free DRAM headroom required before attempting an OTA task launch.
 *  If free DRAM < (OTA_TASK_STACK_BYTES + OTA_TASK_DRAM_HEADROOM_BYTES),
 *  the pre-flight guard will log a diagnostics message and attempt PSRAM fallback. */
static constexpr uint32_t OTA_TASK_DRAM_HEADROOM_BYTES = 8192; ///< Ota Task Dram Headroom Bytes

// ---------------------------------------------------------------------------
// OTA Update Manager
// ---------------------------------------------------------------------------

/**
 * @brief Full OTA orchestrator for GitHub-based firmware updates.
 *
 * Inherits IWebContributor for REST API route registration and IConfigurable
 * for persisted configuration via ConfigManager. Manages the full lifecycle
 * from release check through download, verification, flash, and reboot.
 * Also retains the legacy direct-upload path for web-based OTA.
 *
 * IConfigurable fields (namespace: "ota", schema version: 5):
 *   - channel            (char[16]):  OTA release channel ("stable", "beta", "rc", "dev")
 *   - autoCheck          (bool):      Whether to auto-check for updates on boot
 *   - lastCheckedChannel (char[16]):  Last channel used for an update check
 *   - updatesEnabled     (bool):      Master kill-switch for applying firmware updates
 *   - learnedManifestUrl (char[256]): Learned manifest URL from last verified manifest
 */
class OTAUpdateManager : public IWebContributor, public IConfigurable, public ITickable, public IMCPContributor, public IPreconditionContributor {
public:
    /**
     * @brief Default constructor.
     */
    OTAUpdateManager();

    /**
     * @brief Destructor — deletes the persistent OTA worker task.
     *
     * Calls vTaskDeleteWithCaps() to correctly free the DRAM-caps-allocated
     * task stack created in begin(). Safe to call if begin() was never called
     * (_taskHandle is nullptr).
     */
    ~OTAUpdateManager();

    // -------------------------------------------------------------------------
    // New Orchestrator API
    // -------------------------------------------------------------------------

    /**
     * @brief Initialize the OTA manager with dependencies from the Application.
     *
     * Must be called before checkForUpdate() or performUpdate(). Stores the
     * Application reference for EventBus and config access.
     *
     * @param app Reference to the Application composition root.
     */
    void begin(Application& app);

    // --- ITickable ---
    /** @brief Periodic tick handler. */
    void tick(uint32_t currentMillis) override;

    /**
     * @brief Check for a newer firmware version. Non-blocking.
     *
     * Validates preconditions (initialized, Idle state, manifest URL) and
     * transitions to Checking state. The full manifest-first check is
     * performed by performUpdateTask(); this standalone method is retained
     * for the MCP ota_check_now tool and returns false on both native and
     * hardware until a lightweight manifest-only check is wired.
     *
     * @return true if a new version is available, false otherwise.
     */
    bool checkForUpdate();

    /**
     * @brief Start the full OTA download + verify + flash pipeline.
     *
     * Launches a FreeRTOS task — returns immediately. Check getState()
     * for progress. On native builds, sets state to Error (no FreeRTOS).
     */
    void performUpdate();

    /**
     * @brief Get the current OTA state machine state.
     * @return Current OTAState value.
     */
    OTAState getState() const;

    /**
     * @brief Get the last OTA error string (from OTADownloadEngine).
     * @return Null-terminated C-string, or nullptr if no error.
     */
    const char* getLastOtaError() const;

    // -------------------------------------------------------------------------
    // Legacy Direct-Upload API (preserved for web upload route)
    // -------------------------------------------------------------------------

    /**
     * @brief Initiates the OTA update process (direct upload path).
     * @param size The total size of the firmware binary.
     * @param expectedMD5 The expected MD5 hash of the firmware for validation.
     * @return True if initialization succeeds.
     */
    bool beginUpdate(size_t size, const char* expectedMD5);

    /**
     * @brief Writes data from a stream to the OTA partition.
     * @param dataStream The stream containing the firmware binary.
     * @return The number of bytes written.
     */
    size_t writeStream(Stream& dataStream);

    /**
     * @brief Finalizes the OTA update and checks for MD5 validation success.
     * @return True if the update is complete and valid.
     */
    bool endUpdate();

    /**
     * @brief Blesses the current running firmware, cancelling any pending rollback.
     *        Should be called after critical subsystems (WiFi, FS) are operational.
     */
    void markAppValid();

    /**
     * @brief Triggers a rollback to the previous firmware partition and reboots.
     * @return true if a valid rollback partition was found and set as boot partition, false otherwise.
     */
    bool rollbackFirmware();

    /**
     * @brief Check whether a valid bootable inactive OTA partition exists for rollback.
     * @return true if an inactive OTA partition has a valid esp_app_desc_t header.
     */
    bool canRollback() const;

    /**
     * @brief Read the stored anti-rollback security version from NVS ("ota_security"/"sec_ver").
     * @return Stored security version (0 if unset).
     */
    uint32_t getStoredSecurityVersion() const;

    /**
     * @brief Check and update the NVS security version counter.
     *
     * Compares the compile-time SECURITY_VERSION against the stored NVS
     * value. Updates NVS if the compiled version is higher; fails closed
     * (returns false) if the compiled version is lower than stored.
     *
     * @return true if compiled SECURITY_VERSION >= stored, false on rollback violation.
     */
    bool checkSecurityVersion();

    /**
     * @brief Validate whether a channel string is in the supported allowlist
     *        ({"stable", "beta", "rc", "dev"}).
     * @param ch Candidate channel string.
     * @return true if ch is a valid channel name.
     */
    static bool isValidChannel(const char* ch);

    using PreRebootHook = void (*)(void* ctx);

    /**
     * @brief Set a synchronous pre-reboot hook to be executed before restarting the device.
     *        Fulfills EO-08 to allow subscribers time to complete their work.
     * @param hook Function to execute.
     * @param ctx  User context passed to the hook.
     */
    void setPreRebootHook(PreRebootHook hook, void* ctx = nullptr);

    // -------------------------------------------------------------------------
    // IMCPContributor Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Register OTA-specific MCP tools with the MCPToolRegistry.
     *
     * Registers: ota_get_status (read-only), ota_check_now (mutating),
     * and ota_trigger_update (mutating).
     *
     * @param registry The MCPToolRegistry to register tools with.
     */
    void registerMCPTools(MCPToolRegistry& registry) override;

    // -------------------------------------------------------------------------
    // IPreconditionContributor Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Register the OTA security warning precondition.
     */
    void registerPreconditions(IPreconditionRegistry& registry) override;

    // -------------------------------------------------------------------------
    // IWebContributor Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Register API routes for OTA update management.
     * @param server Reference to the PsychicHttpServer instance.
     */
    void registerRoutes(PsychicHttpServer& server) override;

    /**
     * @brief Register the OTA tab in the System sub-navigation.
     * @param registry  The ITabRegistry to register tabs with.
     */
    void registerTabs(ITabRegistry& registry) override {
        registry.addTab("OTA", "System", 50, nullptr, "/ota.js");
    }

    /**
     * @brief Return the API path prefix for body-size middleware matching.
     * @return "/api/ota"
     */
    const char* getApiPrefix() const override { return "/api/ota"; }

    /**
     * @brief Return the exact streaming upload path for body-size middleware exemption.
     * @return "/api/ota/upload"
     */
    const char* getUploadPath() const override { return "/api/ota/upload"; }

    /**
     * @brief PsychicHttp multipart upload handler for POST /api/ota/upload.
     *
     * Invoked per-chunk by PsychicHttp. Accumulates firmware bytes through
     * MbedTLSSignatureVerifier::update() and collects the signature field bytes
     * into _uploadSigBuf. Streams firmware directly into flash via Update.
     *
     * @param request  Incoming HTTP request context.
     * @param filename Multipart field name ("firmware" or "signature").
     * @param index    Byte offset of this chunk within the field.
     * @param data     Pointer to chunk data.
     * @param len      Number of bytes in this chunk.
     * @param final    True when this is the last chunk for this field.
     */
    esp_err_t handleSignedUpload(PsychicRequest* request,
                            const String& filename,
                            uint64_t index, uint8_t* data, size_t len, bool final);

    /**
     * @brief Verify signature and finalise OTA after all multipart fields received.
     * @param response  The response object to send the result on.
     */
    esp_err_t finaliseSignedUpload(PsychicResponse* response);

    // -------------------------------------------------------------------------
    // IConfigurable Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Return the unique config namespace for OTA settings.
     * @return "ota" — maps to /mod/ota.json on device filesystem.
     */
    const char* getConfigNamespace() const override;

    /**
     * @brief Return the current schema version for the OTA config format.
     * @return 5 — adds learnedManifestUrl for manifest URL resilience.
     */
    int getSchemaVersion() const override;

    /**
     * @brief Apply OTA configuration values from a parsed JSON section.
     *
     * Reads "channel", "autoCheck", "lastCheckedChannel", and "updatesEnabled"
     * from the provided section and applies them to internal state. Missing keys
     * fall back to safe defaults.
     *
     * @param section Read-only reference to the JSON object containing config keys.
     */
    void applyConfig(const JsonObject& section) override;

    /**
     * @brief Serialize current OTA configuration into a JSON section.
     *
     * Writes "channel", "autoCheck", "lastCheckedChannel", and "updatesEnabled"
     * into the provided section for persistence by ConfigManager.
     *
     * @param section Mutable reference to the target JSON object.
     */
    void serializeConfig(JsonObject& section) const override;

    /**
     * @brief Migrate OTA configuration from an older schema version.
     *
     * Handles v1→v2 migration by adding the lastCheckedChannel field.
     *
     * @param section   Mutable reference to the JSON config section.
     * @param fromVersion The stored schema version being migrated from.
     * @return true on success.
     */
    bool migrateConfig(JsonObject& section, int fromVersion) override;

    /**
     * @brief Reset OTA configuration to factory defaults.
     *
     * Sets channel to "stable", autoCheck to true, clears lastCheckedChannel,
     * and sets updatesEnabled to true.
     */
    void resetConfig() override;

private:
    // -------------------------------------------------------------------------
    // IConfigurable config state
    // -------------------------------------------------------------------------
    char                  _channel[16]            = "stable";
    std::atomic<bool>     _autoCheck{true};
    std::atomic<bool>     _checkOnBoot{true};     ///< Whether to run auto-check on boot
    std::atomic<bool>     _updatesEnabled{true};  ///< Master kill-switch for applying firmware updates
    char                  _lastCheckedChannel[16] = "";
    std::atomic<uint8_t>  _checkHour{3};          ///< Hour (0-23) at which daily auto-check fires
    char                  _learnedManifestUrl[256] = ""; ///< Learned manifest URL (persisted via IConfigurable)
    char                  _deviceAppName[33] = "esp32-app-foundation"; ///< Sanitised application name for OTA User-Agent identity

    // Scheduling state (not persisted — reset on each boot)
    uint32_t          _lastCheckDay   = 0;     ///< Unix day of last scheduled check (seconds/86400)
    Periodic          _lastCheckTimer;         ///< Timer for last check monitoring
    bool              _hasBootChecked = false; ///< Set true once the boot auto-check has fired
    std::atomic<bool> _silentCheck{false};     ///< True for auto-checks — suppresses transient error modals
    std::atomic<bool> _checkNowRequested{false}; ///< Deferred non-blocking check request flag

    // -------------------------------------------------------------------------
    // Legacy state
    // -------------------------------------------------------------------------
    size_t _expectedSize = 0;  // Tracks the total expected size for direct uploads

    // -------------------------------------------------------------------------
    // Signed web-upload state (per-request, reset at upload start)
    // -------------------------------------------------------------------------
    uint8_t               _uploadSigBuf[512] = {};    ///< Buffer for the .sig bytes from multipart upload
    size_t                _uploadSigLen   = 0;        ///< Number of valid bytes in _uploadSigBuf
    size_t                _uploadBinSize  = 0;        ///< Total firmware bytes received so far
    bool                  _uploadAborted  = false;    ///< Set true when a security check fails mid-upload
    std::atomic<bool>     _uploadInProgress{false};   ///< True while a manual upload session is active
    std::atomic<bool>     _uploadConflict{false};     ///< True when an upload is rejected due to concurrent OTA
    bool                  _uploadUpdateStarted = false; ///< True after Update.begin() succeeds for current upload
    uint16_t              _uploadHttpError = 500;     ///< HTTP status code to return on aborted upload
    const char*           _uploadErrorMsg = nullptr;  ///< Human-readable error message for aborted upload
    std::atomic<uint32_t> _uploadLastChunkMs{0};      ///< Timestamp (millis) of most recent upload chunk
    size_t                _uploadLastReportedBytes = 0; ///< Last _uploadBinSize at which progress was published
    MbedTLSSignatureVerifier* _uploadVerifier = nullptr; ///< Heap-allocated per upload, freed after use

    // -------------------------------------------------------------------------
    // Narrow stored refs — Transient Service Locator (ADR-39)
    // Application& is used only in begin() to extract these; never stored.
    // -------------------------------------------------------------------------
    const FrameworkConfig* _config        = nullptr;   ///< OTA secrets and repo config
    ConfigManager*         _configManager = nullptr;   ///< Config persistence + manifest
    EventBus*              _eventBus      = nullptr;   ///< Progress event publishing

    // -------------------------------------------------------------------------
    // Orchestrator state
    // -------------------------------------------------------------------------
    mutable std::recursive_mutex _stateMutex;
    std::atomic<OTAState>        _state{OTAState::Idle};   // Current state machine state
    std::atomic<const char*>     _lastOtaError{nullptr};   // Last error string from download engine (static literals)
    std::atomic<float>           _lastProgress{0.0f};      // Last progress fraction for API polling

    static constexpr size_t OTA_PROGRESS_RING_SIZE = 8;
    static constexpr size_t OTA_TERMINAL_RING_SIZE = 2;
    OTAProgressEvent _progressRing[OTA_PROGRESS_RING_SIZE]{};         // Fixed ring buffer for non-terminal progress events
    size_t           _progressRingHead = 0;
    OTAProgressEvent _terminalProgressRing[OTA_TERMINAL_RING_SIZE]{}; // Reserved ring buffer for terminal complete==true events
    size_t           _terminalRingHead = 0;
    bool             _lastTerminalPublished = false;
    bool             _lastTerminalSuccess   = false;
    bool             _hasPublishedProgress  = false;
    float            _lastPublishedProgress = 0.0f;
    uint32_t         _lastProgressPublishMs = 0;
    char             _lastPublishedStatus[64] = "";

    TaskHandle_t  _taskHandle   = nullptr;             // FreeRTOS task handle for download
    PreRebootHook _preRebootHook    = nullptr;         // Hook to execute before reboot
    void*         _preRebootHookCtx = nullptr;         // Context for pre-reboot hook

    // -------------------------------------------------------------------------
    // FreeRTOS task plumbing
    // -------------------------------------------------------------------------

    /**
     * @brief Persistent FreeRTOS task loop — blocks on TaskNotify between checks.
     *
     * Created once in begin() and kept alive for the device lifetime. Each
     * call to performUpdate() wakes this task via xTaskNotifyGive(). The task
     * then runs performUpdateTask() and returns to blocking sleep.
     *
     * @param param Pointer to the OTAUpdateManager instance.
     */
    static void otaTaskLoop(void* param);

    /**
     * @brief Null out _taskHandle.
     *
     * Called from the destructor before vTaskDeleteWithCaps() to ensure the
     * handle cannot be reused after the task is gone.
     */
    void clearTaskHandle_();

    /**
     * @brief Instance method running the full OTA pipeline inside the FreeRTOS task.
     *
     * Steps: Manifest fetch + verify → channel lookup → SemVer compare →
     * board asset lookup → snapshot config manifest → init verifier →
     * allocate WiFiClientSecure → configure engine → fetch signature →
     * download & flash → finalize → reboot.
     */
    void performUpdateTask();

    /**
     * @brief Publish an OTA progress event to the EventBus.
     *
     * Updates _lastProgress unconditionally, throttles non-terminal updates
     * (initial 0%, status change, >= 2% delta, or >= 250 ms elapsed), stores
     * the payload in the non-terminal or reserved terminal ring buffer, and
     * publishes on "ota.progress" after releasing _stateMutex.
     *
     * @param progress Download fraction (0.0 to 1.0).
     * @param status   Human-readable status message.
     * @param complete True when OTA cycle is finished.
     * @param success  True if OTA succeeded.
     */
    void publishProgress(float progress, const char* status, bool complete, bool success);

    /**
     * @brief Fetch manifest.json + manifest.json.sig, verify signature, and parse.
     *
     * URL fallback: tries the learned URL first (if non-empty), then the
     * compiled-in URL (_config->otaManifestUrl). For each URL:
     *   1. Download manifest.json into a static 4096-byte buffer
     *   2. Download manifest.json.sig into a 256-byte signature buffer
     *   3. Verify the signature using MbedTLSSignatureVerifier
     *   4. Parse the manifest into the output struct
     * If the verified manifest contains a manifestUrl that differs from the
     * current learned URL, update _learnedManifestUrl and persist via config.
     *
     * @param manifest [out] Parsed OTAManifest struct (populated on success).
     * @return true on success, false on failure (error state set internally).
     */
    bool fetchAndVerifyManifest_(OTAManifest& manifest);
};

#endif // WITH_OTA

