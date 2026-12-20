/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_hardware/test_wifi/test_main.cpp
 * Description: Hardware Unity tests for WifiManager persistence via the
 *              ConfigManager gateway and KeyManager encrypted credential store.
 */

// PlatformIO's test runner injects -DUNIT_TEST only for test/ translation units,
// not for modules/. Undefine it on ESP_PLATFORM so EventBus.hpp and WifiManager.hpp
// match the modules/ ABI.
#if defined(ESP_PLATFORM) && defined(UNIT_TEST)
#undef UNIT_TEST
#endif

#include "AppFoundation.h"
#include <Arduino.h>
#include <unity.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <memory>

#include "WifiManager.hpp"
#include "ConfigManager.hpp"
#include "ConfigRoot.hpp"
#include "KeyManager.hpp"
#include "DeviceCrypto.hpp"

namespace {

DeviceCrypto* crypto = nullptr;
KeyManager* keyMgr = nullptr;
ConfigManager* configMgr = nullptr;
WifiManager* wifiMgr = nullptr;
bool fsMounted = false;

void clearPersistedWifiState() {
    LittleFS.remove("/mod/wifi.json");
    LittleFS.remove("/etc/keys.json");
    LittleFS.remove("/config_manifest.json");
}

} // namespace

void setUp(void) {
    fsMounted = LittleFS.begin(true, "/littlefs", 10, "storage");
    TEST_ASSERT_TRUE(fsMounted);

    ConfigRoot::setMountBase("/littlefs");
    LittleFS.mkdir("/mod");
    LittleFS.mkdir("/etc");
    clearPersistedWifiState();

    crypto = new DeviceCrypto();
    crypto->begin();
    keyMgr = new KeyManager();
    keyMgr->begin(crypto);
    configMgr = new ConfigManager();
    wifiMgr = new WifiManager();
    wifiMgr->setKeyManager(keyMgr);
    wifiMgr->setConfigManager(configMgr);
    TEST_ASSERT_TRUE(configMgr->registerModule(wifiMgr));
    configMgr->beginAll();
}

void tearDown(void) {
    delete wifiMgr;
    wifiMgr = nullptr;
    delete configMgr;
    configMgr = nullptr;
    delete keyMgr;
    keyMgr = nullptr;
    delete crypto;
    crypto = nullptr;

    if (fsMounted) {
        clearPersistedWifiState();
        LittleFS.end();
        fsMounted = false;
    }
}

void test_wifi_manager_initialization() {
    TEST_ASSERT_FALSE(wifiMgr->isReady());
    TEST_ASSERT_FALSE(wifiMgr->getAPMode());
    TEST_ASSERT_FALSE(wifiMgr->isWifiPersistentError());
    TEST_ASSERT_FALSE(wifiMgr->hasCredentials());
    TEST_ASSERT_FALSE(wifiMgr->hasPassword());
    TEST_ASSERT_EQUAL_STRING("", wifiMgr->getSSID());
}

void test_wifi_manager_save_and_load_config() {
    wifiMgr->updateWiFi("TestSSID", "TestPass123");

    TEST_ASSERT_EQUAL_STRING("TestSSID", wifiMgr->getSSID());
    TEST_ASSERT_TRUE(wifiMgr->hasCredentials());
    TEST_ASSERT_TRUE(wifiMgr->hasPassword());

    std::unique_ptr<WifiManager> freshMgr(new WifiManager());
    std::unique_ptr<ConfigManager> freshConfig(new ConfigManager());
    freshMgr->setKeyManager(keyMgr);
    freshMgr->setConfigManager(freshConfig.get());
    TEST_ASSERT_TRUE(freshConfig->registerModule(freshMgr.get()));
    freshConfig->beginAll();

    TEST_ASSERT_EQUAL_STRING("TestSSID", freshMgr->getSSID());
    TEST_ASSERT_TRUE(freshMgr->hasCredentials());
    TEST_ASSERT_TRUE(freshMgr->hasPassword());
}

void test_wifi_manager_reset_config() {
    wifiMgr->updateWiFi("TestSSID", "TestPass123");
    TEST_ASSERT_TRUE(wifiMgr->hasCredentials());
    TEST_ASSERT_TRUE(wifiMgr->hasPassword());

    // Initialize the ESP-IDF WiFi driver in STA mode before resetConfig() so
    // WiFi.disconnect(true, true) does not emit ESP_ERR_WIFI_NOT_INIT /
    // "STA not started!" noise. (Note: WifiManager::resetConfig() calls
    // esp_wifi_restore() after WiFi.disconnect(true, true), which calls
    // esp_wifi_deinit() on STA-only teardown; moving esp_wifi_restore()
    // before teardown belongs in modules/WifiManager/WifiManager.cpp.)
    WiFi.mode(WIFI_STA);
    wifiMgr->resetConfig();
    WiFi.mode(WIFI_OFF);

    TEST_ASSERT_FALSE(wifiMgr->hasCredentials());
    TEST_ASSERT_EQUAL_STRING("", wifiMgr->getSSID());
    TEST_ASSERT_FALSE(wifiMgr->hasPassword());

    TEST_ASSERT_TRUE(configMgr->saveModuleConfig(wifiMgr));
    TEST_ASSERT_TRUE(keyMgr->deleteKey("wifi_password"));

    std::unique_ptr<WifiManager> freshMgr(new WifiManager());
    std::unique_ptr<ConfigManager> freshConfig(new ConfigManager());
    freshMgr->setKeyManager(keyMgr);
    freshMgr->setConfigManager(freshConfig.get());
    TEST_ASSERT_TRUE(freshConfig->registerModule(freshMgr.get()));
    freshConfig->beginAll();

    TEST_ASSERT_FALSE(freshMgr->hasCredentials());
    TEST_ASSERT_EQUAL_STRING("", freshMgr->getSSID());
    TEST_ASSERT_FALSE(freshMgr->hasPassword());
}

void setup() {
    delay(2000); // Give time for monitor to connect
    UNITY_BEGIN();
    RUN_TEST(test_wifi_manager_initialization);
    RUN_TEST(test_wifi_manager_save_and_load_config);
    RUN_TEST(test_wifi_manager_reset_config);
    UNITY_END();
}

void loop() {
    // Tests are complete, do nothing.
}
