/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: include/interfaces/IOtaMaintenanceModule.hpp
 * Description: Compile-time tag interface marking framework modules allowed to
 *              register and run during Dedicated OTA Maintenance Boot (#341).
 */

#pragma once

/**
 * @brief Compile-time allowlist tag for Dedicated OTA Maintenance Boot.
 *
 * Modules inheriting publicly from IOtaMaintenanceModule are admitted by
 * Application::registerModule<T>() when BootMode::OtaMaintenance is active.
 * All other modules (consumer modules, BLE, DataManager, MCPServer, HA,
 * buttons, encoders) are skipped cleanly without modifying consumer main.cpp.
 *
 * Intentionally an empty non-virtual tag struct so classes with single or
 * multiple inheritance incur zero extra vptr/vtable overhead while
 * `std::is_base_of_v<IOtaMaintenanceModule, T>` evaluates at compile time.
 */
struct IOtaMaintenanceModule {};
