/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_native_u8g2_hooks.h
 * Description: C test hooks exposed by the stateful u8g2_native_stubs.c for
 *              panel geometry selection (128x64 vs 256x64) and buffer/call
 *              observation across unit tests.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 0 (default): 128x64 SSD1306; non-zero: 256x64 SSD1322. */
extern int g_native_u8g2_use_256x64;

/** @brief Number of u8g2_SendBuffer() calls since last reset. */
extern uint32_t g_u8g2_send_buffer_count;

/** @brief Number of drawing primitive calls since last reset. */
extern uint32_t g_u8g2_draw_call_count;

/** @brief Last value passed to u8x8_SetContrast(). */
extern uint8_t g_u8g2_last_contrast;

/** @brief Last value passed to u8x8_SetPowerSave(). */
extern uint8_t g_u8g2_last_power_save;

/** @brief Last value passed to u8x8_SetFlipMode(). */
extern uint8_t g_u8g2_last_flip_mode;

/** @brief Reset call counters and tracked hardware state registers. */
void native_u8g2_reset_counters(void);

#ifdef __cplusplus
}
#endif
