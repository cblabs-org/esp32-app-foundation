/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: include/types/SemVer.hpp
 * Description: Header-only SemVer engine for firmware version parsing,
 *              formatting, validation, and comparison on ESP32 and host.
 *              Uses wide uint32_t components with direct lexicographical
 *              comparison (no bit-packing) and strict fail-closed parsing
 *              with zero heap allocation.
 *
 * Canonical cross-language contract: include/types/semver_spec.json
 *   - channels:      ["dev", "beta", "rc", "stable"] (precedence 0..3)
 *   - max_component: 4294967295 (UINT32_MAX)
 *
 * Exported Symbols:
 * - Channel:                  Enum class for release channels (DEV, BETA, RC, STABLE)
 * - kMaxVersionComponent:     Maximum allowed numeric value for major/minor/patch/preNum
 * - kChannelCount:            Total number of defined release channels (4)
 * - FirmwareVersion:          Struct holding parsed version components (uint32_t fields)
 * - isValidChannel():         Checks whether a raw numeric channel value is valid
 * - isPreRelease():           Returns true when channel != Channel::STABLE
 * - meetsChannelFloor():      Returns true when candidate channel >= floor channel
 * - channelToString():        Converts Channel enum to string, or nullptr if invalid
 * - parseChannel():           Fail-closed channel string parser
 * - parseVersionTag():        Fail-closed version tag parser (never mutates out on failure)
 * - formatVersion():          Zero-heap formatter returning false on truncation/invalid state
 * - currentFirmwareVersion(): Compile-time validated FirmwareVersion from VERSION_* macros
 * - Comparison operators:     constexpr <, >, ==, !=, <=, >= on FirmwareVersion
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

/**
 * @brief Release channel classification for firmware versions.
 *
 * Values match include/types/semver_spec.json and scripts/semver_tags.py.
 * The ordering invariant DEV < BETA < RC < STABLE is enforced by direct
 * comparison in the FirmwareVersion relational operators.
 */
enum class Channel : uint8_t {
    DEV    = 0,   ///< Development / nightly builds
    BETA   = 1,   ///< Beta pre-releases
    RC     = 2,   ///< Release candidates
    STABLE = 3,   ///< Production releases
};

/// Maximum valid value for major, minor, patch, and preNum components.
inline constexpr uint32_t kMaxVersionComponent = UINT32_MAX;

/// Number of defined release channels (must match semver_spec.json).
inline constexpr uint8_t kChannelCount = 4;

/**
 * @brief Parsed semantic version with channel and pre-release number.
 *
 * Stack-allocated, zero heap usage, no String objects. All numeric fields are
 * uint32_t and compared lexicographically — no bit-packing or wrap-around.
 */
struct FirmwareVersion {
    uint32_t major   = 0;
    uint32_t minor   = 0;
    uint32_t patch   = 0;
    Channel  channel = Channel::STABLE;
    uint32_t preNum  = 0;
};

namespace semver_detail {

inline constexpr bool isAsciiDigit(char c) {
    return c >= '0' && c <= '9';
}

/**
 * @brief Strictly parse an unsigned base-10 integer into uint32_t.
 *
 * Rejects empty input, non-digits, signs, whitespace, multi-digit leading
 * zeros (e.g. "01"), and values exceeding kMaxVersionComponent.
 */
inline bool parseUnsigned32(const char*& p, uint32_t& out) {
    if (!isAsciiDigit(*p)) {
        return false;
    }
    if (*p == '0' && isAsciiDigit(p[1])) {
        return false;
    }

    uint64_t val = 0;
    while (isAsciiDigit(*p)) {
        val = (val * 10u) + static_cast<uint64_t>(*p - '0');
        if (val > static_cast<uint64_t>(kMaxVersionComponent)) {
            return false;
        }
        ++p;
    }

    out = static_cast<uint32_t>(val);
    return true;
}

/**
 * @brief Match a pre-release channel token at a strict token boundary.
 *
 * Token must be immediately followed by '\0' or '.'.
 */
inline bool matchChannelToken(const char*& p, const char* token, size_t len) {
    if (std::strncmp(p, token, len) != 0) {
        return false;
    }
    const char next = p[len];
    if (next != '\0' && next != '.') {
        return false;
    }
    p += len;
    return true;
}

template <typename T>
constexpr bool isValidComponentValue(T value) {
    return value >= 0 && static_cast<uint64_t>(value) <= static_cast<uint64_t>(kMaxVersionComponent);
}

}  // namespace semver_detail

// ---------------------------------------------------------------------------
// Channel helpers
// ---------------------------------------------------------------------------

/**
 * @brief Return true if raw represents a defined Channel enumerator.
 */
inline constexpr bool isValidChannel(uint32_t raw) {
    return raw <= static_cast<uint32_t>(Channel::STABLE);
}

/**
 * @brief Return true if the version belongs to a pre-release channel.
 */
inline constexpr bool isPreRelease(const FirmwareVersion& v) {
    return v.channel != Channel::STABLE;
}

/**
 * @brief Return true if candidate's channel meets or exceeds floor stability.
 */
inline constexpr bool meetsChannelFloor(const FirmwareVersion& candidate, Channel floor) {
    return static_cast<uint8_t>(candidate.channel) >= static_cast<uint8_t>(floor);
}

/**
 * @brief Convert a Channel enum value to its canonical string representation.
 *
 * Fail-closed: returns nullptr for invalid/unknown enum values.
 */
inline const char* channelToString(Channel ch) {
    switch (ch) {
        case Channel::DEV:    return "dev";
        case Channel::BETA:   return "beta";
        case Channel::RC:     return "rc";
        case Channel::STABLE: return "stable";
        default:              return nullptr;
    }
}

/**
 * @brief Strictly parse a channel string into a Channel enum value.
 *
 * Accepted inputs (case-sensitive): "dev", "beta", "rc", "stable".
 * Fail-closed: returns false and leaves @p out unchanged on nullptr or
 * unrecognised input.
 */
[[nodiscard]] inline bool parseChannel(const char* str, Channel& out) {
    if (str == nullptr) {
        return false;
    }
    if (std::strcmp(str, "dev") == 0) {
        out = Channel::DEV;
        return true;
    }
    if (std::strcmp(str, "beta") == 0) {
        out = Channel::BETA;
        return true;
    }
    if (std::strcmp(str, "rc") == 0) {
        out = Channel::RC;
        return true;
    }
    if (std::strcmp(str, "stable") == 0) {
        out = Channel::STABLE;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Parsing & formatting
// ---------------------------------------------------------------------------

/**
 * @brief Strictly parse a SemVer firmware version tag into @p out.
 *
 * Accepted formats:
 *   - "[v|V]MAJOR.MINOR.PATCH"
 *   - "[v|V]MAJOR.MINOR.PATCH-(dev|beta|rc).PRE_NUM"
 *   - "[v|V]MAJOR.MINOR.PATCH-(dev|beta|rc)"  (legacy unnumbered → preNum = 0)
 *
 * Fail-closed: rejects nullptr, empty input, leading/trailing whitespace,
 * signs, multi-digit leading zeros, numeric overflow beyond UINT32_MAX,
 * unknown pre-release channels (e.g. "-alpha.1"), "-stable.N", trailing dots
 * (e.g. "-beta."), and trailing junk/build metadata. Never modifies @p out on
 * failure.
 *
 * @param tag Null-terminated tag string to parse.
 * @param out Destination struct written only on full success.
 * @return true if @p tag is valid and @p out was populated; false otherwise.
 */
[[nodiscard]] inline bool parseVersionTag(const char* tag, FirmwareVersion& out) {
    if (tag == nullptr || *tag == '\0') {
        return false;
    }

    const char* p = tag;
    if (*p == 'v' || *p == 'V') {
        ++p;
    }

    FirmwareVersion tmp{};
    if (!semver_detail::parseUnsigned32(p, tmp.major) || *p != '.') {
        return false;
    }
    ++p;  // skip '.'

    if (!semver_detail::parseUnsigned32(p, tmp.minor) || *p != '.') {
        return false;
    }
    ++p;  // skip '.'

    if (!semver_detail::parseUnsigned32(p, tmp.patch)) {
        return false;
    }

    if (*p == '\0') {
        tmp.channel = Channel::STABLE;
        tmp.preNum  = 0;
        out         = tmp;
        return true;
    }

    if (*p != '-') {
        return false;
    }
    ++p;  // skip '-'

    if (semver_detail::matchChannelToken(p, "dev", 3)) {
        tmp.channel = Channel::DEV;
    } else if (semver_detail::matchChannelToken(p, "beta", 4)) {
        tmp.channel = Channel::BETA;
    } else if (semver_detail::matchChannelToken(p, "rc", 2)) {
        tmp.channel = Channel::RC;
    } else {
        return false;
    }

    if (*p == '\0') {
        // Legacy unnumbered pre-release form (e.g. "v0.0.7-beta")
        tmp.preNum = 0;
        out        = tmp;
        return true;
    }

    if (*p != '.') {
        return false;
    }
    ++p;  // skip '.'

    if (!semver_detail::parseUnsigned32(p, tmp.preNum) || *p != '\0') {
        return false;
    }

    out = tmp;
    return true;
}

/**
 * @brief Format a FirmwareVersion into a caller-provided stack buffer.
 *
 * Formats as "[v]MAJOR.MINOR.PATCH" for Channel::STABLE or
 * "[v]MAJOR.MINOR.PATCH-<channel>.<preNum>" for pre-release channels.
 * Fail-closed: returns false on null/empty buffer, invalid channel, non-zero
 * preNum with Channel::STABLE, or truncation.
 */
[[nodiscard]] inline bool formatVersion(const FirmwareVersion& v,
                                        char* buf,
                                        size_t bufSize,
                                        bool includeVPrefix = false) {
    if (buf == nullptr || bufSize == 0) {
        return false;
    }
    buf[0] = '\0';

    const char* chStr = channelToString(v.channel);
    if (chStr == nullptr) {
        return false;
    }

    const char* prefix = includeVPrefix ? "v" : "";
    int written = 0;
    if (v.channel == Channel::STABLE) {
        if (v.preNum != 0) {
            return false;
        }
        written = std::snprintf(
            buf, bufSize, "%s%lu.%lu.%lu",
            prefix,
            static_cast<unsigned long>(v.major),
            static_cast<unsigned long>(v.minor),
            static_cast<unsigned long>(v.patch));
    } else {
        written = std::snprintf(
            buf, bufSize, "%s%lu.%lu.%lu-%s.%lu",
            prefix,
            static_cast<unsigned long>(v.major),
            static_cast<unsigned long>(v.minor),
            static_cast<unsigned long>(v.patch),
            chStr,
            static_cast<unsigned long>(v.preNum));
    }

    if (written <= 0 || static_cast<size_t>(written) >= bufSize) {
        buf[0] = '\0';
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Comparison operators — direct lexicographical comparison (no bit-packing)
// ---------------------------------------------------------------------------

inline constexpr bool operator==(const FirmwareVersion& a, const FirmwareVersion& b) {
    return a.major == b.major
        && a.minor == b.minor
        && a.patch == b.patch
        && static_cast<uint8_t>(a.channel) == static_cast<uint8_t>(b.channel)
        && a.preNum == b.preNum;
}

inline constexpr bool operator!=(const FirmwareVersion& a, const FirmwareVersion& b) {
    return !(a == b);
}

inline constexpr bool operator<(const FirmwareVersion& a, const FirmwareVersion& b) {
    if (a.major != b.major) return a.major < b.major;
    if (a.minor != b.minor) return a.minor < b.minor;
    if (a.patch != b.patch) return a.patch < b.patch;
    if (static_cast<uint8_t>(a.channel) != static_cast<uint8_t>(b.channel)) {
        return static_cast<uint8_t>(a.channel) < static_cast<uint8_t>(b.channel);
    }
    return a.preNum < b.preNum;
}

inline constexpr bool operator>(const FirmwareVersion& a, const FirmwareVersion& b) {
    return b < a;
}

inline constexpr bool operator<=(const FirmwareVersion& a, const FirmwareVersion& b) {
    return !(b < a);
}

inline constexpr bool operator>=(const FirmwareVersion& a, const FirmwareVersion& b) {
    return !(a < b);
}

// ---------------------------------------------------------------------------
// Build-time current firmware version helper
// ---------------------------------------------------------------------------

#if defined(VERSION_MAJOR) && defined(VERSION_MINOR) && defined(VERSION_PATCH) \
    && defined(VERSION_CHANNEL) && defined(VERSION_PRE_NUM)

/**
 * @brief Return the running firmware's SemVer from compile-time VERSION_* flags.
 *
 * Compile-time assertions fail the build loudly if any injected macro is out
 * of range or pairs Channel::STABLE with a non-zero pre-release number.
 */
inline constexpr FirmwareVersion currentFirmwareVersion() {
    static_assert(semver_detail::isValidComponentValue(VERSION_MAJOR),
                  "VERSION_MAJOR must be in [0, UINT32_MAX]");
    static_assert(semver_detail::isValidComponentValue(VERSION_MINOR),
                  "VERSION_MINOR must be in [0, UINT32_MAX]");
    static_assert(semver_detail::isValidComponentValue(VERSION_PATCH),
                  "VERSION_PATCH must be in [0, UINT32_MAX]");
    static_assert(VERSION_CHANNEL >= 0 && VERSION_CHANNEL <= static_cast<int>(Channel::STABLE),
                  "VERSION_CHANNEL must be in [0, 3] (DEV=0, BETA=1, RC=2, STABLE=3)");
    static_assert(semver_detail::isValidComponentValue(VERSION_PRE_NUM),
                  "VERSION_PRE_NUM must be in [0, UINT32_MAX]");
    static_assert(VERSION_CHANNEL != static_cast<int>(Channel::STABLE) || VERSION_PRE_NUM == 0,
                  "VERSION_PRE_NUM must be 0 when VERSION_CHANNEL is STABLE (3)");

    return FirmwareVersion{
        static_cast<uint32_t>(VERSION_MAJOR),
        static_cast<uint32_t>(VERSION_MINOR),
        static_cast<uint32_t>(VERSION_PATCH),
        static_cast<Channel>(VERSION_CHANNEL),
        static_cast<uint32_t>(VERSION_PRE_NUM),
    };
}

#endif  // VERSION_* macros defined
