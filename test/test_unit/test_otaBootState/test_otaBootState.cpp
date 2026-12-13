/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_otaBootState/test_otaBootState.cpp
 * Description: GoogleTest unit-test suite for OtaBootState pre-setup RTC_NOINIT mailbox.
 */

#include <gtest/gtest.h>
#include <cstring>
#include "OtaBootState.hpp"
#include <esp_system.h>

class OtaBootStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        stub_set_reset_reason(ESP_RST_POWERON);
        OtaBootState::resetForTesting();
    }

    void TearDown() override {
        stub_set_reset_reason(ESP_RST_POWERON);
        OtaBootState::resetForTesting();
    }
};

TEST_F(OtaBootStateTest, DefaultPowerOnUninitializedLatchesNormal) {
    stub_set_reset_reason(ESP_RST_POWERON);
    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::Normal);
    EXPECT_EQ(state.intent, OtaBootIntent::None);
    EXPECT_FALSE(state.isOtaMaintenance());
    EXPECT_FALSE(state.hasSessionToken);
}

TEST_F(OtaBootStateTest, ArmPullUpdateAndSwResetLatchesOnceAndDisarms) {
    ASSERT_TRUE(OtaBootState::armPullUpdate("beta", "v1.2.3"));
    stub_set_reset_reason(ESP_RST_SW);

    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::OtaMaintenance);
    EXPECT_TRUE(state.isOtaMaintenance());
    EXPECT_EQ(state.intent, OtaBootIntent::PullUpdate);
    EXPECT_FALSE(state.hasSessionToken);
    EXPECT_STREQ(state.channel, "beta");
    EXPECT_STREQ(state.expectedVersion, "v1.2.3");

    // Idempotent within the same boot.
    const auto& sameBoot = OtaBootState::latchEarly();
    EXPECT_EQ(sameBoot.bootMode, BootMode::OtaMaintenance);
    EXPECT_EQ(sameBoot.intent, OtaBootIntent::PullUpdate);

    // Simulated next boot without re-arming (RTC preserved): request was already disarmed.
    OtaBootState::simulateRebootKeepRtcForTesting();
    const auto& nextBoot = OtaBootState::latchEarly();
    EXPECT_EQ(nextBoot.bootMode, BootMode::Normal);
    EXPECT_EQ(nextBoot.intent, OtaBootIntent::None);
    EXPECT_FALSE(nextBoot.isOtaMaintenance());

    // Full resetForTesting() without re-arming also yields Normal.
    OtaBootState::resetForTesting();
    const auto& afterReset = OtaBootState::latchEarly();
    EXPECT_EQ(afterReset.bootMode, BootMode::Normal);
}

TEST_F(OtaBootStateTest, ArmUploadWindowPreservesSessionTokenOneShot) {
    const uint8_t token[16] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10
    };
    ASSERT_TRUE(OtaBootState::armUploadWindow(token, true));
    stub_set_reset_reason(ESP_RST_SW);

    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::OtaMaintenance);
    EXPECT_TRUE(state.isOtaMaintenance());
    EXPECT_EQ(state.intent, OtaBootIntent::UploadWindow);
    EXPECT_TRUE(state.hasSessionToken);
    EXPECT_EQ(std::memcmp(state.sessionToken, token, 16), 0);

    // Scrub latched token after AuthManager consumes it.
    OtaBootState::clearLatchedSessionToken();
    EXPECT_FALSE(OtaBootState::latchEarly().hasSessionToken);
    const uint8_t zeros[16] = {};
    EXPECT_EQ(std::memcmp(OtaBootState::latchEarly().sessionToken, zeros, 16), 0);

    // Next boot must fall back to Normal (one-shot).
    OtaBootState::simulateRebootKeepRtcForTesting();
    const auto& nextBoot = OtaBootState::latchEarly();
    EXPECT_EQ(nextBoot.bootMode, BootMode::Normal);
    EXPECT_FALSE(nextBoot.hasSessionToken);
}

TEST_F(OtaBootStateTest, NonSwResetRejectsAndZeroesArmedRequest) {
    ASSERT_TRUE(OtaBootState::armPullUpdate("stable", "v2.0.0"));
    stub_set_reset_reason(ESP_RST_PANIC);

    const auto& panicBoot = OtaBootState::latchEarly();
    EXPECT_EQ(panicBoot.bootMode, BootMode::Normal);
    EXPECT_EQ(panicBoot.intent, OtaBootIntent::None);

    // Even if a subsequent boot has ESP_RST_SW, the rejected request was zeroed.
    OtaBootState::simulateRebootKeepRtcForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    const auto& nextSwBoot = OtaBootState::latchEarly();
    EXPECT_EQ(nextSwBoot.bootMode, BootMode::Normal);
}

TEST_F(OtaBootStateTest, PowerOnResetRejectsArmedRequest) {
    ASSERT_TRUE(OtaBootState::armUploadWindow(nullptr, false));
    stub_set_reset_reason(ESP_RST_POWERON);

    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::Normal);
    EXPECT_EQ(state.intent, OtaBootIntent::None);
}

TEST_F(OtaBootStateTest, CorruptedRequestCrcFailsClosedToNormal) {
    ASSERT_TRUE(OtaBootState::armPullUpdate("dev", "v0.9.0-dev.1"));
    OtaBootState::corruptRequestCrcForTesting();
    stub_set_reset_reason(ESP_RST_SW);

    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::Normal);
    EXPECT_EQ(state.intent, OtaBootIntent::None);
    EXPECT_FALSE(state.isOtaMaintenance());
}

TEST_F(OtaBootStateTest, ClearRequestPreventsMaintenanceBoot) {
    ASSERT_TRUE(OtaBootState::armPullUpdate("stable", "v1.0.0"));
    OtaBootState::clearRequest();
    stub_set_reset_reason(ESP_RST_SW);

    const auto& state = OtaBootState::latchEarly();
    EXPECT_EQ(state.bootMode, BootMode::Normal);
}

TEST_F(OtaBootStateTest, WriteAndConsumeResultRoundTripAndOneShot) {
    OtaBootState::writeResult(OtaBootOutcome::WifiTimeout, 408, "Wi-Fi timed out after 45s");
    stub_set_reset_reason(ESP_RST_SW);

    OtaBootOutcome outcome = OtaBootOutcome::None;
    int16_t errCode = 0;
    char msg[80] = {};
    EXPECT_TRUE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
    EXPECT_EQ(outcome, OtaBootOutcome::WifiTimeout);
    EXPECT_EQ(errCode, 408);
    EXPECT_STREQ(msg, "Wi-Fi timed out after 45s");

    // Second consume returns false (one-shot cleared).
    outcome = OtaBootOutcome::Failed;
    errCode = -1;
    EXPECT_FALSE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
    EXPECT_EQ(outcome, OtaBootOutcome::None);
    EXPECT_EQ(errCode, 0);
    EXPECT_STREQ(msg, "");
}

TEST_F(OtaBootStateTest, ConsumeResultRejectsPowerOnAndCorruptedCrc) {
    OtaBootState::writeResult(OtaBootOutcome::Failed, -12, "Signature verify failed");
    stub_set_reset_reason(ESP_RST_POWERON);

    OtaBootOutcome outcome = OtaBootOutcome::None;
    int16_t errCode = 0;
    char msg[80] = {};
    EXPECT_FALSE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
    EXPECT_EQ(outcome, OtaBootOutcome::None);

    // Write again, corrupt CRC, and test under ESP_RST_SW.
    OtaBootState::writeResult(OtaBootOutcome::UploadTimeout, 0, "Upload window expired");
    OtaBootState::corruptResultCrcForTesting();
    stub_set_reset_reason(ESP_RST_SW);
    EXPECT_FALSE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
    EXPECT_EQ(outcome, OtaBootOutcome::None);
}

TEST_F(OtaBootStateTest, ArmingClearsStaleResult) {
    OtaBootState::writeResult(OtaBootOutcome::Failed, 500, "Old error");
    ASSERT_TRUE(OtaBootState::armPullUpdate("stable", "v1.0.1"));
    stub_set_reset_reason(ESP_RST_SW);

    OtaBootOutcome outcome = OtaBootOutcome::None;
    int16_t errCode = 0;
    char msg[80] = {};
    EXPECT_FALSE(OtaBootState::consumeResult(outcome, errCode, msg, sizeof(msg)));
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
