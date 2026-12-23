/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_unit/test_ota_channel/test_ota_channel.cpp
 * Description: GoogleTest suite for OTA release channel support. Validates
 *              SemVer comparison across channels, fail-closed channel parsing,
 *              stability floor checks, and round-trips.
 */

#include <gtest/gtest.h>
#include "types/SemVer.hpp"
#include <cstring>

class OTAChannelTest : public ::testing::Test {
protected:
    void SetUp() override {}
};

// ---------------------------------------------------------------------------
// SemVer channel comparison tests
// ---------------------------------------------------------------------------

TEST_F(OTAChannelTest, StableGreaterThanBeta) {
    FirmwareVersion stable{};
    FirmwareVersion beta{};
    ASSERT_TRUE(parseVersionTag("v3.1.0", stable));
    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.1", beta));
    EXPECT_GT(stable, beta);
}

TEST_F(OTAChannelTest, BetaTwoGreaterThanBetaOne) {
    FirmwareVersion beta2{};
    FirmwareVersion beta1{};
    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.2", beta2));
    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.1", beta1));
    EXPECT_GT(beta2, beta1);
}

TEST_F(OTAChannelTest, HigherMinorTrumpsChannel) {
    FirmwareVersion devHigher{};
    FirmwareVersion stable{};
    ASSERT_TRUE(parseVersionTag("v3.2.0-dev.1", devHigher));
    ASSERT_TRUE(parseVersionTag("v3.1.0", stable));
    EXPECT_GT(devHigher, stable);
}

TEST_F(OTAChannelTest, DevHighPreNumStaysBelowBeta) {
    FirmwareVersion dev93{};
    FirmwareVersion beta4{};
    ASSERT_TRUE(parseVersionTag("v0.0.12-dev.93", dev93));
    ASSERT_TRUE(parseVersionTag("v0.0.12-beta.4", beta4));
    EXPECT_LT(dev93, beta4);
}

// ---------------------------------------------------------------------------
// parseChannel fail-closed tests
// ---------------------------------------------------------------------------

TEST_F(OTAChannelTest, ParseChannelBeta) {
    Channel ch = Channel::STABLE;
    ASSERT_TRUE(parseChannel("beta", ch));
    EXPECT_EQ(ch, Channel::BETA);
}

TEST_F(OTAChannelTest, ParseChannelDev) {
    Channel ch = Channel::STABLE;
    ASSERT_TRUE(parseChannel("dev", ch));
    EXPECT_EQ(ch, Channel::DEV);
}

TEST_F(OTAChannelTest, ParseChannelRC) {
    Channel ch = Channel::STABLE;
    ASSERT_TRUE(parseChannel("rc", ch));
    EXPECT_EQ(ch, Channel::RC);
}

TEST_F(OTAChannelTest, ParseChannelStable) {
    Channel ch = Channel::DEV;
    ASSERT_TRUE(parseChannel("stable", ch));
    EXPECT_EQ(ch, Channel::STABLE);
}

TEST_F(OTAChannelTest, ParseChannelRejectsUnknown) {
    Channel ch = Channel::BETA;
    EXPECT_FALSE(parseChannel("nightly", ch));
    EXPECT_EQ(ch, Channel::BETA);
    EXPECT_FALSE(parseChannel("alpha", ch));
    EXPECT_EQ(ch, Channel::BETA);
}

TEST_F(OTAChannelTest, ParseChannelRejectsNull) {
    Channel ch = Channel::DEV;
    EXPECT_FALSE(parseChannel(nullptr, ch));
    EXPECT_EQ(ch, Channel::DEV);
}

// ---------------------------------------------------------------------------
// channelToString tests
// ---------------------------------------------------------------------------

TEST_F(OTAChannelTest, ChannelToStringValues) {
    EXPECT_STREQ(channelToString(Channel::BETA), "beta");
    EXPECT_STREQ(channelToString(Channel::DEV), "dev");
    EXPECT_STREQ(channelToString(Channel::RC), "rc");
    EXPECT_STREQ(channelToString(Channel::STABLE), "stable");
    EXPECT_EQ(channelToString(static_cast<Channel>(99)), nullptr);
}

// ---------------------------------------------------------------------------
// Channel round-trip & floor tests
// ---------------------------------------------------------------------------

TEST_F(OTAChannelTest, RoundTripAllChannels) {
    for (Channel expected : { Channel::DEV, Channel::BETA, Channel::RC, Channel::STABLE }) {
        Channel actual = Channel::DEV;
        ASSERT_TRUE(parseChannel(channelToString(expected), actual));
        EXPECT_EQ(actual, expected);
    }
}

TEST_F(OTAChannelTest, ChannelFloorOrdering) {
    FirmwareVersion dev{};
    FirmwareVersion beta{};
    FirmwareVersion rc{};
    FirmwareVersion stable{};
    ASSERT_TRUE(parseVersionTag("v1.0.0-dev.1", dev));
    ASSERT_TRUE(parseVersionTag("v1.0.0-beta.1", beta));
    ASSERT_TRUE(parseVersionTag("v1.0.0-rc.1", rc));
    ASSERT_TRUE(parseVersionTag("v1.0.0", stable));

    EXPECT_TRUE(meetsChannelFloor(stable, Channel::DEV));
    EXPECT_TRUE(meetsChannelFloor(stable, Channel::BETA));
    EXPECT_TRUE(meetsChannelFloor(stable, Channel::RC));
    EXPECT_TRUE(meetsChannelFloor(stable, Channel::STABLE));
    EXPECT_FALSE(meetsChannelFloor(rc, Channel::STABLE));
    EXPECT_FALSE(meetsChannelFloor(beta, Channel::RC));
    EXPECT_FALSE(meetsChannelFloor(dev, Channel::BETA));
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
