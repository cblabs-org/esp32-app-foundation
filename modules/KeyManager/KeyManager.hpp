/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/KeyManager/KeyManager.hpp
 * Description: Kernel service that provides an encrypted registry for storing
 *              and retrieving sensitive credentials (e.g. API keys).
 *              Each key entry carries optional ownership metadata
 *              (managedBy / exclusive) so the REST API and portal UI
 *              can enforce write-protection for module-managed keys.
 *              Implements IWebContributor for REST API routes under
 *              System → Keys sub-pill. Exposes GET/POST/DELETE /api/keys
 *              endpoints; GET never returns plaintext values.
 *
 * Exported Functions/Classes:
 * - KeyInfo: [Struct] Metadata descriptor returned by listKeysWithMetadata().
 * - KeyManager: [Class] Service provider for secure credential storage.
 *
 *   Lifecycle:
 *   - begin():                Initializes the KeyManager with a dependency-injected DeviceCrypto instance.
 *
 *   Credential Registry:
 *   - addKey():               Encrypts and stores a credential with optional ownership metadata.
 *   - getKeyById():           Retrieves and decrypts a credential.
 *   - deleteKey():            Removes a credential from the registry.
 *   - listKeys():             Returns a list of stored key IDs (no values).
 *   - listKeysWithMetadata(): Returns KeyInfo structs with id, hasValue, managedBy, exclusive.
 *   - isExclusive():          Checks whether a key is exclusively owned by a module.
 *
 *   IWebContributor (tab: "Keys", parent: "System", order: 20):
 *   - registerRoutes():       Register REST API routes
 *   - registerTabs():         Register "Keys" tab (parent: "System", order: 20) via ITabRegistry.
 */

#pragma once

#include <Arduino.h>
#include <string>
#include <stdint.h>
#include <memory>
#include <vector>
#include <mutex>
#include <ArduinoJson.h>
#include "DeviceCrypto.hpp"
#include "interfaces/IWebContributor.hpp"
#include "interfaces/IMCPContributor.hpp"
#include "interfaces/IOtaMaintenanceModule.hpp"
#include "ConfigRoot.hpp"

#define KEY_MANAGER_PATH (ConfigRoot::getEtcFilePath("keys.json").c_str()) ///< File path for key manager

/**
 * @brief Metadata descriptor for a single key entry.
 *
 * Returned by KeyManager::listKeysWithMetadata() for the GET /api/keys
 * response. Contains the key ID, whether a value exists, and optional
 * ownership attributes (managedBy / exclusive / systemLocked).
 */
struct KeyInfo {
    std::string id;        ///< Unique key identifier.
    bool hasValue;         ///< True if an encrypted value is stored.
    std::string managedBy; ///< Owning module name (empty if user-created).
    bool exclusive;        ///< True if the key is write-protected by its owner.
    bool systemLocked;     ///< True if the key is system-locked (un-bypassable over MCP/REST).
};

/**
 * @brief Kernel service providing an encrypted registry for credentials.
 *
 * Implements IWebContributor to register REST API routes for managing keys
 * via the web portal. Implements IMCPContributor to expose MCP tools over JSON-RPC.
 * GET /api/keys returns key metadata (never plaintext values). Keys may
 * carry ownership metadata (managedBy / exclusive / systemLocked) so the API and MCP server
 * can enforce write-protection for module-managed entries.
 */
class KeyManager : public IWebContributor, public IMCPContributor, public IOtaMaintenanceModule {
private:
    enum class MutationStatus {
        Ok,
        NotFound,
        SystemLocked,
        Exclusive,
        InvalidInput,
        CryptoNotInitialized,
        CryptoError,
        IoError
    };

    DeviceCrypto* _crypto = nullptr; ///< Pointer to injected DeviceCrypto service.

    /**
     * @brief Serializes registry file access and internal state.
     *
     * Lock hierarchy invariant:
     *   ConfigManager::_configMutex (50 ms timeout) -> KeyManager::_mutex (leaf).
     * DeviceCrypto::encrypt()/decrypt(), Redactor::registerSecret(), AUDIT(),
     * and future EventBus publishes (#389) MUST run strictly outside _mutex.
     */
    mutable std::mutex _mutex;
    
    /**
     * @brief Loads the JSON registry from the filesystem into a JsonDocument.
     * @param doc The JsonDocument to populate.
     * @return true if successful or if file doesn't exist yet, false on read error.
     */
    bool loadRegistry(JsonDocument& doc) const;

    /**
     * @brief Loads the JSON registry (caller must hold _mutex).
     */
    bool loadRegistryLocked(JsonDocument& doc) const;
    
    /**
     * @brief Saves the populated JsonDocument to the filesystem atomically.
     * @param doc The JsonDocument to save.
     * @return true on success, false on write error.
     */
    bool saveRegistry(const JsonDocument& doc) const;

    /**
     * @brief Saves the populated JsonDocument atomically (caller must hold _mutex).
     */
    bool saveRegistryLocked(const JsonDocument& doc) const;

    bool isExclusiveLocked(const char* id) const;
    std::string getOwnerLocked(const char* id) const;
    bool isSystemLockedLocked(const char* id) const;
    bool getKeyMetadataLocked(const char* id, KeyInfo& outInfo) const;
    bool addKeyLocked(const char* id, const char* encryptedValue,
                      const char* managedBy, bool exclusive, bool systemLocked);
    bool deleteKeyLocked(const char* id);

    MutationStatus addKeyGuarded(const char* id, const char* secret,
                                 const char* managedBy,
                                 bool hasExplicitExclusive, bool explicitExclusive,
                                 bool allowOwnerOverride,
                                 bool& outEffectiveExclusive,
                                 bool& outEffectiveSystemLocked,
                                 std::string& outOwner);
    MutationStatus deleteKeyGuarded(const char* id,
                                    const char* callerManagedBy,
                                    bool allowOwnerOverride,
                                    std::string& outOwner);

public:
    KeyManager() = default;
    /** @brief Destructor for KeyManager. */
    ~KeyManager() = default;

    /**
     * @brief Initializes the KeyManager.
     * @param crypto Pointer to the DeviceCrypto service used for encryption/decryption.
     */
    void begin(DeviceCrypto* crypto);

    /**
     * @brief Encrypts and stores a new credential in the registry.
     * @param id The unique identifier for the key.
     * @param secret The plaintext credential to store.
     * @param managedBy Optional owning module name (e.g. "WiFi", "Security").
     * @param exclusive If true, the key is write-protected via the REST API.
     * @param systemLocked If true, the key is un-bypassable over MCP/REST.
     * @return true if successfully stored, false on failure.
     */
    bool addKey(const char* id, const char* secret,
                const char* managedBy = nullptr, bool exclusive = false,
                bool systemLocked = false);

    /**
     * @brief Retrieves and decrypts a credential from the registry.
     * @param id The unique identifier for the key.
     * @return A standard string containing the decrypted plaintext. Empty if not found or error.
     */
    std::string getKeyById(const char* id) const;

    /**
     * @brief Deletes a credential from the registry.
     * @param id The unique identifier for the key.
     * @return true if successfully removed, false if not found or error.
     */
    bool deleteKey(const char* id);

    /**
     * @brief List all stored key IDs (never exposes plaintext values).
     * @return Vector of key ID strings.
     */
    std::vector<std::string> listKeys() const;

    /**
     * @brief List all stored keys with full ownership metadata.
     *
     * Used by the GET /api/keys endpoint to provide the portal UI with
     * managedBy / exclusive / systemLocked attributes for badge rendering.
     *
     * @return Vector of KeyInfo structs (empty if registry is empty or unreadable).
     */
    std::vector<KeyInfo> listKeysWithMetadata() const;

    /**
     * @brief Check whether a key is exclusively owned by a module.
     * @param id The unique identifier for the key.
     * @return true if the key exists and has exclusive=true, false otherwise.
     */
    bool isExclusive(const char* id) const;

    /**
     * @brief Get the owner (managedBy module name) of a stored key.
     * @param id The unique identifier for the key.
     * @return The managedBy string, or empty string if not set or key not found.
     */
    std::string getOwner(const char* id) const;

    /**
     * @brief Check whether a key is system-locked.
     * @param id The unique identifier for the key.
     * @return true if the key exists and has systemLocked=true, false otherwise.
     */
    bool isSystemLocked(const char* id) const;

    /**
     * @brief Retrieves the metadata for a single key without returning its plaintext value.
     * @param id The unique identifier for the key.
     * @param outInfo Reference to a KeyInfo struct to populate.
     * @return true if the key exists and metadata was populated, false otherwise.
     */
    bool getKeyMetadata(const char* id, KeyInfo& outInfo) const;

    // -------------------------------------------------------------------------
    // IMCPContributor Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Register key management MCP tools with the tool registry.
     * @param registry Reference to the MCPToolRegistry.
     */
    void registerMCPTools(MCPToolRegistry& registry) override;

    // -------------------------------------------------------------------------
    // IWebContributor Interface
    // -------------------------------------------------------------------------

    /**
     * @brief Register all REST API route handlers with the web server.
     * @param server Reference to the PsychicHttpServer instance.
     */
    void registerRoutes(PsychicHttpServer& server) override;

    /**
     * @brief Register the Keys tab in the System sub-navigation.
     * @param registry  The ITabRegistry to register tabs with.
     */
    void registerTabs(ITabRegistry& registry) override {
        registry.addTab("Keys", "System", 20);
    }

    /**
     * @brief Return the API path prefix for body-size middleware matching.
     * @return "/api/keys"
     */
    const char* getApiPrefix() const override { return "/api/keys"; }
};
