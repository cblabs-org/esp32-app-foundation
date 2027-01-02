/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: modules/KeyManager/KeyManager.cpp
 * Description: Kernel service implementation for storing and retrieving
 *              encrypted credentials via LittleFS.
 */

#include "KeyManager.hpp"
#include "Redactor.h"
#include "MCPToolRegistry.hpp"
#include <cerrno>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <stdio.h>
#include <unistd.h>
#include <vector>
#ifndef ESP_PLATFORM
#include <filesystem>
#endif

#include <PsychicHttp.h>

#include "platform/LogShim.h"
#include "Audit.h"

static constexpr const char* TAG = "KeyManager";

namespace {

constexpr const char* kRegistryFilename = "keys.json";
constexpr const char* kRegistryTmpFilename = "keys.json.tmp";

bool isExclusiveInDoc(const JsonDocument& doc, const char* id) {
    if (!id || strlen(id) == 0) return false;
    JsonVariantConst entry = doc[id];
    if (!entry.is<JsonObjectConst>()) return false;
    return entry["exclusive"] | false;
}

std::string getOwnerInDoc(const JsonDocument& doc, const char* id) {
    if (!id || strlen(id) == 0) return "";
    JsonVariantConst entry = doc[id];
    if (!entry.is<JsonObjectConst>()) return "";
    const char* mb = entry["managedBy"] | static_cast<const char*>(nullptr);
    return mb ? std::string(mb) : "";
}

bool isSystemLockedInDoc(const JsonDocument& doc, const char* id) {
    if (!id || strlen(id) == 0) return false;
    JsonVariantConst entry = doc[id];
    if (!entry.is<JsonObjectConst>()) return false;
    return entry["systemLocked"] | false;
}

void populateKeyInfo(const char* id, JsonVariantConst entry, KeyInfo& outInfo) {
    outInfo.id = id;
    if (entry.is<JsonObjectConst>()) {
        const char* val = entry["value"] | static_cast<const char*>(nullptr);
        outInfo.hasValue = (val != nullptr && strlen(val) > 0);
        const char* mb = entry["managedBy"] | static_cast<const char*>(nullptr);
        outInfo.managedBy = mb ? std::string(mb) : "";
        outInfo.exclusive = entry["exclusive"] | false;
        outInfo.systemLocked = entry["systemLocked"] | false;
    } else {
        outInfo.hasValue = true;
        outInfo.managedBy = "";
        outInfo.exclusive = false;
        outInfo.systemLocked = false;
    }
}

void writeKeyEntry(JsonDocument& doc, const char* id, const char* encryptedValue,
                   const char* managedBy, bool exclusive, bool systemLocked) {
    JsonObject entry = doc[id].to<JsonObject>();
    entry["value"] = encryptedValue;
    if (managedBy && strlen(managedBy) > 0) {
        entry["managedBy"] = managedBy;
        if (exclusive) {
            entry["exclusive"] = true;
        }
    }
    if (systemLocked) {
        entry["systemLocked"] = true;
    }
}

} // namespace

void KeyManager::begin(DeviceCrypto* crypto) {
    std::lock_guard<std::mutex> lock(_mutex);
    _crypto = crypto;

    const String tmpPath = ConfigRoot::getEtcFilePath(kRegistryTmpFilename);
    struct stat st;
    if (stat(tmpPath.c_str(), &st) == 0) {
        ESP_LOGW(TAG, "Removing orphaned temp registry file: %s", tmpPath.c_str());
        if (unlink(tmpPath.c_str()) != 0) {
            ESP_LOGE(TAG, "Failed to remove orphaned temp registry %s (errno=%d)",
                     tmpPath.c_str(), errno);
        }
    }

    ESP_LOGI(TAG, "Initialized with DeviceCrypto reference.");
}

bool KeyManager::loadRegistry(JsonDocument& doc) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return loadRegistryLocked(doc);
}

bool KeyManager::loadRegistryLocked(JsonDocument& doc) const {
    const String path = ConfigRoot::getEtcFilePath(kRegistryFilename);
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        return true; // Empty registry is valid initially
    }
    if (st.st_size <= 0) {
        ESP_LOGE(TAG, "Registry file is empty or has invalid size (%ld): %s",
                 static_cast<long>(st.st_size), path.c_str());
        return false;
    }
    FILE* file = fopen(path.c_str(), "r");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open registry for reading: %s (errno=%d)",
                 path.c_str(), errno);
        return false;
    }
    const size_t expectedSize = static_cast<size_t>(st.st_size);
    std::vector<char> buf(expectedSize);
    const size_t bytesRead = fread(buf.data(), 1, expectedSize, file);
    fclose(file);
    if (bytesRead != expectedSize) {
        ESP_LOGE(TAG, "Short read from registry %s: read %u of %u bytes",
                 path.c_str(), static_cast<unsigned>(bytesRead),
                 static_cast<unsigned>(expectedSize));
        return false;
    }
    DeserializationError error = deserializeJson(doc, buf.data(), expectedSize);

    if (error) {
        ESP_LOGE(TAG, "Failed to parse registry: %s", error.c_str());
        return false;
    }
    return true;
}

bool KeyManager::saveRegistry(const JsonDocument& doc) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return saveRegistryLocked(doc);
}

bool KeyManager::saveRegistryLocked(const JsonDocument& doc) const {
    // Ensure parent directory exists (fresh filesystem won't have system config dir)
#ifdef ESP_PLATFORM
    struct stat st;
    if (stat(ConfigRoot::getEtcPath(), &st) != 0) {
        mkdir(ConfigRoot::getEtcPath(), 0777);
    }
#else
    std::error_code ec;
    std::filesystem::create_directories(ConfigRoot::getEtcPath(), ec);
#endif
    const String path = ConfigRoot::getEtcFilePath(kRegistryFilename);
    const String tmpPath = ConfigRoot::getEtcFilePath(kRegistryTmpFilename);

    std::string out;
    serializeJson(doc, out);

    FILE* file = fopen(tmpPath.c_str(), "w");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open temp registry for writing: %s (errno=%d)",
                 tmpPath.c_str(), errno);
        return false;
    }

    const size_t written = fwrite(out.c_str(), 1, out.length(), file);
    if (written != out.length()) {
        ESP_LOGE(TAG, "Short write to temp registry %s: wrote %u of %u bytes (errno=%d)",
                 tmpPath.c_str(), static_cast<unsigned>(written),
                 static_cast<unsigned>(out.length()), errno);
        fclose(file);
        unlink(tmpPath.c_str());
        return false;
    }

    if (fflush(file) != 0) {
        ESP_LOGE(TAG, "Failed to flush temp registry %s (errno=%d)",
                 tmpPath.c_str(), errno);
        fclose(file);
        unlink(tmpPath.c_str());
        return false;
    }

    if (fsync(fileno(file)) != 0) {
        ESP_LOGE(TAG, "Failed to fsync temp registry %s (errno=%d)",
                 tmpPath.c_str(), errno);
        fclose(file);
        unlink(tmpPath.c_str());
        return false;
    }

    if (fclose(file) != 0) {
        ESP_LOGE(TAG, "Failed to close temp registry %s (errno=%d)",
                 tmpPath.c_str(), errno);
        unlink(tmpPath.c_str());
        return false;
    }

    // Atomic replacement: do NOT unlink(path) before rename().
    if (rename(tmpPath.c_str(), path.c_str()) != 0) {
        ESP_LOGE(TAG, "Failed to rename %s to %s (errno=%d)",
                 tmpPath.c_str(), path.c_str(), errno);
        unlink(tmpPath.c_str());
        return false;
    }

    return true;
}

bool KeyManager::addKeyLocked(const char* id, const char* encryptedValue,
                              const char* managedBy, bool exclusive, bool systemLocked) {
    JsonDocument doc;
    if (!loadRegistryLocked(doc)) {
        return false;
    }
    writeKeyEntry(doc, id, encryptedValue, managedBy, exclusive, systemLocked);
    return saveRegistryLocked(doc);
}

bool KeyManager::addKey(const char* id, const char* secret,
                        const char* managedBy, bool exclusive, bool systemLocked) {
    if (!id || strlen(id) == 0 || !secret || strlen(secret) == 0) {
        ESP_LOGE(TAG, "Invalid ID or Secret.");
        return false;
    }

    DeviceCrypto* crypto = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        crypto = _crypto;
    }
    if (!crypto) {
        ESP_LOGE(TAG, "DeviceCrypto not initialized.");
        return false;
    }

    // Encrypt strictly outside _mutex.
    size_t outLen = 0;
    std::unique_ptr<char[]> encrypted = crypto->encrypt(secret, strlen(secret), &outLen);
    if (!encrypted || outLen == 0) {
        ESP_LOGE(TAG, "Encryption failed for id: %s", id);
        return false;
    }

    bool saved = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        saved = addKeyLocked(id, encrypted.get(), managedBy, exclusive, systemLocked);
    }
    if (!saved) {
        return false;
    }

    ESP_LOGI(TAG, "Successfully stored encrypted key: %s", id);
    AUDIT("keys", "key_added", id);
    // Post-unlock notification site for #389 (EventBus publish)
    return true;
}

std::string KeyManager::getKeyById(const char* id) const {
    if (!id || strlen(id) == 0) {
        ESP_LOGW(TAG, "getKeyById() called with null/empty id");
        return "";
    }

    DeviceCrypto* crypto = nullptr;
    std::string ciphertext;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        crypto = _crypto;
        if (!crypto) {
            ESP_LOGE(TAG, "DeviceCrypto not initialized.");
            return "";
        }

        JsonDocument doc;
        if (!loadRegistryLocked(doc)) {
            return "";
        }

        if (!doc[id].is<JsonVariant>()) {
            ESP_LOGW(TAG, "Key not found: %s", id);
            return "";
        }

        // Read ciphertext from nested object format: {"value": "..."}
        JsonVariant entry = doc[id];
        const char* rawCiphertext = entry.is<JsonObject>()
            ? entry["value"].as<const char*>()
            : entry.as<const char*>();

        if (!rawCiphertext || strlen(rawCiphertext) == 0) {
            ESP_LOGE(TAG, "No ciphertext found for id: %s", id);
            return "";
        }
        ciphertext.assign(rawCiphertext);
    }

    // Decrypt and register with Redactor strictly outside _mutex.
    size_t outLen = 0;
    std::unique_ptr<char[]> decrypted = crypto->decrypt(ciphertext.c_str(), ciphertext.length(), &outLen);

    if (!decrypted || outLen == 0) {
        ESP_LOGE(TAG, "Decryption failed for id: %s", id);
        return "";
    }

    std::string result(decrypted.get(), outLen);
    // A Full or TooLong result means this key will NOT be redacted from logs.
    const auto redaction = Redactor::instance().registerSecret(std::string(result.c_str()));
    if (redaction == Redactor::RegisterResult::Full ||
        redaction == Redactor::RegisterResult::TooLong) {
        ESP_LOGE(TAG, "Key '%s' will NOT be redacted from logs: %s",
                 id, Redactor::describe(redaction));
    }
    return result;
}

bool KeyManager::deleteKeyLocked(const char* id) {
    JsonDocument doc;
    if (!loadRegistryLocked(doc)) {
        return false;
    }

    if (!doc[id].is<JsonVariant>()) {
        ESP_LOGW(TAG, "Key not found to delete: %s", id);
        return false;
    }

    doc.remove(id);
    return saveRegistryLocked(doc);
}

bool KeyManager::deleteKey(const char* id) {
    if (!id || strlen(id) == 0) {
        ESP_LOGW(TAG, "deleteKey() called with null/empty id");
        return false;
    }

    bool deleted = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        deleted = deleteKeyLocked(id);
    }
    if (!deleted) {
        return false;
    }

    ESP_LOGI(TAG, "Successfully deleted key: %s", id);
    AUDIT("keys", "key_deleted", id);
    // Post-unlock notification site for #389 (EventBus publish)
    return true;
}

KeyManager::MutationStatus KeyManager::addKeyGuarded(const char* id, const char* secret,
                                                     const char* managedBy,
                                                     bool hasExplicitExclusive, bool explicitExclusive,
                                                     bool allowOwnerOverride,
                                                     bool& outEffectiveExclusive,
                                                     bool& outEffectiveSystemLocked,
                                                     std::string& outOwner) {
    outEffectiveExclusive = false;
    outEffectiveSystemLocked = false;
    outOwner.clear();

    if (!id || strlen(id) == 0 || !secret || strlen(secret) == 0) {
        return MutationStatus::InvalidInput;
    }

    DeviceCrypto* crypto = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        crypto = _crypto;
    }
    if (!crypto) {
        ESP_LOGE(TAG, "DeviceCrypto not initialized.");
        return MutationStatus::CryptoNotInitialized;
    }

    // Encrypt strictly outside _mutex.
    size_t outLen = 0;
    std::unique_ptr<char[]> encrypted = crypto->encrypt(secret, strlen(secret), &outLen);
    if (!encrypted || outLen == 0) {
        ESP_LOGE(TAG, "Encryption failed for id: %s", id);
        return MutationStatus::CryptoError;
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        JsonDocument doc;
        if (!loadRegistryLocked(doc)) {
            return MutationStatus::IoError;
        }

        if (isSystemLockedInDoc(doc, id)) {
            return MutationStatus::SystemLocked;
        }

        const bool existingExclusive = isExclusiveInDoc(doc, id);
        if (existingExclusive) {
            outOwner = getOwnerInDoc(doc, id);
            if (!allowOwnerOverride || !managedBy || outOwner != managedBy) {
                return MutationStatus::Exclusive;
            }
        }

        outEffectiveExclusive = hasExplicitExclusive
            ? explicitExclusive
            : (existingExclusive || (managedBy && strlen(managedBy) > 0));
        outEffectiveSystemLocked = isSystemLockedInDoc(doc, id);

        writeKeyEntry(doc, id, encrypted.get(), managedBy,
                      outEffectiveExclusive, outEffectiveSystemLocked);
        if (!saveRegistryLocked(doc)) {
            return MutationStatus::IoError;
        }
    }

    ESP_LOGI(TAG, "Successfully stored encrypted key: %s", id);
    AUDIT("keys", "key_added", id);
    // Post-unlock notification site for #389 (EventBus publish)
    return MutationStatus::Ok;
}

KeyManager::MutationStatus KeyManager::deleteKeyGuarded(const char* id,
                                                        const char* callerManagedBy,
                                                        bool allowOwnerOverride,
                                                        std::string& outOwner) {
    outOwner.clear();
    if (!id || strlen(id) == 0) {
        return MutationStatus::InvalidInput;
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        JsonDocument doc;
        if (!loadRegistryLocked(doc)) {
            return MutationStatus::IoError;
        }

        if (isSystemLockedInDoc(doc, id)) {
            return MutationStatus::SystemLocked;
        }

        if (isExclusiveInDoc(doc, id)) {
            outOwner = getOwnerInDoc(doc, id);
            if (!allowOwnerOverride || !callerManagedBy || outOwner != callerManagedBy) {
                return MutationStatus::Exclusive;
            }
        }

        if (!doc[id].is<JsonVariant>()) {
            ESP_LOGW(TAG, "Key not found to delete: %s", id);
            return MutationStatus::NotFound;
        }

        doc.remove(id);
        if (!saveRegistryLocked(doc)) {
            return MutationStatus::IoError;
        }
    }

    ESP_LOGI(TAG, "Successfully deleted key: %s", id);
    AUDIT("keys", "key_deleted", id);
    // Post-unlock notification site for #389 (EventBus publish)
    return MutationStatus::Ok;
}

// =============================================================================
// Key Listing & Metadata Queries
// =============================================================================

/**
 * @brief List all stored key IDs without exposing plaintext values.
 *
 * Loads the registry and iterates over all key-value pairs, extracting
 * only the key names. Retained for backward compatibility with modules
 * that only need IDs.
 *
 * @return Vector of key ID strings (empty if registry is empty or unreadable).
 */
std::vector<std::string> KeyManager::listKeys() const {
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<std::string> ids;
    JsonDocument doc;
    if (!loadRegistryLocked(doc)) {
        return ids;
    }

    JsonObject obj = doc.as<JsonObject>();
    for (JsonPair pair : obj) {
        ids.push_back(std::string(pair.key().c_str()));
    }
    return ids;
}

/**
 * @brief List all stored keys with full ownership metadata.
 *
 * Iterates the registry extracting id, hasValue, managedBy, and exclusive
 * for each entry.  Used by the GET /api/keys REST handler to populate
 * the portal Keys tab with badge and protection information.
 *
 * @return Vector of KeyInfo structs (empty if registry is empty or unreadable).
 */
std::vector<KeyInfo> KeyManager::listKeysWithMetadata() const {
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<KeyInfo> result;
    JsonDocument doc;
    if (!loadRegistryLocked(doc)) {
        return result;
    }

    JsonObject obj = doc.as<JsonObject>();
    for (JsonPair pair : obj) {
        KeyInfo info;
        populateKeyInfo(pair.key().c_str(), pair.value(), info);
        result.push_back(info);
    }
    return result;
}

/**
 * @brief Check whether a key is exclusively owned by a module.
 *
 * Loads the registry and inspects the exclusive flag on the entry.
 * Used by POST and DELETE REST handlers to reject writes to
 * module-managed keys with 403.
 *
 * @param id The unique identifier for the key.
 * @return true if the key exists and has exclusive=true, false otherwise.
 */
bool KeyManager::isExclusiveLocked(const char* id) const {
    if (!id || strlen(id) == 0) return false;

    JsonDocument doc;
    if (!loadRegistryLocked(doc)) return false;
    return isExclusiveInDoc(doc, id);
}

bool KeyManager::isExclusive(const char* id) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return isExclusiveLocked(id);
}

/**
 * @brief Get the owner (managedBy module name) of a stored key.
 *
 * @param id The unique identifier for the key.
 * @return The managedBy string, or empty string if not set or key not found.
 */
std::string KeyManager::getOwnerLocked(const char* id) const {
    if (!id || strlen(id) == 0) return "";

    JsonDocument doc;
    if (!loadRegistryLocked(doc)) return "";
    return getOwnerInDoc(doc, id);
}

std::string KeyManager::getOwner(const char* id) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return getOwnerLocked(id);
}

/**
 * @brief Check whether a key is system-locked.
 *
 * @param id The unique identifier for the key.
 * @return true if the key exists and has systemLocked=true, false otherwise.
 */
bool KeyManager::isSystemLockedLocked(const char* id) const {
    if (!id || strlen(id) == 0) return false;

    JsonDocument doc;
    if (!loadRegistryLocked(doc)) return false;
    return isSystemLockedInDoc(doc, id);
}

bool KeyManager::isSystemLocked(const char* id) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return isSystemLockedLocked(id);
}

/**
 * @brief Retrieves the metadata for a single key without returning its plaintext value.
 *
 * @param id The unique identifier for the key.
 * @param outInfo Reference to a KeyInfo struct to populate.
 * @return true if the key exists and metadata was populated, false otherwise.
 */
bool KeyManager::getKeyMetadataLocked(const char* id, KeyInfo& outInfo) const {
    if (!id || strlen(id) == 0) return false;

    JsonDocument doc;
    if (!loadRegistryLocked(doc)) return false;
    if (!doc[id].is<JsonVariant>()) return false;

    populateKeyInfo(id, doc[id], outInfo);
    return true;
}

bool KeyManager::getKeyMetadata(const char* id, KeyInfo& outInfo) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return getKeyMetadataLocked(id, outInfo);
}

// =============================================================================
// IWebContributor — REST API Routes
// =============================================================================

/**
 * @brief Register key management REST API routes with the web server.
 *
 * Registers three endpoints under /api/keys for CRUD operations on the
 * encrypted key vault. All route handler bodies are guarded by
 * since ESPAsyncWebServer is unavailable in the
 * native GoogleTest runner.
 *
 * Routes:
 * - GET    /api/keys        → list key IDs with hasValue flag (never plaintext)
 * - POST   /api/keys        → add or update a key {id, value} — 1KB body limit
 * - DELETE /api/keys?id=xxx → delete a key by ID
 *
 * @param server Reference to the AsyncWebServer instance.
 */
void KeyManager::registerRoutes(PsychicHttpServer& server) {
    // --- GET /api/keys — list all stored keys with ownership metadata ---
    server.on("/api/keys", HTTP_GET, [this](PsychicRequest* request, PsychicResponse* response) {
        JsonDocument doc;
        JsonArray keysArr = doc.to<JsonArray>();

        std::vector<KeyInfo> keys = listKeysWithMetadata();
        for (const auto& ki : keys) {
            JsonObject entry = keysArr.add<JsonObject>();
            entry["id"] = ki.id;
            entry["hasValue"] = ki.hasValue;
            if (!ki.managedBy.empty()) {
                entry["managedBy"] = ki.managedBy;
            }
            if (ki.exclusive) {
                entry["exclusive"] = true;
            }
            if (ki.systemLocked) {
                entry["systemLocked"] = true;
            }
        }

        std::string output;
        serializeJson(doc, output);
        response->send(200, "application/json", output.c_str());
        return ESP_OK;
    });

    // --- POST /api/keys — add or update a key ---
    server.on("/api/keys", HTTP_POST,
        [this](PsychicRequest* request, PsychicResponse* response) {
            if (request->contentLength() > 1024) {
                response->send(413, "application/json", "{\"error\":\"Payload too large\"}");
                return ESP_FAIL;
            }

            const char* body = request->bodyCStr();
            if (!body || strlen(body) == 0) {
                response->send(400, "application/json", "{\"error\":\"Missing body\"}");
                return ESP_FAIL;
            }

            JsonDocument doc;
            DeserializationError err = deserializeJson(doc, body);

            if (err) {
                response->send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
                return ESP_FAIL;
            }

            const char* id = doc["id"] | static_cast<const char*>(nullptr);
            const char* value = doc["value"] | static_cast<const char*>(nullptr);

            if (!id || strlen(id) == 0 || !value || strlen(value) == 0) {
                response->send(400, "application/json", "{\"error\":\"Missing 'id' or 'value'\"}");
                return ESP_FAIL;
            }

            // Key name length guard — prevent excessively long identifiers
            if (strlen(id) > 64) {
                response->send(400, "application/json", "{\"error\":\"Key name too long (max 64 chars)\"}");
                return ESP_FAIL;
            }

            // Atomically check protection flags and write key under _mutex
            bool effectiveExclusive = false;
            bool effectiveSystemLocked = false;
            std::string owner;
            const MutationStatus status = addKeyGuarded(
                id, value, nullptr, false, false, false,
                effectiveExclusive, effectiveSystemLocked, owner);
            if (status == MutationStatus::SystemLocked) {
                response->send(403, "application/json",
                    "{\"error\":\"Key is system locked and cannot be modified\"}");
                return ESP_FAIL;
            }
            if (status == MutationStatus::Exclusive) {
                response->send(403, "application/json",
                    "{\"error\":\"Key is exclusively managed by its owning module\"}");
                return ESP_FAIL;
            }

            if (status == MutationStatus::Ok) {
                response->send(200, "application/json", "{\"status\":\"ok\"}");
            } else {
                response->send(500, "application/json", "{\"error\":\"Failed to store key\"}");
            }
            return ESP_OK;
        }
    );

    // --- DELETE /api/keys?id=xxx — delete a key by ID ---
    server.on("/api/keys", HTTP_DELETE, [this](PsychicRequest* request, PsychicResponse* response) {
        if (!request->hasParam("id")) {
            response->send(400, "application/json", "{\"error\":\"Missing 'id' parameter\"}");
            return ESP_FAIL;
        }

        std::string id = request->getParam("id")->value().c_str();
        if (id.empty()) {
            response->send(400, "application/json", "{\"error\":\"Empty 'id' parameter\"}");
            return ESP_FAIL;
        }

        // Atomically check protection flags and delete key under _mutex
        std::string owner;
        const MutationStatus status = deleteKeyGuarded(id.c_str(), nullptr, false, owner);
        if (status == MutationStatus::SystemLocked) {
            response->send(403, "application/json",
                "{\"error\":\"Key is system locked and cannot be modified\"}");
            return ESP_FAIL;
        }
        if (status == MutationStatus::Exclusive) {
            response->send(403, "application/json",
                "{\"error\":\"Key is exclusively managed by its owning module\"}");
            return ESP_FAIL;
        }

        if (status == MutationStatus::Ok) {
            response->send(200, "application/json", "{\"status\":\"ok\"}");
        } else {
            response->send(404, "application/json", "{\"error\":\"Key not found\"}");
        }
        return ESP_OK;
    });
}

// =============================================================================
// IMCPContributor — MCP Tool Registration
// =============================================================================

void KeyManager::registerMCPTools(MCPToolRegistry& registry) {
    // --- key_list: list all stored key IDs with metadata ---
    static constexpr char kKeyListSchema[] =
        R"({"type":"object","properties":{}})";

    registry.addTool("key_list",
        "List all stored key IDs with ownership and lock metadata",
        kKeyListSchema,
        [](void* context, JsonObject& /*args*/, JsonObject& result) {
        KeyManager* self = static_cast<KeyManager*>(context);
        JsonArray keysArr = result["keys"].to<JsonArray>();

        std::vector<KeyInfo> keys = self->listKeysWithMetadata();
        for (const auto& ki : keys) {
            JsonObject entry = keysArr.add<JsonObject>();
            entry["id"] = ki.id;
            entry["hasValue"] = ki.hasValue;
            if (!ki.managedBy.empty()) {
                entry["managedBy"] = ki.managedBy;
            }
            if (ki.exclusive) {
                entry["exclusive"] = true;
            }
            if (ki.systemLocked) {
                entry["systemLocked"] = true;
            }
        }
    }, this, false);

    // --- key_get: retrieve key metadata for a single key (never plaintext) ---
    static constexpr char kKeyGetSchema[] =
        R"({"type":"object","properties":{"id":{"type":"string","description":"Unique key identifier"}},"required":["id"]})";

    registry.addTool("key_get",
        "Retrieve metadata for a single stored key",
        kKeyGetSchema,
        [](void* context, JsonObject& args, JsonObject& result) {
            KeyManager* self = static_cast<KeyManager*>(context);
            const char* id = args["id"] | static_cast<const char*>(nullptr);
            if (!id || strlen(id) == 0) {
                result["success"] = false;
                result["error"] = "Missing or empty 'id' parameter";
                return;
            }

            KeyInfo info;
            if (!self->getKeyMetadata(id, info)) {
                result["success"] = false;
                result["error"] = "Key not found";
                return;
            }

            result["success"] = true;
            result["id"] = info.id;
            result["hasValue"] = info.hasValue;
            if (!info.managedBy.empty()) {
                result["managedBy"] = info.managedBy;
            }
            if (info.exclusive) {
                result["exclusive"] = true;
            }
            if (info.systemLocked) {
                result["systemLocked"] = true;
            }
        }, this, false);

    // --- key_add: add or update an encrypted key ---
    static constexpr char kKeyAddSchema[] =
        R"json({"type":"object","properties":{"id":{"type":"string","description":"Unique key identifier (max 64 chars)"},"value":{"type":"string","description":"Plaintext credential value to encrypt and store (max 1024 chars)"},"managedBy":{"type":"string","description":"Optional owning module name (e.g. WiFi, Security)"},"exclusive":{"type":"boolean","description":"If true, key is write-protected by its owner"}},"required":["id","value"]})json";

    registry.addTool("key_add",
        "Encrypt and store a new key or update an existing key",
        kKeyAddSchema,
        [](void* context, JsonObject& args, JsonObject& result) {
            KeyManager* self = static_cast<KeyManager*>(context);
            const char* id = args["id"] | static_cast<const char*>(nullptr);
            const char* value = args["value"] | static_cast<const char*>(nullptr);

            if (!id || strlen(id) == 0 || !value || strlen(value) == 0) {
                result["success"] = false;
                result["error"] = "Missing or empty 'id' or 'value' parameter";
                return;
            }

            if (strlen(id) > 64) {
                result["success"] = false;
                result["error"] = "Key ID exceeds maximum length of 64 characters";
                return;
            }

            if (strlen(value) > 1024) {
                result["success"] = false;
                result["error"] = "Key value exceeds maximum length of 1024 characters";
                return;
            }

            const char* managedBy = args["managedBy"] | static_cast<const char*>(nullptr);
            const bool hasExplicitExclusive = args["exclusive"].is<bool>();
            const bool explicitExclusive = hasExplicitExclusive ? args["exclusive"].as<bool>() : false;

            bool effectiveExclusive = false;
            bool effectiveSystemLocked = false;
            std::string owner;
            const MutationStatus status = self->addKeyGuarded(
                id, value, managedBy,
                hasExplicitExclusive, explicitExclusive,
                true,
                effectiveExclusive, effectiveSystemLocked, owner);

            if (status == MutationStatus::SystemLocked) {
                result["success"] = false;
                result["error"] = "Key is system locked and cannot be modified";
                return;
            }
            if (status == MutationStatus::Exclusive) {
                result["success"] = false;
                result["error"] = "Key is exclusively managed by " + owner;
                return;
            }

            if (status == MutationStatus::Ok) {
                result["success"] = true;
                result["id"] = id;
                result["hasValue"] = true;
                if (managedBy && strlen(managedBy) > 0) result["managedBy"] = managedBy;
                if (effectiveExclusive) result["exclusive"] = true;
                if (effectiveSystemLocked) result["systemLocked"] = true;
            } else {
                result["success"] = false;
                result["error"] = "Failed to store key";
            }
        }, this, true);

    // --- key_delete: delete an encrypted key ---
    static constexpr char kKeyDeleteSchema[] =
        R"json({"type":"object","properties":{"id":{"type":"string","description":"Unique key identifier (max 64 chars)"},"managedBy":{"type":"string","description":"Owning module name matching getOwner(id) if key is exclusive"}},"required":["id"]})json";

    registry.addTool("key_delete",
        "Delete an encrypted key from the registry",
        kKeyDeleteSchema,
        [](void* context, JsonObject& args, JsonObject& result) {
            KeyManager* self = static_cast<KeyManager*>(context);
            const char* id = args["id"] | static_cast<const char*>(nullptr);

            if (!id || strlen(id) == 0) {
                result["success"] = false;
                result["error"] = "Missing or empty 'id' parameter";
                return;
            }

            if (strlen(id) > 64) {
                result["success"] = false;
                result["error"] = "Key ID exceeds maximum length of 64 characters";
                return;
            }

            const char* callerOwner = args["managedBy"] | static_cast<const char*>(nullptr);
            std::string owner;
            const MutationStatus status = self->deleteKeyGuarded(id, callerOwner, true, owner);

            if (status == MutationStatus::SystemLocked) {
                result["success"] = false;
                result["error"] = "Key is system locked and cannot be deleted";
                return;
            }
            if (status == MutationStatus::Exclusive) {
                result["success"] = false;
                result["error"] = "Key is exclusively managed by " + owner;
                return;
            }

            if (status == MutationStatus::Ok) {
                result["success"] = true;
            } else {
                result["success"] = false;
                result["error"] = "Key not found or delete failed";
            }
        }, this, true);
}
