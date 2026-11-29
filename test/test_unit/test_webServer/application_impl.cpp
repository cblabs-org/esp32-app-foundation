/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_webServer/application_impl.cpp
 * Description: Unity-build shim that directly includes Application.cpp into
 *              the test_webServer build target so OTAUpdateManager contributor
 *              tests can link Application symbols on native builds.
 */

#include "../../../modules/Application/Application.cpp"
