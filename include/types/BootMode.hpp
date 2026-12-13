/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: include/types/BootMode.hpp
 * Description: Boot-mode enum distinguishing normal application operation from
 *              Dedicated OTA Maintenance Boot (#341).
 */

#pragma once

#include <cstdint>

/**
 * @brief Device boot operating mode latched once pre-setup from OtaBootState.
 *
 * Normal:         Full framework + consumer application boot.
 * OtaMaintenance: Minimal-manifest OTA maintenance boot (BLE/DataManager/consumer
 *                 modules skipped to preserve clean internal DRAM and avoid
 *                 runtime NimBLE teardown).
 */
enum class BootMode : uint8_t {
    Normal         = 0, ///< Normal full application boot
    OtaMaintenance = 1  ///< Minimal-manifest Dedicated OTA Maintenance Boot
};
