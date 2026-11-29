/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/stubs/platform/esp_bt.h
 * Description: Native unit-test stub for ESP-IDF esp_bt.h (esp_bt_mem_release).
 */

#pragma once

#include <cstdint>

typedef enum {
    ESP_BT_MODE_IDLE       = 0x00,
    ESP_BT_MODE_BLE        = 0x01,
    ESP_BT_MODE_CLASSIC_BT = 0x02,
    ESP_BT_MODE_BTDM       = 0x03,
} esp_bt_mode_t;

inline int& stub_bt_mem_release_count_storage() {
    static int s_releaseCount = 0;
    return s_releaseCount;
}

inline int stub_bt_mem_release_count() {
    return stub_bt_mem_release_count_storage();
}

inline void stub_reset_bt_mem_release_count() {
    stub_bt_mem_release_count_storage() = 0;
}

inline int esp_bt_mem_release(esp_bt_mode_t mode) {
    (void)mode;
    ++stub_bt_mem_release_count_storage();
    return 0;
}
