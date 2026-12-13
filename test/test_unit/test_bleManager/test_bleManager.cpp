/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_unit/test_bleManager/test_bleManager.cpp
 * Description: Unit tests for BLEManager lifecycle state machine, provider registration
 *              lock, ScanInhibit RAII tokens, and precondition evaluation.
 *              Authoritative: RFC #225 rev 2 §6, §14.
 */

#include <gtest/gtest.h>
#include "EventBus.hpp"
#include "BLEManager.hpp"
#include "interfaces/IPreconditionRegistry.hpp"
#include <ArduinoJson.h>
#include <esp_bt.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <freertos/task.h>
#include <map>
#include <string>

namespace {
    class DummyServiceProvider : public IBLEServiceProvider {
    public:
        const char* getProviderId() const override { return "dummy_srv"; }
        bool registerServices(NimBLEServer&) override { return true; }
        void onStackPaused() override { pausedCalled++; }
        void onStackResumed() override { resumedCalled++; }

        int pausedCalled = 0;
        int resumedCalled = 0;
    };

    class DummyClientProvider : public IBLEClientProvider {
    public:
        const char* getProviderId() const override { return "dummy_cli"; }
        const char* getDeviceTypeLabel() const override { return "Dummy Device"; }
        size_t getTargetServiceUUIDs(uint16_t*, size_t) const override { return 0; }
        size_t getSubscriptions(BLESubscriptionSpec*, size_t) const override { return 0; }
        void onConnected(const BLEStoredDevice&) override {}
        void onNotification(const BLENotification&) override {}
        void onDisconnected(BLEDisconnectReason) override {}
    };

    struct RegisteredPrecondition {
        std::string name;
        PreconditionRole role;
        IPreconditionRegistry::EvalFn evalFn;
        IPreconditionRegistry::DescribeFn describeFn;
        void* context;

        PreconditionStatus evaluate() const {
            return evalFn ? evalFn(context) : PreconditionStatus{};
        }

        void describe(Cause c, char* buf, size_t len) const {
            if (describeFn) describeFn(c, buf, len, context);
        }
    };

    class MockPreconditionRegistry : public IPreconditionRegistry {
    public:
        void add(const char* name,
                 PreconditionRole role,
                 EvalFn evaluate,
                 DescribeFn describe = nullptr,
                 void* context = nullptr,
                 const Edge* edges = nullptr,
                 uint8_t edgeCount = 0,
                 const DampingPolicy* damping = nullptr,
                 const RetryPolicy* retry = nullptr) override {
            (void)edges; (void)edgeCount; (void)damping; (void)retry;
            _registered[name] = {name, role, evaluate, describe, context};
        }

        std::map<std::string, RegisteredPrecondition> _registered;
    };
}

TEST(BLEManagerTest, ProviderRegistrationLock) {
    BLEManager mgr;
    DummyServiceProvider srv1;
    DummyServiceProvider srv2;
    DummyClientProvider  cli1;
    DummyClientProvider  cli2;

    // Before lock: registration succeeds
    EXPECT_TRUE(mgr.registerServiceProvider(&srv1));
    EXPECT_TRUE(mgr.registerServiceProvider(&srv1)); // Idempotent
    EXPECT_TRUE(mgr.registerClientProvider(&cli1));
    EXPECT_TRUE(mgr.registerClientProvider(&cli1)); // Idempotent

    // Null checks
    EXPECT_FALSE(mgr.registerServiceProvider(nullptr));
    EXPECT_FALSE(mgr.registerClientProvider(nullptr));

    // Lock registration
    mgr.lockRegistration();

    // After lock: registration rejected
    EXPECT_FALSE(mgr.registerServiceProvider(&srv2));
    EXPECT_FALSE(mgr.registerClientProvider(&cli2));
}

TEST(BLEManagerTest, ScanInhibitRAII) {
    BLEManager mgr;
    EXPECT_EQ(mgr.getScanInhibitCount(), 0);

    {
        auto token1 = mgr.inhibitScanning("wifi_upload");
        EXPECT_EQ(mgr.getScanInhibitCount(), 1);

        {
            auto token2 = mgr.inhibitScanning("ota_check");
            EXPECT_EQ(mgr.getScanInhibitCount(), 2);
        } // token2 destroyed

        EXPECT_EQ(mgr.getScanInhibitCount(), 1);

        // Move construction
        BLEManager::ScanInhibit tokenMoved(std::move(token1));
        EXPECT_EQ(mgr.getScanInhibitCount(), 1);
    } // tokenMoved destroyed

    EXPECT_EQ(mgr.getScanInhibitCount(), 0);
}

TEST(BLEManagerTest, PreconditionsRegistrationAndEvaluation) {
    BLEManager mgr;
    MockPreconditionRegistry reg;

    mgr.registerPreconditions(reg);

    // Verify "BLE Stack" precondition
    ASSERT_TRUE(reg._registered.find("BLE Stack") != reg._registered.end());
    EXPECT_EQ(reg._registered["BLE Stack"].role, PreconditionRole::Operational);

    // Initial state is Idle -> Operational
    auto status = reg._registered["BLE Stack"].evaluate();
    EXPECT_TRUE(status.met);
    EXPECT_EQ(status.cause, Cause::Met);

    // Verify "BLE Advertising" precondition
    ASSERT_TRUE(reg._registered.find("BLE Advertising") != reg._registered.end());
    EXPECT_EQ(reg._registered["BLE Advertising"].role, PreconditionRole::Operational);
    auto advStatus = reg._registered["BLE Advertising"].evaluate();
    EXPECT_TRUE(advStatus.met);
    EXPECT_EQ(advStatus.cause, Cause::Met);
}

TEST(BLEManagerTest, PauseAndResume) {
    BLEManager mgr;
    DummyServiceProvider srv;
    mgr.registerServiceProvider(&srv);

    // Initial state is Idle
    EXPECT_EQ(mgr.getState(), BLEManager::State::Idle);

    // Pause only takes effect if Active. We can manually pause if Active.
    mgr.pause("test");
    // Since state was Idle, pause did not change it
    EXPECT_EQ(mgr.getState(), BLEManager::State::Idle);
    EXPECT_EQ(srv.pausedCalled, 0);

    // Now set Active
    mgr.setStateForTesting(BLEManager::State::Active);
    mgr.pause("test_admin");
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_EQ(srv.pausedCalled, 1);

    mgr.resume();
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
    EXPECT_EQ(srv.resumedCalled, 1);
}

class MockDetailedServiceProvider : public IBLEServiceProvider {
public:
    const char* getProviderId() const override { return "mock_srv"; }
    bool registerServices(NimBLEServer&) override { return shouldSucceed; }
    void contributeAdvertising(BLEAdvertisingBuilder& adv) override {
        adv.addServiceUuid16(0x1826, BLEAdvertisingBuilder::Priority::Required);
    }
    void onPeerConnected(const BLEPeerInfo& peer) override {
        connectedPeers.push_back(peer);
    }
    void onPeerDisconnected(BLEConnHandle handle, BLEDisconnectReason reason) override {
        disconnectedPeers.push_back({handle, reason});
    }
    void onSubscriptionChanged(BLEConnHandle handle, uint16_t attrHandle, uint16_t uuid16, bool notify, bool indicate) override {
        subscriptions.push_back({handle, attrHandle, uuid16, notify, indicate});
    }
    void onStackPaused() override { pausedCount++; }
    void onStackResumed() override { resumedCount++; }

    struct DisconnRecord {
        BLEConnHandle handle;
        BLEDisconnectReason reason;
    };
    struct SubRecord {
        BLEConnHandle handle;
        uint16_t attrHandle;
        uint16_t uuid16;
        bool notify;
        bool indicate;
    };

    bool shouldSucceed = true;
    int pausedCount = 0;
    int resumedCount = 0;
    std::vector<BLEPeerInfo> connectedPeers;
    std::vector<DisconnRecord> disconnectedPeers;
    std::vector<SubRecord> subscriptions;
};

TEST(BLEManagerTest, GATTStaticEnforcement) {
    BLEManager mgr;
    MockDetailedServiceProvider srv;

    // Normal registration succeeds
    EXPECT_TRUE(mgr.registerServiceProvider(&srv));

    // Once GATT is started in this boot, further registrations are rejected
    mgr.setGattStartedForTesting(true);
    MockDetailedServiceProvider srv2;
    EXPECT_FALSE(mgr.registerServiceProvider(&srv2));
}

TEST(BLEManagerTest, PeerConnectionAndLifecycleTracking) {
    BLEManager mgr;
    MockDetailedServiceProvider srv;
    mgr.registerServiceProvider(&srv);
    mgr.setStateForTesting(BLEManager::State::Active);

    // 1. Post PeerConnected message
    BLEQueueMessage connMsg;
    connMsg.type = BLEQueueMessage::Type::PeerConnected;
    connMsg.handle = 1;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:FF", BLEPeerAddress::Type::Public, connMsg.address);
    connMsg.mtu = 185;
    connMsg.params.minIntervalUnits = 24;
    connMsg.params.maxIntervalUnits = 40;
    connMsg.boolVal1 = false; // not encrypted yet

    EXPECT_TRUE(mgr.postTestQueueMessage(connMsg));
    mgr.tick(0);

    // Verify peer info stored
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 1);
    BLEPeerInfo peer;
    EXPECT_TRUE(mgr.getPeerInfo(1, peer));
    EXPECT_EQ(peer.handle, 1);
    EXPECT_EQ(peer.mtu, 185);
    EXPECT_EQ(peer.params.minIntervalUnits, 24);
    EXPECT_EQ(srv.connectedPeers.size(), 1);
    EXPECT_EQ(srv.connectedPeers[0].handle, 1);

    // 2. Post MTUChanged
    BLEQueueMessage mtuMsg;
    mtuMsg.type = BLEQueueMessage::Type::MTUChanged;
    mtuMsg.handle = 1;
    mtuMsg.mtu = 256;
    EXPECT_TRUE(mgr.postTestQueueMessage(mtuMsg));
    mgr.tick(0);

    EXPECT_TRUE(mgr.getPeerInfo(1, peer));
    EXPECT_EQ(peer.mtu, 256);

    // 3. Post ConnParamsUpdated
    BLEQueueMessage paramsMsg;
    paramsMsg.type = BLEQueueMessage::Type::ConnParamsUpdated;
    paramsMsg.handle = 1;
    paramsMsg.params.minIntervalUnits = 12;
    paramsMsg.params.maxIntervalUnits = 16;
    paramsMsg.boolVal1 = true; // encrypted
    EXPECT_TRUE(mgr.postTestQueueMessage(paramsMsg));
    mgr.tick(0);

    EXPECT_TRUE(mgr.getPeerInfo(1, peer));
    EXPECT_EQ(peer.params.minIntervalUnits, 12);
    EXPECT_TRUE(peer.encrypted);

    // 4. Post PeerDisconnected
    BLEQueueMessage discMsg;
    discMsg.type = BLEQueueMessage::Type::PeerDisconnected;
    discMsg.handle = 1;
    discMsg.address = connMsg.address;
    discMsg.reason = BLEDisconnectReason::PeerTerminated;
    EXPECT_TRUE(mgr.postTestQueueMessage(discMsg));
    mgr.tick(0);

    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 0);
    EXPECT_FALSE(mgr.getPeerInfo(1, peer));
    EXPECT_EQ(srv.disconnectedPeers.size(), 1);
    EXPECT_EQ(srv.disconnectedPeers[0].handle, 1);
    EXPECT_EQ(srv.disconnectedPeers[0].reason, BLEDisconnectReason::PeerTerminated);
}

TEST(BLEManagerTest, PreconditionFaultOnProviderFailure) {
    BLEManager mgr;
    MockPreconditionRegistry reg;
    mgr.registerPreconditions(reg);

    ASSERT_TRUE(reg._registered.find("BLE Stack") != reg._registered.end());

    // Initially met
    auto status = reg._registered["BLE Stack"].evaluate();
    EXPECT_TRUE(status.met);

    // Simulate provider registration failure
    mgr.setProviderRegistrationFaultForTesting(true);
    status = reg._registered["BLE Stack"].evaluate();
    EXPECT_FALSE(status.met);
    EXPECT_EQ(status.cause, Cause::InternalError);
}

TEST(BLEManagerTest, OtaProgressHandlingFallback) {
    BLEManager mgr;
    mgr.setStateForTesting(BLEManager::State::Active);

    // Initial state Active
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);

    // 1. First OTA progress event (!complete) -> pauses stack on tick
    mgr.handleOtaProgressForTesting(false, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 2. Duplicate progress events do not churn
    mgr.handleOtaProgressForTesting(false, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 3. Complete and failure -> resumes stack on tick
    mgr.handleOtaProgressForTesting(true, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);

    // 4. Another OTA starts -> pauses stack
    mgr.handleOtaProgressForTesting(false, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 5. Complete and success -> leaves stack paused (reboot pending)
    mgr.handleOtaProgressForTesting(true, true);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
}

TEST(BLEManagerTest, OtaFailureDoesNotResumeAdminPause) {
    BLEManager mgr;
    mgr.setStateForTesting(BLEManager::State::Active);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);

    // 1. Administrative pause (not initiated by OTA -> _otaPaused == false)
    mgr.pause("admin");
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 2. Direct OTA failure event -> must NOT resume administrative pause
    mgr.handleOtaProgressForTesting(true, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 3. Non-terminal progress followed by OTA failure while administratively paused -> stays Paused
    mgr.handleOtaProgressForTesting(false, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    mgr.handleOtaProgressForTesting(true, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);

    // 4. Resume administratively, then verify OTA-initiated pause still resumes on failure
    mgr.resume();
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
    mgr.handleOtaProgressForTesting(false, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    mgr.handleOtaProgressForTesting(true, false);
    mgr.tick(0);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
}

TEST(BLEManagerTest, CoexistenceDiscoveryRunningOnly) {
    BLEManager mgr;
    mgr.setStateForTesting(BLEManager::State::Active);

    // Initial state is Boot (not Running) -> rejected
    mgr.setAppStateForTesting(AppState::Boot);
    EXPECT_FALSE(mgr.startDiscovery("dummy_cli", 5000));

    // Configuring -> rejected
    mgr.setAppStateForTesting(AppState::Configuring);
    EXPECT_FALSE(mgr.startDiscovery("dummy_cli", 5000));

    // Running -> accepted
    mgr.setAppStateForTesting(AppState::Running);
    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));
}

TEST(BLEManagerTest, ScanInhibitCancelsActiveDiscovery) {
    BLEManager mgr;
    mgr.setStateForTesting(BLEManager::State::Active);

    // Standalone manager (no app) starts discovery
    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));
    EXPECT_TRUE(mgr.isScanning());

    // Concurrent startDiscovery is rejected
    EXPECT_FALSE(mgr.startDiscovery("dummy_cli", 5000));

    // ScanInhibit cancels active discovery
    {
        auto token = mgr.inhibitScanning("wifi_upload");
        EXPECT_FALSE(mgr.isScanning());
        // Cannot start discovery while inhibited
        EXPECT_FALSE(mgr.startDiscovery("dummy_cli", 5000));
    }

    // After release, discovery is no longer active
    EXPECT_FALSE(mgr.isScanning());
}

// R8: ScanResult dispatch must carry RSSI through its own dedicated queue-message
// field (previously overloaded onto `handle`, which BLEManager never read).
TEST(BLEManagerTest, ScanResultCarriesRssi) {
    BLEManager mgr;
    DummyClientProvider cli;
    mgr.registerClientProvider(&cli);
    mgr.setStateForTesting(BLEManager::State::Active);

    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));

    BLEQueueMessage scanMsg;
    scanMsg.type = BLEQueueMessage::Type::ScanResult;
    BLEPeerAddress::parse("11:22:33:44:55:66", BLEPeerAddress::Type::Public, scanMsg.address);
    strncpy(scanMsg.providerId, "SomeDevice", sizeof(scanMsg.providerId) - 1);
    scanMsg.rssi = -42;

    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg));
    mgr.tick(0);

    const std::vector<BLEScanResult>& results = mgr.getDiscoveryResults();
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].rssi, -42);
    EXPECT_EQ(results[0].address, scanMsg.address);
}

// Issue #309: Verify re-advertise branch executes after a peripheral connects while below cap.
TEST(BLEManagerTest, ReadvertiseAfterPeripheralConnectBelowCap) {
    BLEManager mgr;
    MockDetailedServiceProvider srv;
    mgr.registerServiceProvider(&srv);
    mgr.setStateForTesting(BLEManager::State::Active);

    // Initial state is Active
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);

    // Post a PeerConnected queue message
    BLEQueueMessage connMsg;
    connMsg.type = BLEQueueMessage::Type::PeerConnected;
    connMsg.handle = 1;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:01", BLEPeerAddress::Type::Public, connMsg.address);
    connMsg.mtu = 256;
    connMsg.params.minIntervalUnits = 24;
    connMsg.params.maxIntervalUnits = 40;
    connMsg.boolVal1 = false;

    EXPECT_TRUE(mgr.postTestQueueMessage(connMsg));
    mgr.tick(0);

    // Verify the manager is still in Active state and the connection was recorded
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 1);

    BLEPeerInfo peer;
    EXPECT_TRUE(mgr.getPeerInfo(1, peer));
    EXPECT_EQ(peer.handle, 1);
    EXPECT_EQ(srv.connectedPeers.size(), 1);
    EXPECT_EQ(srv.connectedPeers[0].handle, 1);

    // With the stateful host stub, we can directly assert that advertising restarted:
    EXPECT_TRUE(mgr.isAdvertising());
}

TEST(BLEManagerTest, AdvertisingStopsAtConnectionCap) {
    BLEManager mgr;
    MockDetailedServiceProvider srv;
    mgr.registerServiceProvider(&srv);
    mgr.setStateForTesting(BLEManager::State::Active);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);

    // Connection 1 (1 < 3) -> should re-advertise
    BLEQueueMessage c1;
    c1.type = BLEQueueMessage::Type::PeerConnected;
    c1.handle = 1;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:01", BLEPeerAddress::Type::Public, c1.address);
    c1.mtu = 256;
    c1.params.minIntervalUnits = 24;
    c1.params.maxIntervalUnits = 40;
    EXPECT_TRUE(mgr.postTestQueueMessage(c1));
    mgr.tick(0);
    EXPECT_TRUE(mgr.isAdvertising());
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 1);

    // Connection 2 (2 < 3) -> should still advertise
    BLEQueueMessage c2;
    c2.type = BLEQueueMessage::Type::PeerConnected;
    c2.handle = 2;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:02", BLEPeerAddress::Type::Public, c2.address);
    c2.mtu = 256;
    c2.params.minIntervalUnits = 24;
    c2.params.maxIntervalUnits = 40;
    EXPECT_TRUE(mgr.postTestQueueMessage(c2));
    mgr.tick(0);
    EXPECT_TRUE(mgr.isAdvertising());
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 2);

    // Connection 3 (3 == 3, cap reached) -> should stop advertising
    BLEQueueMessage c3;
    c3.type = BLEQueueMessage::Type::PeerConnected;
    c3.handle = 3;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:03", BLEPeerAddress::Type::Public, c3.address);
    c3.mtu = 256;
    c3.params.minIntervalUnits = 24;
    c3.params.maxIntervalUnits = 40;
    EXPECT_TRUE(mgr.postTestQueueMessage(c3));
    mgr.tick(0);
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 3);
}

TEST(BLEManagerTest, NoReadvertiseWhilePaused) {
    BLEManager mgr;
    MockDetailedServiceProvider srv;
    mgr.registerServiceProvider(&srv);
    mgr.setStateForTesting(BLEManager::State::Active);
    mgr.setGattStartedForTesting(true);

    mgr.pause("test");
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_FALSE(mgr.isAdvertising());

    // Post a connection while paused
    BLEQueueMessage connMsg;
    connMsg.type = BLEQueueMessage::Type::PeerConnected;
    connMsg.handle = 1;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:01", BLEPeerAddress::Type::Public, connMsg.address);
    connMsg.mtu = 256;
    connMsg.params.minIntervalUnits = 24;
    connMsg.params.maxIntervalUnits = 40;
    EXPECT_TRUE(mgr.postTestQueueMessage(connMsg));
    mgr.tick(0);

    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_EQ(mgr.getPeripheralConnectionCount(), 1);
}

// Fix #303: ScanResult dispatch must carry connectable through queue message boolVal1.
TEST(BLEManagerTest, ScanResultCarriesConnectable) {
    BLEManager mgr;
    DummyClientProvider cli;
    mgr.registerClientProvider(&cli);
    mgr.setStateForTesting(BLEManager::State::Active);

    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));

    // First result: connectable = true
    BLEQueueMessage scanMsg1;
    scanMsg1.type = BLEQueueMessage::Type::ScanResult;
    BLEPeerAddress::parse("11:22:33:44:55:66", BLEPeerAddress::Type::Public, scanMsg1.address);
    strncpy(scanMsg1.providerId, "ConnectableDev", sizeof(scanMsg1.providerId) - 1);
    scanMsg1.rssi = -50;
    scanMsg1.boolVal1 = true;

    // Second result: connectable = false
    BLEQueueMessage scanMsg2;
    scanMsg2.type = BLEQueueMessage::Type::ScanResult;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:FF", BLEPeerAddress::Type::Public, scanMsg2.address);
    strncpy(scanMsg2.providerId, "NonConnectableDev", sizeof(scanMsg2.providerId) - 1);
    scanMsg2.rssi = -80;
    scanMsg2.boolVal1 = false;

    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg1));
    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg2));
    mgr.tick(0);

    const std::vector<BLEScanResult>& results = mgr.getDiscoveryResults();
    ASSERT_EQ(results.size(), 2u);
    EXPECT_TRUE(results[0].connectable);
    EXPECT_FALSE(results[1].connectable);

    // Updating existing scan result updates connectable
    BLEQueueMessage scanMsg1Update = scanMsg1;
    scanMsg1Update.boolVal1 = false;
    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg1Update));
    mgr.tick(0);

    const std::vector<BLEScanResult>& updatedResults = mgr.getDiscoveryResults();
    ASSERT_EQ(updatedResults.size(), 2u);
    EXPECT_FALSE(updatedResults[0].connectable);
}

// Fix #308: ScanResult dispatch must carry appearance and 16-bit service UUIDs through BLEQueueMessage.
TEST(BLEManagerTest, ScanResultCarriesAppearanceAndServiceUUIDs) {
    BLEManager mgr;
    DummyClientProvider cli;
    mgr.registerClientProvider(&cli);
    mgr.setStateForTesting(BLEManager::State::Active);

    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));

    BLEQueueMessage scanMsg;
    scanMsg.type = BLEQueueMessage::Type::ScanResult;
    BLEPeerAddress::parse("11:22:33:44:55:66", BLEPeerAddress::Type::Public, scanMsg.address);
    strncpy(scanMsg.providerId, "TestSensor", sizeof(scanMsg.providerId) - 1);
    scanMsg.rssi = -65;
    scanMsg.boolVal1 = true;
    scanMsg.appearance = 0x0340; // Heart Rate Sensor appearance
    scanMsg.uuids16[0] = 0x180D; // Heart Rate Service
    scanMsg.uuids16[1] = 0x180A; // Device Information Service
    scanMsg.uuid16Count = 2;

    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg));
    mgr.tick(0);

    const std::vector<BLEScanResult>& results = mgr.getDiscoveryResults();
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].appearance, 0x0340);
    EXPECT_EQ(results[0].uuid16Count, 2);
    EXPECT_EQ(results[0].uuids16[0], 0x180D);
    EXPECT_EQ(results[0].uuids16[1], 0x180A);
    EXPECT_TRUE(results[0].connectable);

    // Updating existing scan result updates appearance and service UUIDs
    BLEQueueMessage scanMsgUpdate = scanMsg;
    scanMsgUpdate.appearance = 0x0341;
    scanMsgUpdate.uuids16[0] = 0x180F; // Battery Service
    scanMsgUpdate.uuid16Count = 1;
    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsgUpdate));
    mgr.tick(0);

    const std::vector<BLEScanResult>& updatedResults = mgr.getDiscoveryResults();
    ASSERT_EQ(updatedResults.size(), 1u);
    EXPECT_EQ(updatedResults[0].appearance, 0x0341);
    EXPECT_EQ(updatedResults[0].uuid16Count, 1);
    EXPECT_EQ(updatedResults[0].uuids16[0], 0x180F);
}

// Fix #308: ScanResult dispatch clamps uuid16Count to array capacity (6).
TEST(BLEManagerTest, ScanResultClampsServiceUUIDCount) {
    BLEManager mgr;
    DummyClientProvider cli;
    mgr.registerClientProvider(&cli);
    mgr.setStateForTesting(BLEManager::State::Active);

    EXPECT_TRUE(mgr.startDiscovery("dummy_cli", 5000));

    BLEQueueMessage scanMsg;
    scanMsg.type = BLEQueueMessage::Type::ScanResult;
    BLEPeerAddress::parse("22:33:44:55:66:77", BLEPeerAddress::Type::Public, scanMsg.address);
    scanMsg.uuid16Count = 10; // Exceeds array capacity of 6
    for (uint8_t i = 0; i < 6; ++i) {
        scanMsg.uuids16[i] = static_cast<uint16_t>(0x1800 + i);
    }

    EXPECT_TRUE(mgr.postTestQueueMessage(scanMsg));
    mgr.tick(0);

    const std::vector<BLEScanResult>& results = mgr.getDiscoveryResults();
    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].uuid16Count, 6);
    EXPECT_EQ(results[0].uuids16[0], 0x1800);
    EXPECT_EQ(results[0].uuids16[5], 0x1805);
}

// ---------------------------------------------------------------------------
// #230: OTA Memory Preparation (Pause vs FullTeardown + Recovery Reboot)
// ---------------------------------------------------------------------------

class BLEManagerOtaTest : public ::testing::Test {
protected:
    void SetUp() override {
        stub_reset_heap_caps();
        stub_reset_bt_mem_release_count();
        stub_reset_esp_restart_count();
        stub_reset_task_force_delete_count();
    }

    void TearDown() override {
        stub_reset_heap_caps();
        stub_reset_bt_mem_release_count();
        stub_reset_esp_restart_count();
        stub_reset_task_force_delete_count();
    }
};

TEST_F(BLEManagerOtaTest, ConfigRoundTrip_OtaModeAndThreshold) {
    BLEManager mgr;

    EXPECT_EQ(mgr.getConfig().otaMode, BLEOtaMode::Pause);
    EXPECT_EQ(mgr.getConfig().otaTeardownThresholdBytes, 81920u);

    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["otaMode"] = "full_teardown";
        inObj["otaTeardownThresholdBytes"] = 65536u;
        mgr.applyConfig(inObj);

        EXPECT_EQ(mgr.getConfig().otaMode, BLEOtaMode::FullTeardown);
        EXPECT_EQ(mgr.getConfig().otaTeardownThresholdBytes, 65536u);

        JsonDocument outDoc;
        JsonObject outObj = outDoc.to<JsonObject>();
        mgr.serializeConfig(outObj);
        EXPECT_STREQ(outObj["otaMode"] | "", "full_teardown");
        EXPECT_EQ(outObj["otaTeardownThresholdBytes"].as<uint32_t>(), 65536u);
    }

    {
        JsonDocument inDoc;
        JsonObject inObj = inDoc.to<JsonObject>();
        inObj["otaMode"] = "pause";
        inObj["otaTeardownThresholdBytes"] = 49152u;
        mgr.applyConfig(inObj);

        EXPECT_EQ(mgr.getConfig().otaMode, BLEOtaMode::Pause);
        EXPECT_EQ(mgr.getConfig().otaTeardownThresholdBytes, 49152u);

        JsonDocument outDoc;
        JsonObject outObj = outDoc.to<JsonObject>();
        mgr.serializeConfig(outObj);
        EXPECT_STREQ(outObj["otaMode"] | "", "pause");
        EXPECT_EQ(outObj["otaTeardownThresholdBytes"].as<uint32_t>(), 49152u);
    }

    mgr.resetConfig();
    EXPECT_EQ(mgr.getConfig().otaMode, BLEOtaMode::Pause);
    EXPECT_EQ(mgr.getConfig().otaTeardownThresholdBytes, 81920u);

    JsonDocument resetDoc;
    JsonObject resetObj = resetDoc.to<JsonObject>();
    mgr.serializeConfig(resetObj);
    EXPECT_STREQ(resetObj["otaMode"] | "", "pause");
    EXPECT_EQ(resetObj["otaTeardownThresholdBytes"].as<uint32_t>(), 81920u);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_PauseModePausesWithoutBtReleaseAndResumes) {
    BLEManager mgr;
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);

    mgr.setOtaMode(BLEOtaMode::Pause);
    stub_set_free_internal_dram(40000);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_EQ(stub_bt_mem_release_count(), 0);
    EXPECT_FALSE(mgr.isOtaBtMemReleased());
    EXPECT_EQ(stub_esp_restart_count(), 0);

    mgr.handleOtaPreparingForTesting(false);
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
    EXPECT_EQ(stub_bt_mem_release_count(), 0);
    EXPECT_EQ(stub_esp_restart_count(), 0);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_FullTeardownAboveThresholdFallsBackToPause) {
    BLEManager mgr;
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);

    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(81920);
    stub_set_free_internal_dram(120000);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_EQ(stub_bt_mem_release_count(), 0);
    EXPECT_FALSE(mgr.isOtaBtMemReleased());
    EXPECT_EQ(stub_esp_restart_count(), 0);

    mgr.handleOtaPreparingForTesting(false);
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Active);
    EXPECT_EQ(stub_bt_mem_release_count(), 0);
    EXPECT_EQ(stub_esp_restart_count(), 0);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_FullTeardownBelowThresholdReleasesBtMemAndRecoveryReboots) {
    BLEManager mgr;
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);
    ASSERT_TRUE(mgr.isAdvertising());

    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(81920);
    stub_set_free_internal_dram(50000);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);

    EXPECT_EQ(stub_bt_mem_release_count(), 1);
    EXPECT_TRUE(mgr.isOtaBtMemReleased());
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_FALSE(mgr.wasOtaRecoveryRebootTriggered());
    EXPECT_EQ(stub_esp_restart_count(), 0);

    // Subsequent ticks must NOT re-initialize the BLE stack or resume advertising
    mgr.tick(100);
    mgr.tick(200);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_EQ(stub_bt_mem_release_count(), 1);

    // Even if forced to Idle, _otaBtMemReleased guards against Idle -> Starting/Active
    mgr.setStateForTesting(BLEManager::State::Idle);
    mgr.tick(250);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Idle);
    EXPECT_FALSE(mgr.isAdvertising());
    mgr.setStateForTesting(BLEManager::State::Disabled);

    // OTA abort (preparing=false) must trigger safe recovery reboot without resuming
    mgr.handleOtaPreparingForTesting(false);
    mgr.tick(300);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_TRUE(mgr.wasOtaRecoveryRebootTriggered());
    EXPECT_EQ(stub_esp_restart_count(), 1);

    // Guarded against duplicate recovery reboot
    mgr.handleOtaPreparingForTesting(false);
    mgr.tick(400);
    EXPECT_EQ(stub_esp_restart_count(), 1);
}

TEST_F(BLEManagerOtaTest, OtaProgressFailure_AfterFullTeardownTriggersRecoveryRebootOnce) {
    BLEManager mgr;
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);

    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(81920);
    stub_set_free_internal_dram(50000);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);
    ASSERT_TRUE(mgr.isOtaBtMemReleased());
    ASSERT_EQ(stub_bt_mem_release_count(), 1);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Disabled);

    // Terminal OTA failure via ota.progress triggers safe recovery reboot
    mgr.handleOtaProgressForTesting(true, false);
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_TRUE(mgr.wasOtaRecoveryRebootTriggered());
    EXPECT_EQ(stub_esp_restart_count(), 1);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_FullTeardownWithActiveWorkerDefersDeinitToWorker) {
    BLEManager mgr;
    DummyClientProvider cli;
    ASSERT_TRUE(mgr.registerClientProvider(&cli));
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);
    ASSERT_TRUE(mgr.isAdvertising());

    mgr.setWorkerTaskForTesting(reinterpret_cast<void*>(0x1234));
    BLEPeerAddress addr;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:FF", BLEPeerAddress::Type::Public, addr);
    ASSERT_TRUE(mgr.pair("dummy_cli", addr));

    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(0);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);

    // loopTask must never force-delete ble_worker or deinit inline while worker is active
    EXPECT_EQ(stub_task_force_delete_count(), 0);
    EXPECT_GE(mgr.getStackAbortCentralOpsCountForTesting(), 1u);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_TRUE(mgr.isOtaTeardownInProgress());
    EXPECT_FALSE(mgr.isOtaBtMemReleased());
    EXPECT_FALSE(mgr.isAdvertising());
    EXPECT_EQ(stub_bt_mem_release_count(), 0);
    EXPECT_EQ(mgr.getStackDeinitCountForTesting(), 0u);

    // Worker processes Teardown (pushed to front ahead of queued Connect)
    EXPECT_TRUE(mgr.processNextWorkerCommandForTesting());
    EXPECT_TRUE(mgr.isOtaBtMemReleased());
    EXPECT_EQ(stub_bt_mem_release_count(), 1);
    EXPECT_EQ(mgr.getStackDeinitCountForTesting(), 1u);

    // Next tick transitions Paused -> Disabled and clears worker handle
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_FALSE(mgr.isOtaTeardownInProgress());
    EXPECT_EQ(stub_task_force_delete_count(), 0);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_AbortWhileWorkerTeardownInFlightDefersRebootUntilBtReleased) {
    BLEManager mgr;
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);

    mgr.setWorkerTaskForTesting(reinterpret_cast<void*>(0x1234));
    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(0);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);
    ASSERT_TRUE(mgr.isOtaTeardownInProgress());

    // Abort arrives before worker finishes teardown: must NOT resume BLE or reboot prematurely
    mgr.handleOtaPreparingForTesting(false);
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_FALSE(mgr.wasOtaRecoveryRebootTriggered());
    EXPECT_EQ(stub_esp_restart_count(), 0);

    // Once worker completes teardown and releases BT memory, next tick triggers recovery reboot
    EXPECT_TRUE(mgr.processNextWorkerCommandForTesting());
    mgr.tick(30);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_TRUE(mgr.isOtaBtMemReleased());
    EXPECT_TRUE(mgr.wasOtaRecoveryRebootTriggered());
    EXPECT_EQ(stub_esp_restart_count(), 1);
}

TEST_F(BLEManagerOtaTest, OtaPreparing_FullTeardownBlocksNewOpsAndResumeWhileInFlight) {
    BLEManager mgr;
    DummyClientProvider cli;
    ASSERT_TRUE(mgr.registerClientProvider(&cli));
    mgr.setAppStateForTesting(AppState::Running);
    mgr.tick(0);
    ASSERT_EQ(mgr.getState(), BLEManager::State::Active);

    mgr.setWorkerTaskForTesting(reinterpret_cast<void*>(0x1234));
    mgr.setOtaMode(BLEOtaMode::FullTeardown);
    mgr.setOtaTeardownThresholdBytes(0);

    mgr.handleOtaPreparingForTesting(true);
    mgr.tick(10);
    ASSERT_TRUE(mgr.isOtaTeardownInProgress());

    mgr.resume();
    EXPECT_EQ(mgr.getState(), BLEManager::State::Paused);
    EXPECT_FALSE(mgr.startDiscovery("dummy_cli", 5000));

    BLEPeerAddress addr;
    BLEPeerAddress::parse("AA:BB:CC:DD:EE:FF", BLEPeerAddress::Type::Public, addr);
    EXPECT_FALSE(mgr.pair("dummy_cli", addr));
    EXPECT_FALSE(mgr.forget("dummy_cli"));

    // Cleanly complete worker teardown before ~BLEManager() runs
    EXPECT_TRUE(mgr.processNextWorkerCommandForTesting());
    mgr.tick(20);
    EXPECT_EQ(mgr.getState(), BLEManager::State::Disabled);
    EXPECT_EQ(stub_task_force_delete_count(), 0);
}
