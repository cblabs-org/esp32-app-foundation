/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Library: lib/OtaBootState/OtaBootState.hpp
 * Description: Pre-setup one-shot RTC_NOINIT_ATTR mailbox for Dedicated OTA
 *              Maintenance Boot (#341). Zero module dependencies — safe to
 *              invoke from bleInUse(), Application, AuthManager, OTAUpdateManager,
 *              and optional-module early guards.
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include "types/BootMode.hpp"

/**
 * @brief Intent of a pending Dedicated OTA Maintenance Boot.
 */
enum class OtaBootIntent : uint8_t {
    None         = 0, ///< Normal application boot (no OTA maintenance intent)
    PullUpdate   = 1, ///< GitHub manifest pull-OTA update
    UploadWindow = 2  ///< Manual signed firmware upload window (120 s idle timeout)
};

/**
 * @brief Outcome persisted from an OTA Maintenance Boot back to Normal boot.
 */
enum class OtaBootOutcome : uint8_t {
    None          = 0, ///< No outcome recorded
    Failed        = 1, ///< Update or upload failed in maintenance boot
    WifiTimeout   = 2, ///< Wi-Fi STA did not connect within maintenance timeout
    UploadTimeout = 3  ///< Upload window expired without receiving firmware
};

/**
 * @brief Pre-setup RTC_NOINIT_ATTR mailbox coordinating OTA maintenance reboots.
 *
 * Latching is one-shot and idempotent within a boot: the first call to
 * latchEarly() validates esp_reset_reason() == ESP_RST_SW, magic word,
 * schemaVersion, and IEEE CRC-32, copies the payload into BSS LatchedState,
 * and unconditionally zeroes the RTC_NOINIT request buffer so any subsequent
 * panic, watchdog reset, brownout, or power loss falls back to BootMode::Normal.
 */
class OtaBootState {
public:
    static constexpr uint32_t kRequestMagic  = 0x4F544142u; ///< "OTAB"
    static constexpr uint32_t kResultMagic   = 0x4F544152u; ///< "OTAR"
    static constexpr uint8_t  kSchemaVersion = 1u;          ///< Mailbox schema version

    /**
     * @brief In-RAM snapshot latched once per boot by latchEarly().
     */
    struct LatchedState {
        BootMode      bootMode = BootMode::Normal;
        OtaBootIntent intent   = OtaBootIntent::None;
        bool          hasSessionToken = false;
        uint8_t       sessionToken[16] = {};
        char          channel[16] = {};
        char          expectedVersion[32] = {};

        /** @brief Convenience check for Dedicated OTA Maintenance Boot. */
        bool isOtaMaintenance() const { return bootMode == BootMode::OtaMaintenance; }
    };

    /**
     * @brief Latch and immediately disarm any pending RTC_NOINIT boot request.
     *
     * Idempotent within a single boot. Safe to call during C++ static
     * initialization and from Arduino initArduino()'s bleInUse() hook.
     *
     * @return Const reference to the latched boot state in BSS RAM.
     */
    static const LatchedState& latchEarly();

    /**
     * @brief Arm a one-shot PullUpdate maintenance boot for the next esp_restart().
     *
     * Clears any stale OtaBootResult before writing the new request.
     *
     * @param channel         Release channel name (may be nullptr).
     * @param expectedVersion Expected target version string (may be nullptr).
     * @return true if armed successfully.
     */
    static bool armPullUpdate(const char* channel, const char* expectedVersion);

    /**
     * @brief Arm a one-shot UploadWindow maintenance boot for the next esp_restart().
     *
     * Clears any stale OtaBootResult before writing the new request. Optionally
     * carries an active 16-byte AuthManager portal session token across the reboot.
     *
     * @param sessionToken    Optional 16-byte session token buffer.
     * @param hasSessionToken True when sessionToken carries an active session.
     * @return true if armed successfully.
     */
    static bool armUploadWindow(const uint8_t* sessionToken = nullptr,
                                bool hasSessionToken = false);

    /**
     * @brief Zero any pending OtaBootRequest in RTC_NOINIT_ATTR.
     */
    static void clearRequest();

    /**
     * @brief Scrub the latched session token from BSS RAM after AuthManager consumes it.
     */
    static void clearLatchedSessionToken();

    /**
     * @brief Record a maintenance boot failure/timeout outcome for Normal boot consumption.
     *
     * @param outcome   Outcome category.
     * @param errorCode Optional numeric error code (e.g. HTTP or ESP_ERR code).
     * @param message   Optional human-readable error message (truncated to 79 chars).
     */
    static void writeResult(OtaBootOutcome outcome, int16_t errorCode, const char* message);

    /**
     * @brief Consume and immediately clear any pending OtaBootResult from RTC_NOINIT_ATTR.
     *
     * Requires esp_reset_reason() == ESP_RST_SW, matching magic, schemaVersion,
     * valid IEEE CRC-32, and a non-None outcome.
     *
     * @param outcomeOut   [out] Consumed outcome (OtaBootOutcome::None if invalid/absent).
     * @param errorCodeOut [out] Consumed numeric error code (0 if invalid/absent).
     * @param msgBuf       [out] Optional buffer receiving the error message.
     * @param msgBufSize   Size of msgBuf in bytes.
     * @return true if a valid non-None result was consumed; false otherwise.
     */
    static bool consumeResult(OtaBootOutcome& outcomeOut,
                              int16_t& errorCodeOut,
                              char* msgBuf,
                              size_t msgBufSize);

    /**
     * @brief Reset latched BSS state and zero RTC_NOINIT buffers for unit tests.
     */
    static void resetForTesting();

#ifdef UNIT_TEST
    /** @brief Reset only latched BSS state without zeroing RTC_NOINIT storage (simulates reboot). */
    static void simulateRebootKeepRtcForTesting();

    /** @brief Corrupt the stored request CRC-32 for negative testing. */
    static void corruptRequestCrcForTesting();

    /** @brief Corrupt the stored result CRC-32 for negative testing. */
    static void corruptResultCrcForTesting();
#endif
};
