/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * Test: test/test_unit/test_keyManager/test_keyManager.cpp
 * Description: Implementation of MockDeviceCrypto, KeyManagerTest classes.
 */

#include <gtest/gtest.h>
#include <unistd.h>
#include "KeyManager.hpp"
#include "DeviceCrypto.hpp"
#include "MCPToolRegistry.hpp"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <vector>

/**
 * @brief Mock implementation of DeviceCrypto for testing round-trip.
 */
class MockDeviceCrypto : public DeviceCrypto {
public:
    std::unique_ptr<char[]> encrypt(const char* plaintext, size_t inputLen, size_t* outLen) override {
        if (!plaintext || inputLen == 0) {
            if (outLen) *outLen = 0;
            return nullptr;
        }
        std::string enc = "ENC:" + std::string(plaintext, inputLen);
        if (outLen) *outLen = enc.length();
        char* buf = new char[enc.length() + 1];
        strcpy(buf, enc.c_str());
        return std::unique_ptr<char[]>(buf);
    }

    std::unique_ptr<char[]> decrypt(const char* ciphertext, size_t inputLen, size_t* outLen) override {
        if (!ciphertext || inputLen == 0) {
            if (outLen) *outLen = 0;
            return nullptr;
        }
        std::string ct(ciphertext, inputLen);
        if (ct.find("ENC:") == 0) {
            std::string pt = ct.substr(4);
            if (outLen) *outLen = pt.length();
            char* buf = new char[pt.length() + 1];
            strcpy(buf, pt.c_str());
            return std::unique_ptr<char[]>(buf);
        }
        if (outLen) *outLen = 0;
        return nullptr;
    }
};

class KeyManagerTest : public ::testing::Test {
protected:
    KeyManager keyManager;
    MockDeviceCrypto mockCrypto;

    void SetUp() override {
        const String path = ConfigRoot::getEtcFilePath("keys.json");
        const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");
        rmdir(tmpPath.c_str());
        unlink(tmpPath.c_str());
        unlink(path.c_str());
        keyManager.begin(&mockCrypto);
    }

    void TearDown() override {
        const String path = ConfigRoot::getEtcFilePath("keys.json");
        const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");
        rmdir(tmpPath.c_str());
        unlink(tmpPath.c_str());
        unlink(path.c_str());
    }
};

// =============================================================================
// Original Tests (updated for nested JSON format)
// =============================================================================

TEST_F(KeyManagerTest, AddAndRetrieveKey) {
    EXPECT_TRUE(keyManager.addKey("api_token", "super_secret_token"));
    
    std::string retrieved = keyManager.getKeyById("api_token");
    EXPECT_EQ(retrieved, "super_secret_token");
}

TEST_F(KeyManagerTest, RetrieveEmptyKey) {
    EXPECT_EQ(keyManager.getKeyById("non_existent"), "");
}

TEST_F(KeyManagerTest, DeleteKey) {
    EXPECT_TRUE(keyManager.addKey("to_delete", "secret_value"));
    EXPECT_EQ(keyManager.getKeyById("to_delete"), "secret_value");

    EXPECT_TRUE(keyManager.deleteKey("to_delete"));
    EXPECT_EQ(keyManager.getKeyById("to_delete"), "");
    
    EXPECT_FALSE(keyManager.deleteKey("to_delete")); // Should return false as it's already deleted
}

TEST_F(KeyManagerTest, PersistsAcrossInstances) {
    EXPECT_TRUE(keyManager.addKey("persistent_key", "persistent_secret"));
    
    KeyManager newInstance;
    newInstance.begin(&mockCrypto);
    
    EXPECT_EQ(newInstance.getKeyById("persistent_key"), "persistent_secret");
}

TEST_F(KeyManagerTest, AddKeyNullptrId) {
    EXPECT_FALSE(keyManager.addKey(nullptr, "secret"));
}

TEST_F(KeyManagerTest, AddKeyEmptyId) {
    EXPECT_FALSE(keyManager.addKey("", "secret"));
}

TEST_F(KeyManagerTest, AddKeyNullptrSecret) {
    EXPECT_FALSE(keyManager.addKey("mykey", nullptr));
}

TEST_F(KeyManagerTest, GetKeyByIdNullptr) {
    EXPECT_EQ(keyManager.getKeyById(nullptr), "");
}

TEST_F(KeyManagerTest, GetKeyByIdNonExistent) {
    EXPECT_EQ(keyManager.getKeyById("non_existent_key_2"), "");
}

TEST_F(KeyManagerTest, DeleteKeyNullptr) {
    EXPECT_FALSE(keyManager.deleteKey(nullptr));
}

TEST_F(KeyManagerTest, DeleteKeyNonExistent) {
    EXPECT_FALSE(keyManager.deleteKey("no-such-key"));
}

// =============================================================================
// Ownership Metadata Tests
// =============================================================================

TEST_F(KeyManagerTest, AddKeyWithMetadata_RoundTrip) {
    // Store a key with ownership metadata
    EXPECT_TRUE(keyManager.addKey("wifi_password", "my_secret_pass", "WiFi", true));

    // Value should still decrypt correctly
    std::string retrieved = keyManager.getKeyById("wifi_password");
    EXPECT_EQ(retrieved, "my_secret_pass");
}

TEST_F(KeyManagerTest, AddKeyWithMetadata_IsExclusive) {
    EXPECT_TRUE(keyManager.addKey("wifi_password", "pass123", "WiFi", true));

    EXPECT_TRUE(keyManager.isExclusive("wifi_password"));
}

TEST_F(KeyManagerTest, AddKeyWithoutMetadata_NotExclusive) {
    EXPECT_TRUE(keyManager.addKey("api_token", "secret123"));

    EXPECT_FALSE(keyManager.isExclusive("api_token"));
}

TEST_F(KeyManagerTest, IsExclusive_NonExistentKey) {
    EXPECT_FALSE(keyManager.isExclusive("does_not_exist"));
}

TEST_F(KeyManagerTest, IsExclusive_NullKey) {
    EXPECT_FALSE(keyManager.isExclusive(nullptr));
}

TEST_F(KeyManagerTest, IsExclusive_EmptyKey) {
    EXPECT_FALSE(keyManager.isExclusive(""));
}

TEST_F(KeyManagerTest, AddKeyWithManagedByButNotExclusive) {
    // managedBy set but exclusive=false — should not be exclusive
    EXPECT_TRUE(keyManager.addKey("shared_key", "val", "SomeModule", false));

    EXPECT_FALSE(keyManager.isExclusive("shared_key"));
}

TEST_F(KeyManagerTest, ListKeysWithMetadata_MixedKeys) {
    // Add a mix of managed and unmanaged keys
    EXPECT_TRUE(keyManager.addKey("wifi_password", "pass1", "WiFi", true));
    EXPECT_TRUE(keyManager.addKey("portal_hash", "hash1", "Security", true));
    EXPECT_TRUE(keyManager.addKey("user_api_key", "key1"));

    auto keys = keyManager.listKeysWithMetadata();
    EXPECT_EQ(keys.size(), 3u);

    // Find each key and verify metadata
    bool foundWifi = false, foundHash = false, foundUser = false;
    for (const auto& k : keys) {
        if (k.id == "wifi_password") {
            foundWifi = true;
            EXPECT_TRUE(k.hasValue);
            EXPECT_EQ(k.managedBy, "WiFi");
            EXPECT_TRUE(k.exclusive);
        } else if (k.id == "portal_hash") {
            foundHash = true;
            EXPECT_TRUE(k.hasValue);
            EXPECT_EQ(k.managedBy, "Security");
            EXPECT_TRUE(k.exclusive);
        } else if (k.id == "user_api_key") {
            foundUser = true;
            EXPECT_TRUE(k.hasValue);
            EXPECT_EQ(k.managedBy, "");
            EXPECT_FALSE(k.exclusive);
        }
    }
    EXPECT_TRUE(foundWifi);
    EXPECT_TRUE(foundHash);
    EXPECT_TRUE(foundUser);
}

TEST_F(KeyManagerTest, ListKeysWithMetadata_EmptyRegistry) {
    auto keys = keyManager.listKeysWithMetadata();
    EXPECT_TRUE(keys.empty());
}

TEST_F(KeyManagerTest, ListKeysWithMetadata_AttributedNonExclusive) {
    // managedBy set but not exclusive — should have managedBy but not exclusive
    EXPECT_TRUE(keyManager.addKey("shared_key", "val", "Analytics", false));

    auto keys = keyManager.listKeysWithMetadata();
    ASSERT_EQ(keys.size(), 1u);
    EXPECT_EQ(keys[0].id, "shared_key");
    EXPECT_EQ(keys[0].managedBy, "Analytics");
    EXPECT_FALSE(keys[0].exclusive);
}

TEST_F(KeyManagerTest, OverwriteKey_PreservesNewMetadata) {
    // First write without metadata
    EXPECT_TRUE(keyManager.addKey("evolving_key", "v1"));
    EXPECT_FALSE(keyManager.isExclusive("evolving_key"));

    // Overwrite with metadata
    EXPECT_TRUE(keyManager.addKey("evolving_key", "v2", "Module", true));
    EXPECT_TRUE(keyManager.isExclusive("evolving_key"));
    EXPECT_EQ(keyManager.getKeyById("evolving_key"), "v2");
}

TEST_F(KeyManagerTest, MetadataPersistsAcrossInstances) {
    EXPECT_TRUE(keyManager.addKey("persistent_managed", "secret", "WiFi", true));

    KeyManager newInstance;
    newInstance.begin(&mockCrypto);

    EXPECT_TRUE(newInstance.isExclusive("persistent_managed"));
    EXPECT_EQ(newInstance.getKeyById("persistent_managed"), "secret");

    auto keys = newInstance.listKeysWithMetadata();
    ASSERT_EQ(keys.size(), 1u);
    EXPECT_EQ(keys[0].managedBy, "WiFi");
    EXPECT_TRUE(keys[0].exclusive);
}

// =============================================================================
// SystemLocked & getOwner Tests
// =============================================================================

TEST_F(KeyManagerTest, SystemLockedKey_StorageAndQuery) {
    EXPECT_TRUE(keyManager.addKey("wifi_password", "pass123", "WiFi", true, true));

    EXPECT_TRUE(keyManager.isExclusive("wifi_password"));
    EXPECT_TRUE(keyManager.isSystemLocked("wifi_password"));
    EXPECT_EQ(keyManager.getOwner("wifi_password"), "WiFi");

    auto keys = keyManager.listKeysWithMetadata();
    ASSERT_EQ(keys.size(), 1u);
    EXPECT_TRUE(keys[0].systemLocked);
    EXPECT_TRUE(keys[0].exclusive);
    EXPECT_EQ(keys[0].managedBy, "WiFi");
}

TEST_F(KeyManagerTest, NonSystemLockedKey_IsSystemLockedReturnsFalse) {
    EXPECT_TRUE(keyManager.addKey("app_key", "val123", "App", true, false));

    EXPECT_TRUE(keyManager.isExclusive("app_key"));
    EXPECT_FALSE(keyManager.isSystemLocked("app_key"));
    EXPECT_EQ(keyManager.getOwner("app_key"), "App");
}

TEST_F(KeyManagerTest, GetOwner_UnmanagedOrNonExistent) {
    EXPECT_TRUE(keyManager.addKey("unmanaged", "val"));
    EXPECT_EQ(keyManager.getOwner("unmanaged"), "");
    EXPECT_EQ(keyManager.getOwner("does_not_exist"), "");
    EXPECT_FALSE(keyManager.isSystemLocked("does_not_exist"));
}

// =============================================================================
// Atomic Write, Recovery & Concurrency Tests (#388)
// =============================================================================

TEST_F(KeyManagerTest, AtomicWrite_NoLeftoverTempFile) {
    const String path = ConfigRoot::getEtcFilePath("keys.json");
    const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");

    EXPECT_TRUE(keyManager.addKey("atomic_key", "atomic_secret"));
    struct stat st;
    EXPECT_EQ(stat(path.c_str(), &st), 0);
    EXPECT_NE(stat(tmpPath.c_str(), &st), 0);

    EXPECT_TRUE(keyManager.deleteKey("atomic_key"));
    EXPECT_NE(stat(tmpPath.c_str(), &st), 0);
}

TEST_F(KeyManagerTest, BeginRemovesOrphanedTempFile_PreservesValidRegistry) {
    const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");

    EXPECT_TRUE(keyManager.addKey("good_key", "good_secret"));

    // Simulate an interrupted write leaving an orphaned .tmp file behind.
    {
        std::ofstream ofs(tmpPath.c_str(), std::ios::trunc);
        ASSERT_TRUE(ofs.is_open());
        ofs << "{\"orphan\":{\"value\":\"ENC:wrong\"}}";
    }

    struct stat st;
    ASSERT_EQ(stat(tmpPath.c_str(), &st), 0);

    KeyManager restarted;
    restarted.begin(&mockCrypto);

    EXPECT_NE(stat(tmpPath.c_str(), &st), 0);
    EXPECT_EQ(restarted.getKeyById("good_key"), "good_secret");
    EXPECT_EQ(restarted.getKeyById("orphan"), "");
}

TEST_F(KeyManagerTest, BeginRemovesOrphanedTempFile_WithoutRegistry) {
    const String path = ConfigRoot::getEtcFilePath("keys.json");
    const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");

    std::error_code ec;
    std::filesystem::create_directories(ConfigRoot::getEtcPath(), ec);
    unlink(path.c_str());

    {
        std::ofstream ofs(tmpPath.c_str(), std::ios::trunc);
        ASSERT_TRUE(ofs.is_open());
        ofs << "{\"partial\":";
    }

    struct stat st;
    ASSERT_EQ(stat(tmpPath.c_str(), &st), 0);

    KeyManager restarted;
    restarted.begin(&mockCrypto);

    EXPECT_NE(stat(tmpPath.c_str(), &st), 0);
    EXPECT_NE(stat(path.c_str(), &st), 0);
    EXPECT_TRUE(restarted.listKeys().empty());
}

TEST_F(KeyManagerTest, EmptyRegistryFile_RejectedCleanly) {
    const String path = ConfigRoot::getEtcFilePath("keys.json");

    std::error_code ec;
    std::filesystem::create_directories(ConfigRoot::getEtcPath(), ec);
    {
        std::ofstream ofs(path.c_str(), std::ios::trunc);
        ASSERT_TRUE(ofs.is_open());
    }

    struct stat st;
    ASSERT_EQ(stat(path.c_str(), &st), 0);
    EXPECT_EQ(st.st_size, 0);

    EXPECT_TRUE(keyManager.listKeys().empty());
    EXPECT_TRUE(keyManager.listKeysWithMetadata().empty());
    EXPECT_EQ(keyManager.getKeyById("missing"), "");
    EXPECT_FALSE(keyManager.isExclusive("missing"));
    EXPECT_FALSE(keyManager.isSystemLocked("missing"));
    EXPECT_EQ(keyManager.getOwner("missing"), "");
    EXPECT_FALSE(keyManager.addKey("new_key", "secret"));
}

TEST_F(KeyManagerTest, SaveFailure_LeavesExistingRegistryIntact) {
    const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");

    ASSERT_TRUE(keyManager.addKey("keep_me", "original_secret"));

    // Create a directory at keys.json.tmp so fopen(tmpPath, "w") fails (EISDIR).
    ASSERT_EQ(mkdir(tmpPath.c_str(), 0755), 0);

    EXPECT_FALSE(keyManager.addKey("new_key", "new_secret"));
    EXPECT_FALSE(keyManager.deleteKey("keep_me"));

    EXPECT_EQ(rmdir(tmpPath.c_str()), 0);
    EXPECT_EQ(keyManager.getKeyById("keep_me"), "original_secret");
    EXPECT_EQ(keyManager.getKeyById("new_key"), "");
    EXPECT_TRUE(keyManager.addKey("after_recovery", "ok_secret"));
}

TEST_F(KeyManagerTest, ConcurrentReadersAndWriters_Stress) {
    ASSERT_TRUE(keyManager.addKey("sentinel", "stable_sentinel_value"));

    constexpr int kWriterThreads = 4;
    constexpr int kReaderThreads = 4;
    constexpr int kIterations = 40;

    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    threads.reserve(kWriterThreads + kReaderThreads);

    for (int t = 0; t < kWriterThreads; ++t) {
        threads.emplace_back([this, t, &failures]() {
            for (int i = 0; i < kIterations; ++i) {
                std::string key = "w_" + std::to_string(t) + "_" + std::to_string(i);
                std::string val = "v_" + std::to_string(t) + "_" + std::to_string(i);
                if (!keyManager.addKey(key.c_str(), val.c_str())) {
                    failures.fetch_add(1);
                }
                if (keyManager.getKeyById(key.c_str()) != val) {
                    failures.fetch_add(1);
                }
                if (!keyManager.deleteKey(key.c_str())) {
                    failures.fetch_add(1);
                }
            }
        });
    }

    for (int t = 0; t < kReaderThreads; ++t) {
        threads.emplace_back([this, &failures]() {
            for (int i = 0; i < kIterations * 2; ++i) {
                if (keyManager.getKeyById("sentinel") != "stable_sentinel_value") {
                    failures.fetch_add(1);
                }
                auto keys = keyManager.listKeysWithMetadata();
                bool foundSentinel = false;
                for (const auto& info : keys) {
                    if (info.id == "sentinel" && info.hasValue) {
                        foundSentinel = true;
                        break;
                    }
                }
                if (!foundSentinel) {
                    failures.fetch_add(1);
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    EXPECT_EQ(failures.load(), 0);
    EXPECT_EQ(keyManager.getKeyById("sentinel"), "stable_sentinel_value");

    const String tmpPath = ConfigRoot::getEtcFilePath("keys.json.tmp");
    struct stat st;
    EXPECT_NE(stat(tmpPath.c_str(), &st), 0);
}

TEST_F(KeyManagerTest, McpToctouGuard_PreservesSystemLockedAndExclusive) {
    ASSERT_TRUE(keyManager.addKey("sys_key", "sys_secret", "Security", true, true));
    ASSERT_TRUE(keyManager.addKey("exc_key", "exc_v0", "WiFi", true, false));

    MCPToolRegistry registry;
    keyManager.registerMCPTools(registry);

    const MCPToolEntry* addTool = registry.findTool("key_add");
    const MCPToolEntry* deleteTool = registry.findTool("key_delete");
    ASSERT_NE(addTool, nullptr);
    ASSERT_NE(deleteTool, nullptr);

    constexpr int kIterations = 40;
    std::atomic<int> unauthorizedSuccesses{0};
    std::atomic<int> ownerFailures{0};
    std::atomic<int> invariantFailures{0};

    std::thread unauthorizedAdd([addTool, &unauthorizedSuccesses]() {
        for (int i = 0; i < kIterations; ++i) {
            {
                JsonDocument argsDoc;
                JsonObject args = argsDoc.to<JsonObject>();
                args["id"] = "sys_key";
                args["value"] = "tampered";
                args["managedBy"] = "Security";
                JsonDocument resDoc;
                JsonObject res = resDoc.to<JsonObject>();
                addTool->handler(addTool->context, args, res);
                if (res["success"] | false) unauthorizedSuccesses.fetch_add(1);
            }
            {
                JsonDocument argsDoc;
                JsonObject args = argsDoc.to<JsonObject>();
                args["id"] = "exc_key";
                args["value"] = "tampered";
                args["managedBy"] = "OtherModule";
                JsonDocument resDoc;
                JsonObject res = resDoc.to<JsonObject>();
                addTool->handler(addTool->context, args, res);
                if (res["success"] | false) unauthorizedSuccesses.fetch_add(1);
            }
        }
    });

    std::thread unauthorizedDelete([deleteTool, &unauthorizedSuccesses]() {
        for (int i = 0; i < kIterations; ++i) {
            {
                JsonDocument argsDoc;
                JsonObject args = argsDoc.to<JsonObject>();
                args["id"] = "sys_key";
                args["managedBy"] = "Security";
                JsonDocument resDoc;
                JsonObject res = resDoc.to<JsonObject>();
                deleteTool->handler(deleteTool->context, args, res);
                if (res["success"] | false) unauthorizedSuccesses.fetch_add(1);
            }
            {
                JsonDocument argsDoc;
                JsonObject args = argsDoc.to<JsonObject>();
                args["id"] = "exc_key";
                JsonDocument resDoc;
                JsonObject res = resDoc.to<JsonObject>();
                deleteTool->handler(deleteTool->context, args, res);
                if (res["success"] | false) unauthorizedSuccesses.fetch_add(1);
            }
        }
    });

    std::thread ownerUpdater([addTool, &ownerFailures]() {
        for (int i = 1; i <= kIterations; ++i) {
            JsonDocument argsDoc;
            JsonObject args = argsDoc.to<JsonObject>();
            args["id"] = "exc_key";
            args["value"] = "exc_v" + std::to_string(i);
            args["managedBy"] = "WiFi";
            JsonDocument resDoc;
            JsonObject res = resDoc.to<JsonObject>();
            addTool->handler(addTool->context, args, res);
            if (!(res["success"] | false)) {
                ownerFailures.fetch_add(1);
            }
        }
    });

    std::thread observer([this, &invariantFailures]() {
        for (int i = 0; i < kIterations; ++i) {
            if (!keyManager.isSystemLocked("sys_key") ||
                !keyManager.isExclusive("sys_key") ||
                keyManager.getOwner("sys_key") != "Security") {
                invariantFailures.fetch_add(1);
            }
            if (!keyManager.isExclusive("exc_key") ||
                keyManager.getOwner("exc_key") != "WiFi") {
                invariantFailures.fetch_add(1);
            }
        }
    });

    unauthorizedAdd.join();
    unauthorizedDelete.join();
    ownerUpdater.join();
    observer.join();

    EXPECT_EQ(unauthorizedSuccesses.load(), 0);
    EXPECT_EQ(ownerFailures.load(), 0);
    EXPECT_EQ(invariantFailures.load(), 0);
    EXPECT_EQ(keyManager.getKeyById("sys_key"), "sys_secret");
    EXPECT_TRUE(keyManager.isSystemLocked("sys_key"));
    EXPECT_TRUE(keyManager.isExclusive("sys_key"));
    EXPECT_EQ(keyManager.getOwner("sys_key"), "Security");
    EXPECT_TRUE(keyManager.isExclusive("exc_key"));
    EXPECT_EQ(keyManager.getOwner("exc_key"), "WiFi");
    EXPECT_EQ(keyManager.getKeyById("exc_key"), "exc_v" + std::to_string(kIterations));
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

