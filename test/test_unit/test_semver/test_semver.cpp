/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Test: test/test_unit/test_semver/test_semver.cpp
 * Description: GoogleTest suite for the header-only SemVer engine exposed via
 *              include/AppFoundation.h / include/types/SemVer.hpp. Validates
 *              strict fail-closed parsing, wide uint32_t bounds, overflow
 *              rejection, formatting, channel helpers, and lexicographical
 *              comparison without bit-packing.
 */

#include <gtest/gtest.h>
#include "AppFoundation.h"
#include <cstdint>
#include <cstring>

class SemVerTest : public ::testing::Test {
protected:
    void SetUp() override {}
};

// ---------------------------------------------------------------------------
// parseVersionTag valid inputs
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, ParseStableWithV) {
    FirmwareVersion v{};
    ASSERT_TRUE(parseVersionTag("v3.1.0", v));
    EXPECT_EQ(v.major, 3u);
    EXPECT_EQ(v.minor, 1u);
    EXPECT_EQ(v.patch, 0u);
    EXPECT_EQ(v.channel, Channel::STABLE);
    EXPECT_EQ(v.preNum, 0u);
    EXPECT_FALSE(isPreRelease(v));
}

TEST_F(SemVerTest, ParseStableWithUppercaseV) {
    FirmwareVersion v{};
    ASSERT_TRUE(parseVersionTag("V3.1.0", v));
    EXPECT_EQ(v.major, 3u);
    EXPECT_EQ(v.minor, 1u);
    EXPECT_EQ(v.patch, 0u);
    EXPECT_EQ(v.channel, Channel::STABLE);
    EXPECT_EQ(v.preNum, 0u);
}

TEST_F(SemVerTest, ParseWithoutLeadingV) {
    FirmwareVersion v{};
    ASSERT_TRUE(parseVersionTag("3.1.0", v));
    EXPECT_EQ(v.major, 3u);
    EXPECT_EQ(v.minor, 1u);
    EXPECT_EQ(v.patch, 0u);
    EXPECT_EQ(v.channel, Channel::STABLE);
    EXPECT_EQ(v.preNum, 0u);
}

TEST_F(SemVerTest, ParseZeroVersion) {
    FirmwareVersion v{};
    ASSERT_TRUE(parseVersionTag("v0.0.0", v));
    EXPECT_EQ(v.major, 0u);
    EXPECT_EQ(v.minor, 0u);
    EXPECT_EQ(v.patch, 0u);
    EXPECT_EQ(v.channel, Channel::STABLE);
    EXPECT_EQ(v.preNum, 0u);
}

TEST_F(SemVerTest, ParseDevBetaRC) {
    FirmwareVersion v{};

    ASSERT_TRUE(parseVersionTag("v3.1.0-dev.3", v));
    EXPECT_EQ(v.channel, Channel::DEV);
    EXPECT_EQ(v.preNum, 3u);
    EXPECT_TRUE(isPreRelease(v));

    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.1", v));
    EXPECT_EQ(v.channel, Channel::BETA);
    EXPECT_EQ(v.preNum, 1u);
    EXPECT_TRUE(isPreRelease(v));

    ASSERT_TRUE(parseVersionTag("v3.1.0-rc.12", v));
    EXPECT_EQ(v.channel, Channel::RC);
    EXPECT_EQ(v.preNum, 12u);
    EXPECT_TRUE(isPreRelease(v));
}

TEST_F(SemVerTest, ParseLegacyUnnumberedPreRelease) {
    FirmwareVersion beta0{};
    FirmwareVersion beta1{};
    ASSERT_TRUE(parseVersionTag("v0.0.7-beta", beta0));
    ASSERT_TRUE(parseVersionTag("v0.0.7-beta.1", beta1));

    EXPECT_EQ(beta0.major, 0u);
    EXPECT_EQ(beta0.minor, 0u);
    EXPECT_EQ(beta0.patch, 7u);
    EXPECT_EQ(beta0.channel, Channel::BETA);
    EXPECT_EQ(beta0.preNum, 0u);
    EXPECT_LT(beta0, beta1);
}

// ---------------------------------------------------------------------------
// Wide uint32_t bounds (regression tests for old 4-bit/6-bit/8-bit limits)
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, RealRepoDev93DoesNotCorruptIntoBeta) {
    FirmwareVersion dev93{};
    FirmwareVersion beta4{};
    FirmwareVersion beta63{};
    FirmwareVersion beta64{};
    FirmwareVersion beta129{};
    FirmwareVersion stable{};

    ASSERT_TRUE(parseVersionTag("v0.0.12-dev.93", dev93));
    ASSERT_TRUE(parseVersionTag("v0.0.12-beta.4", beta4));
    ASSERT_TRUE(parseVersionTag("v1.0.0-beta.63", beta63));
    ASSERT_TRUE(parseVersionTag("v1.0.0-beta.64", beta64));
    ASSERT_TRUE(parseVersionTag("v1.0.0-beta.129", beta129));
    ASSERT_TRUE(parseVersionTag("v1.0.0", stable));

    EXPECT_EQ(dev93.channel, Channel::DEV);
    EXPECT_EQ(dev93.preNum, 93u);
    EXPECT_LT(dev93, beta4);
    EXPECT_GT(beta64, beta63);
    EXPECT_GT(beta129, beta64);
    EXPECT_LT(beta129, stable);
}

TEST_F(SemVerTest, ComponentsAbove255AndUpToUint32Max) {
    FirmwareVersion v255{};
    FirmwareVersion v256{};
    FirmwareVersion vMax{};
    FirmwareVersion vMaxPre{};

    ASSERT_TRUE(parseVersionTag("v255.255.255", v255));
    ASSERT_TRUE(parseVersionTag("v256.0.0", v256));
    ASSERT_TRUE(parseVersionTag("v4294967295.4294967295.4294967295", vMax));
    ASSERT_TRUE(parseVersionTag("v4294967295.4294967295.4294967295-rc.4294967295", vMaxPre));

    EXPECT_EQ(v256.major, 256u);
    EXPECT_GT(v256, v255);
    EXPECT_EQ(vMax.major, UINT32_MAX);
    EXPECT_EQ(vMax.minor, UINT32_MAX);
    EXPECT_EQ(vMax.patch, UINT32_MAX);
    EXPECT_EQ(vMaxPre.preNum, UINT32_MAX);
    EXPECT_GT(vMax, vMaxPre);
}

// ---------------------------------------------------------------------------
// Fail-closed rejection (must return false and leave out untouched)
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, ParseRejectsOverflowMalformedAndUnknownChannels) {
    const char* badTags[] = {
        nullptr,
        "",
        "garbage",
        "v",
        "1.2",
        "2.foo",
        "1.2.3.4",
        "v1.0.0-alpha.1",
        "v1.0.0-.1",
        "v1.0.0-devfoo",
        "v1.0.0-beta.",
        "v1.0.0-beta.1.2",
        "v1.0.0-stable.1",
        "v1.0.0-stable",
        "v01.0.0",
        "v1.02.0",
        "v1.0.03",
        "v1.0.0-beta.01",
        "-1.0.0",
        "+1.0.0",
        " 1.0.0",
        "1.0.0 ",
        "1.0.0+build.1",
        "vv1.0.0",
        "v4294967296.0.0",
        "v0.4294967296.0",
        "v0.0.4294967296",
        "v1.0.0-beta.4294967296",
        "v99999999999999999999.0.0",
    };

    for (const char* bad : badTags) {
        FirmwareVersion sentinel{ 9, 8, 7, Channel::RC, 6 };
        EXPECT_FALSE(parseVersionTag(bad, sentinel)) << "Expected rejection for: " << (bad ? bad : "<null>");
        EXPECT_EQ(sentinel.major, 9u);
        EXPECT_EQ(sentinel.minor, 8u);
        EXPECT_EQ(sentinel.patch, 7u);
        EXPECT_EQ(sentinel.channel, Channel::RC);
        EXPECT_EQ(sentinel.preNum, 6u);
    }
}

// ---------------------------------------------------------------------------
// Comparison operators
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, ComparisonOperatorsAllSix) {
    FirmwareVersion dev{};
    FirmwareVersion beta1{};
    FirmwareVersion beta2{};
    FirmwareVersion rc1{};
    FirmwareVersion stable{};
    FirmwareVersion stableCopy{};
    FirmwareVersion nextMinor{};

    ASSERT_TRUE(parseVersionTag("v3.1.0-dev.1", dev));
    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.1", beta1));
    ASSERT_TRUE(parseVersionTag("v3.1.0-beta.2", beta2));
    ASSERT_TRUE(parseVersionTag("v3.1.0-rc.1", rc1));
    ASSERT_TRUE(parseVersionTag("v3.1.0", stable));
    ASSERT_TRUE(parseVersionTag("3.1.0", stableCopy));
    ASSERT_TRUE(parseVersionTag("v3.2.0-dev.1", nextMinor));

    EXPECT_LT(dev, beta1);
    EXPECT_LT(beta1, beta2);
    EXPECT_LT(beta2, rc1);
    EXPECT_LT(rc1, stable);
    EXPECT_LT(stable, nextMinor);

    EXPECT_EQ(stable, stableCopy);
    EXPECT_NE(stable, rc1);
    EXPECT_LE(stable, stableCopy);
    EXPECT_GE(stable, stableCopy);
    EXPECT_LE(beta1, beta2);
    EXPECT_GE(beta2, beta1);
    EXPECT_GT(nextMinor, stable);
}

TEST_F(SemVerTest, MajorBoundary) {
    FirmwareVersion v3{};
    FirmwareVersion v2{};
    ASSERT_TRUE(parseVersionTag("v3.0.0", v3));
    ASSERT_TRUE(parseVersionTag("v2.255.255", v2));
    EXPECT_GT(v3, v2);
}

// ---------------------------------------------------------------------------
// Channel helpers
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, ChannelRoundTripAndStrings) {
    const Channel channels[] = { Channel::DEV, Channel::BETA, Channel::RC, Channel::STABLE };
    const char* names[]      = { "dev", "beta", "rc", "stable" };

    for (size_t i = 0; i < 4; ++i) {
        const char* str = channelToString(channels[i]);
        ASSERT_NE(str, nullptr);
        EXPECT_STREQ(str, names[i]);

        Channel parsed = Channel::DEV;
        ASSERT_TRUE(parseChannel(str, parsed));
        EXPECT_EQ(parsed, channels[i]);
        EXPECT_TRUE(isValidChannel(static_cast<uint32_t>(channels[i])));
    }

    EXPECT_EQ(channelToString(static_cast<Channel>(99)), nullptr);
    EXPECT_FALSE(isValidChannel(4));
}

TEST_F(SemVerTest, ParseChannelRejectsUnknownAndNull) {
    const char* bad[] = { nullptr, "", "nightly", "alpha", "STABLE", "Beta", " dev" };
    for (const char* s : bad) {
        Channel sentinel = Channel::BETA;
        EXPECT_FALSE(parseChannel(s, sentinel)) << "Expected rejection for: " << (s ? s : "<null>");
        EXPECT_EQ(sentinel, Channel::BETA);
    }
}

TEST_F(SemVerTest, MeetsChannelFloor) {
    FirmwareVersion dev{};
    FirmwareVersion beta{};
    FirmwareVersion rc{};
    FirmwareVersion stable{};
    ASSERT_TRUE(parseVersionTag("v1.0.0-dev.1", dev));
    ASSERT_TRUE(parseVersionTag("v1.0.0-beta.1", beta));
    ASSERT_TRUE(parseVersionTag("v1.0.0-rc.1", rc));
    ASSERT_TRUE(parseVersionTag("v1.0.0", stable));

    EXPECT_TRUE(meetsChannelFloor(dev, Channel::DEV));
    EXPECT_FALSE(meetsChannelFloor(dev, Channel::BETA));
    EXPECT_TRUE(meetsChannelFloor(beta, Channel::DEV));
    EXPECT_TRUE(meetsChannelFloor(beta, Channel::BETA));
    EXPECT_FALSE(meetsChannelFloor(beta, Channel::RC));
    EXPECT_TRUE(meetsChannelFloor(rc, Channel::BETA));
    EXPECT_FALSE(meetsChannelFloor(rc, Channel::STABLE));
    EXPECT_TRUE(meetsChannelFloor(stable, Channel::STABLE));
}

// ---------------------------------------------------------------------------
// formatVersion & currentFirmwareVersion
// ---------------------------------------------------------------------------

TEST_F(SemVerTest, FormatVersionHandlesValidAndInvalidInputs) {
    char buf[64];

    FirmwareVersion stable{ 3, 1, 0, Channel::STABLE, 0 };
    ASSERT_TRUE(formatVersion(stable, buf, sizeof(buf)));
    EXPECT_STREQ(buf, "3.1.0");
    ASSERT_TRUE(formatVersion(stable, buf, sizeof(buf), true));
    EXPECT_STREQ(buf, "v3.1.0");

    FirmwareVersion beta{ 1, 0, 1, Channel::BETA, 64 };
    ASSERT_TRUE(formatVersion(beta, buf, sizeof(buf)));
    EXPECT_STREQ(buf, "1.0.1-beta.64");
    ASSERT_TRUE(formatVersion(beta, buf, sizeof(buf), true));
    EXPECT_STREQ(buf, "v1.0.1-beta.64");

    // Truncation fails closed and leaves buf empty
    char tiny[5];
    EXPECT_FALSE(formatVersion(beta, tiny, sizeof(tiny)));
    EXPECT_STREQ(tiny, "");
    EXPECT_FALSE(formatVersion(beta, nullptr, sizeof(buf)));
    EXPECT_FALSE(formatVersion(beta, buf, 0));

    // Invalid channel and non-zero stable preNum fail closed
    FirmwareVersion badCh{ 1, 0, 0, static_cast<Channel>(99), 0 };
    EXPECT_FALSE(formatVersion(badCh, buf, sizeof(buf)));
    FirmwareVersion badStable{ 1, 0, 0, Channel::STABLE, 1 };
    EXPECT_FALSE(formatVersion(badStable, buf, sizeof(buf)));
}

TEST_F(SemVerTest, CurrentFirmwareVersionMatchesBuildMacros) {
    constexpr FirmwareVersion current = currentFirmwareVersion();
    EXPECT_EQ(current.major, static_cast<uint32_t>(VERSION_MAJOR));
    EXPECT_EQ(current.minor, static_cast<uint32_t>(VERSION_MINOR));
    EXPECT_EQ(current.patch, static_cast<uint32_t>(VERSION_PATCH));
    EXPECT_EQ(current.channel, static_cast<Channel>(VERSION_CHANNEL));
    EXPECT_EQ(current.preNum, static_cast<uint32_t>(VERSION_PRE_NUM));
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
