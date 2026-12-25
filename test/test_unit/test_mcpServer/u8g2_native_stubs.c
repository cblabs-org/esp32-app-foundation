/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/u8g2_native_stubs.c
 * Description: Stateful native U8g2 C stubs providing real u8x8_display_info_t
 *              geometry and tile buffers for both 128x64 (SSD1306) and 256x64
 *              (SSD1322), sendBuffer() counters, and deterministic sentinel
 *              buffer writes so unit tests verify dirty-gated rendering and
 *              1bpp tile snapshot capture against real u8g2gl and U8G2GLUI.
 */

#include "clib/u8g2.h"
#include "clib/u8x8.h"
#include "test_native_u8g2_hooks.h"

#include <string.h>

/* ── Global test hooks ─────────────────────────────────────────────────────── */

int g_native_u8g2_use_256x64 = 0;
uint32_t g_u8g2_send_buffer_count = 0;
uint32_t g_u8g2_draw_call_count = 0;
uint8_t g_u8g2_last_contrast = 0;
uint8_t g_u8g2_last_power_save = 0;
uint8_t g_u8g2_last_flip_mode = 0;

void native_u8g2_reset_counters(void) {
    g_u8g2_send_buffer_count = 0;
    g_u8g2_draw_call_count = 0;
    g_u8g2_last_contrast = 0;
    g_u8g2_last_power_save = 0;
    g_u8g2_last_flip_mode = 0;
}

/* ── Static display descriptors & tile buffers ─────────────────────────────── */

static u8x8_display_info_t s_info_128x64 = {
    .chip_enable_level = 0,
    .chip_disable_level = 1,
    .post_chip_enable_wait_ns = 0,
    .pre_chip_disable_wait_ns = 0,
    .reset_pulse_width_ms = 0,
    .post_reset_wait_ms = 0,
    .sda_setup_time_ns = 0,
    .sck_pulse_width_ns = 0,
    .sck_clock_hz = 400000UL,
    .spi_mode = 0,
    .i2c_bus_clock_100kHz = 4,
    .data_setup_time_ns = 0,
    .write_pulse_width_ns = 0,
    .tile_width = 16,
    .tile_height = 8,
    .default_x_offset = 0,
    .flipmode_x_offset = 0,
    .pixel_width = 128,
    .pixel_height = 64
};

static u8x8_display_info_t s_info_256x64 = {
    .chip_enable_level = 0,
    .chip_disable_level = 1,
    .post_chip_enable_wait_ns = 0,
    .pre_chip_disable_wait_ns = 0,
    .reset_pulse_width_ms = 0,
    .post_reset_wait_ms = 0,
    .sda_setup_time_ns = 0,
    .sck_pulse_width_ns = 0,
    .sck_clock_hz = 10000000UL,
    .spi_mode = 0,
    .i2c_bus_clock_100kHz = 4,
    .data_setup_time_ns = 0,
    .write_pulse_width_ns = 0,
    .tile_width = 32,
    .tile_height = 8,
    .default_x_offset = 0,
    .flipmode_x_offset = 0,
    .pixel_width = 256,
    .pixel_height = 64
};

static uint8_t s_tile_buf_128x64[16 * 8 * 8]; /* 1024 bytes */
static uint8_t s_tile_buf_256x64[32 * 8 * 8]; /* 2048 bytes */

/* ── Internal buffer sentinel helpers ──────────────────────────────────────── */

static size_t tile_buf_bytes(const u8g2_t *u8g2) {
    if (!u8g2 || !u8g2->u8x8.display_info) {
        return 0;
    }
    return (size_t)u8g2->u8x8.display_info->tile_width * (size_t)u8g2->tile_buf_height * 8U;
}

static void stamp_pixel(u8g2_t *u8g2, int x, int y, uint8_t pattern_bit) {
    if (!u8g2 || !u8g2->tile_buf_ptr || !u8g2->u8x8.display_info) {
        return;
    }
    if (x < 0 || y < 0 || x >= (int)u8g2->width || y >= (int)u8g2->height) {
        return;
    }
    const size_t stride = (size_t)u8g2->u8x8.display_info->tile_width * 8U;
    const size_t idx = (size_t)(y / 8) * stride + (size_t)x;
    const uint8_t mask = (uint8_t)(1U << (y & 7));
    if (u8g2->draw_color == 0) {
        u8g2->tile_buf_ptr[idx] &= (uint8_t)(~mask);
    } else if (u8g2->draw_color == 2) {
        if (pattern_bit) {
            u8g2->tile_buf_ptr[idx] ^= mask;
        }
    } else {
        if (pattern_bit) {
            u8g2->tile_buf_ptr[idx] |= mask;
        }
    }
}

static void stamp_rect(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                       u8g2_uint_t w, u8g2_uint_t h, uint8_t seed) {
    if (!u8g2 || !u8g2->tile_buf_ptr || w == 0 || h == 0) {
        return;
    }
    for (u8g2_uint_t dy = 0; dy < h && (y + dy) < u8g2->height; ++dy) {
        for (u8g2_uint_t dx = 0; dx < w && (x + dx) < u8g2->width; ++dx) {
            uint8_t bit = (uint8_t)(((dx + dy + seed) & 1U) || seed == 0xFFU);
            stamp_pixel(u8g2, (int)(x + dx), (int)(y + dy), bit);
        }
    }
}

static u8g2_uint_t stamp_string(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y, const char *str) {
    if (!str) {
        return 0;
    }
    const size_t len = strlen(str);
    u8g2_uint_t cx = x;
    for (size_t i = 0; i < len; ++i) {
        uint8_t ch = (uint8_t)str[i];
        /* Write deterministic character bits so different text alters the tile buffer. */
        for (int row = 0; row < 8; ++row) {
            uint8_t bit = (uint8_t)((ch >> (row & 7)) & 1U);
            stamp_pixel(u8g2, (int)cx + (row & 3), (int)y + row, (uint8_t)(bit | (ch != ' ')));
        }
        stamp_pixel(u8g2, (int)cx, (int)y, (uint8_t)(ch & 1U));
        cx = (u8g2_uint_t)(cx + 6);
    }
    return (u8g2_uint_t)(len * 6U);
}

/* ── Buffer lifecycle ──────────────────────────────────────────────────────── */

void u8g2_ClearBuffer(u8g2_t *u8g2) {
    if (!u8g2 || !u8g2->tile_buf_ptr) {
        return;
    }
    const size_t bytes = tile_buf_bytes(u8g2);
    memset(u8g2->tile_buf_ptr, 0, bytes);
}

void u8g2_ClearDisplay(u8g2_t *u8g2) {
    u8g2_ClearBuffer(u8g2);
}

void u8g2_SendBuffer(u8g2_t *u8g2) {
    (void)u8g2;
    ++g_u8g2_send_buffer_count;
}

/* ── Drawing functions ─────────────────────────────────────────────────────── */

void u8g2_DrawBox(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                  u8g2_uint_t w, u8g2_uint_t h) {
    ++g_u8g2_draw_call_count;
    stamp_rect(u8g2, x, y, w, h, 0xFFU);
}

void u8g2_DrawFrame(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                    u8g2_uint_t w, u8g2_uint_t h) {
    ++g_u8g2_draw_call_count;
    stamp_rect(u8g2, x, y, w, 1, 0xFFU);
    if (h > 1) {
        stamp_rect(u8g2, x, (u8g2_uint_t)(y + h - 1), w, 1, 0xFFU);
    }
    stamp_rect(u8g2, x, y, 1, h, 0xFFU);
    if (w > 1) {
        stamp_rect(u8g2, (u8g2_uint_t)(x + w - 1), y, 1, h, 0xFFU);
    }
}

void u8g2_DrawRBox(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                   u8g2_uint_t w, u8g2_uint_t h, u8g2_uint_t r) {
    (void)r;
    u8g2_DrawBox(u8g2, x, y, w, h);
}

void u8g2_DrawRFrame(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                     u8g2_uint_t w, u8g2_uint_t h, u8g2_uint_t r) {
    (void)r;
    u8g2_DrawFrame(u8g2, x, y, w, h);
}

u8g2_uint_t u8g2_DrawGlyph(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                           uint16_t encoding) {
    ++g_u8g2_draw_call_count;
    stamp_rect(u8g2, x, y, 4, 6, (uint8_t)(encoding & 0x7FU));
    return 6;
}

void u8g2_DrawHVLine(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                     u8g2_uint_t len, uint8_t dir) {
    ++g_u8g2_draw_call_count;
    if (dir == 0) {
        stamp_rect(u8g2, x, y, len, 1, 0xFFU);
    } else if (dir == 1) {
        stamp_rect(u8g2, x, y, 1, len, 0xFFU);
    } else {
        stamp_rect(u8g2, x, y, 1, 1, 0xFFU);
    }
}

void u8g2_DrawHLine(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y, u8g2_uint_t len) {
    u8g2_DrawHVLine(u8g2, x, y, len, 0);
}

void u8g2_DrawVLine(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y, u8g2_uint_t len) {
    u8g2_DrawHVLine(u8g2, x, y, len, 1);
}

void u8g2_DrawPixel(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y) {
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x, (int)y, 1);
}

void u8g2_DrawLine(u8g2_t *u8g2, u8g2_uint_t x1, u8g2_uint_t y1,
                   u8g2_uint_t x2, u8g2_uint_t y2) {
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x1, (int)y1, 1);
    stamp_pixel(u8g2, (int)x2, (int)y2, 1);
}

void u8g2_DrawTriangle(u8g2_t *u8g2, int16_t x0, int16_t y0,
                       int16_t x1, int16_t y1,
                       int16_t x2, int16_t y2) {
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, x0, y0, 1);
    stamp_pixel(u8g2, x1, y1, 1);
    stamp_pixel(u8g2, x2, y2, 1);
}

void u8g2_DrawCircle(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                     u8g2_uint_t rad, uint8_t option) {
    (void)option;
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x0, (int)y0, 1);
    if (rad > 0) {
        stamp_pixel(u8g2, (int)(x0 + rad), (int)y0, 1);
    }
}

void u8g2_DrawDisc(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                   u8g2_uint_t rad, uint8_t option) {
    (void)option;
    ++g_u8g2_draw_call_count;
    stamp_rect(u8g2, x0, y0, (u8g2_uint_t)(rad + 1), (u8g2_uint_t)(rad + 1), 0xFFU);
}

void u8g2_DrawEllipse(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                      u8g2_uint_t rx, u8g2_uint_t ry, uint8_t option) {
    (void)rx; (void)ry; (void)option;
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x0, (int)y0, 1);
}

void u8g2_DrawFilledEllipse(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                            u8g2_uint_t rx, u8g2_uint_t ry, uint8_t option) {
    (void)option;
    ++g_u8g2_draw_call_count;
    stamp_rect(u8g2, x0, y0, rx > 0 ? rx : 1, ry > 0 ? ry : 1, 0xFFU);
}

void u8g2_DrawArc(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                  u8g2_uint_t rad, uint8_t start, uint8_t end) {
    (void)rad; (void)start; (void)end;
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x0, (int)y0, 1);
}

u8g2_uint_t u8g2_DrawStr(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                         const char *str) {
    ++g_u8g2_draw_call_count;
    return stamp_string(u8g2, x, y, str);
}

u8g2_uint_t u8g2_DrawUTF8(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                          const char *str) {
    ++g_u8g2_draw_call_count;
    return stamp_string(u8g2, x, y, str);
}

void u8g2_DrawXBM(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                  u8g2_uint_t w, u8g2_uint_t h, const uint8_t *bitmap) {
    ++g_u8g2_draw_call_count;
    if (!bitmap) {
        return;
    }
    const u8g2_uint_t row_bytes = (u8g2_uint_t)((w + 7U) / 8U);
    for (u8g2_uint_t dy = 0; dy < h; ++dy) {
        for (u8g2_uint_t dx = 0; dx < w; ++dx) {
            uint8_t byte = bitmap[(size_t)dy * row_bytes + (dx / 8U)];
            stamp_pixel(u8g2, (int)(x + dx), (int)(y + dy), (uint8_t)((byte >> (dx & 7U)) & 1U));
        }
    }
}

void u8g2_DrawXBMP(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y,
                   u8g2_uint_t w, u8g2_uint_t h, const uint8_t *bitmap) {
    u8g2_DrawXBM(u8g2, x, y, w, h, bitmap);
}

void u8g2_DrawLog(u8g2_t *u8g2, u8g2_uint_t x, u8g2_uint_t y, u8log_t *u8log) {
    (void)u8log;
    ++g_u8g2_draw_call_count;
    stamp_pixel(u8g2, (int)x, (int)y, 1);
}

uint8_t u8g2_IsIntersection(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                            u8g2_uint_t x1, u8g2_uint_t y1) {
    (void)u8g2; (void)x0; (void)y0; (void)x1; (void)y1;
    return 1;
}

/* ── Measurement functions ─────────────────────────────────────────────────── */

u8g2_uint_t u8g2_GetStrWidth(u8g2_t *u8g2, const char *str) {
    (void)u8g2;
    return str ? (u8g2_uint_t)(strlen(str) * 6U) : 0;
}

u8g2_uint_t u8g2_GetUTF8Width(u8g2_t *u8g2, const char *str) {
    return u8g2_GetStrWidth(u8g2, str);
}

int8_t u8g2_GetGlyphWidth(u8g2_t *u8g2, uint16_t requested_encoding) {
    (void)u8g2; (void)requested_encoding;
    return 6;
}

/* ── State functions ───────────────────────────────────────────────────────── */

void u8g2_SetClipWindow(u8g2_t *u8g2, u8g2_uint_t x0, u8g2_uint_t y0,
                        u8g2_uint_t x1, u8g2_uint_t y1) {
    if (!u8g2) {
        return;
    }
    u8g2->clip_x0 = x0;
    u8g2->clip_y0 = y0;
    u8g2->clip_x1 = x1;
    u8g2->clip_y1 = y1;
    u8g2->is_page_clip_window_intersection = 1;
}

void u8g2_SetMaxClipWindow(u8g2_t *u8g2) {
    if (!u8g2) {
        return;
    }
    u8g2->clip_x0 = 0;
    u8g2->clip_y0 = 0;
    u8g2->clip_x1 = u8g2->width;
    u8g2->clip_y1 = u8g2->height;
    u8g2->is_page_clip_window_intersection = 1;
}

void u8g2_SetDrawColor(u8g2_t *u8g2, uint8_t color) {
    if (u8g2) {
        u8g2->draw_color = color;
    }
}

void u8g2_SetBitmapMode(u8g2_t *u8g2, uint8_t is_transparent) {
    if (u8g2) {
        u8g2->bitmap_transparency = is_transparent;
    }
}

void u8g2_SetFont(u8g2_t *u8g2, const uint8_t *font) {
    if (u8g2) {
        u8g2->font = font;
        u8g2->font_ref_ascent = 8;
        u8g2->font_ref_descent = -2;
    }
}

void u8g2_SetFontMode(u8g2_t *u8g2, uint8_t is_transparent) {
    if (u8g2) {
        u8g2->font_decode.is_transparent = is_transparent;
    }
}

void u8g2_SetFontPosTop(u8g2_t *u8g2) {
    (void)u8g2;
}

void u8g2_SetFontRefHeightAll(u8g2_t *u8g2) {
    if (u8g2) {
        u8g2->font_height_mode = 2;
        u8g2->font_ref_ascent = 8;
        u8g2->font_ref_descent = -2;
    }
}

void u8g2_SetFontRefHeightText(u8g2_t *u8g2) {
    if (u8g2) {
        u8g2->font_height_mode = 0;
        u8g2->font_ref_ascent = 8;
        u8g2->font_ref_descent = -2;
    }
}

void u8g2_SetFontRefHeightExtendedText(u8g2_t *u8g2) {
    if (u8g2) {
        u8g2->font_height_mode = 1;
        u8g2->font_ref_ascent = 8;
        u8g2->font_ref_descent = -2;
    }
}

void u8log_Init(u8log_t *u8log, uint8_t width, uint8_t height, uint8_t *buf) {
    (void)u8log; (void)width; (void)height; (void)buf;
}

void u8log_WriteChar(u8log_t *u8log, uint8_t c) {
    (void)u8log; (void)c;
}

void u8g2_UpdateDisplayArea(u8g2_t *u8g2, uint8_t tx, uint8_t ty,
                            uint8_t tw, uint8_t th) {
    (void)u8g2; (void)tx; (void)ty; (void)tw; (void)th;
}

/* ── U8X8 low-level functions ──────────────────────────────────────────────── */

void u8x8_InitDisplay(u8x8_t *u8x8) {
    (void)u8x8;
}

void u8x8_SetContrast(u8x8_t *u8x8, uint8_t value) {
    (void)u8x8;
    g_u8g2_last_contrast = value;
}

void u8x8_SetPowerSave(u8x8_t *u8x8, uint8_t is_enable) {
    (void)u8x8;
    g_u8g2_last_power_save = is_enable;
}

void u8x8_SetFlipMode(u8x8_t *u8x8, uint8_t mode) {
    (void)u8x8;
    g_u8g2_last_flip_mode = mode;
}

uint16_t u8x8_ascii_next(u8x8_t *u8x8, uint8_t b) {
    (void)u8x8;
    return b;
}

void u8x8_utf8_init(u8x8_t *u8x8) {
    if (u8x8) {
        u8x8->utf8_state = 0;
    }
}

uint16_t u8x8_utf8_next(u8x8_t *u8x8, uint8_t b) {
    if (b == 0) {
        if (u8x8) {
            u8x8->utf8_state = 0;
        }
        return 0xFFFFU;
    }
    if (!u8x8) {
        return b;
    }
    if (u8x8->utf8_state == 0) {
        if (b >= 0xC2U && b <= 0xDFU) {
            u8x8->utf8_state = (uint8_t)(b & 0x1FU);
            return 0xFFFEU;
        }
        return b;
    }
    uint16_t codepoint = (uint16_t)(((uint16_t)u8x8->utf8_state << 6) | (b & 0x3FU));
    u8x8->utf8_state = 0;
    return codepoint;
}

/* ── Display setup functions ───────────────────────────────────────────────── */

static void setup_common(u8g2_t *u8g2,
                         const u8g2_cb_t *rotation,
                         u8x8_msg_cb byte_cb,
                         u8x8_msg_cb gpio_cb,
                         u8x8_display_info_t *info,
                         uint8_t *tile_buf) {
    if (!u8g2) {
        return;
    }
    memset(u8g2, 0, sizeof(*u8g2));
    u8g2->u8x8.display_info = info;
    u8g2->u8x8.byte_cb = byte_cb;
    u8g2->u8x8.gpio_and_delay_cb = gpio_cb;
    u8g2->cb = rotation ? rotation : &u8g2_cb_r0;
    u8g2->tile_buf_ptr = tile_buf;
    u8g2->tile_buf_height = info->tile_height;
    u8g2->pixel_buf_width = info->pixel_width;
    u8g2->pixel_buf_height = info->pixel_height;
    u8g2->width = info->pixel_width;
    u8g2->height = info->pixel_height;
    u8g2->user_x0 = 0;
    u8g2->user_y0 = 0;
    u8g2->user_x1 = info->pixel_width;
    u8g2->user_y1 = info->pixel_height;
    u8g2->clip_x0 = 0;
    u8g2->clip_y0 = 0;
    u8g2->clip_x1 = info->pixel_width;
    u8g2->clip_y1 = info->pixel_height;
    u8g2->is_page_clip_window_intersection = 1;
    u8g2->draw_color = 1;
    u8g2->font_ref_ascent = 8;
    u8g2->font_ref_descent = -2;
    memset(tile_buf, 0, (size_t)info->tile_width * (size_t)info->tile_height * 8U);
}

void u8g2_Setup_ssd1322_nhd_256x64_f(u8g2_t *u8g2,
                                     const u8g2_cb_t *rotation,
                                     u8x8_msg_cb byte_cb,
                                     u8x8_msg_cb gpio_cb) {
    setup_common(u8g2, rotation, byte_cb, gpio_cb, &s_info_256x64, s_tile_buf_256x64);
}

void u8g2_Setup_ssd1306_i2c_128x64_noname_f(u8g2_t *u8g2,
                                             const u8g2_cb_t *rotation,
                                             u8x8_msg_cb byte_cb,
                                             u8x8_msg_cb gpio_cb) {
    if (g_native_u8g2_use_256x64) {
        u8g2_Setup_ssd1322_nhd_256x64_f(u8g2, rotation, byte_cb, gpio_cb);
        return;
    }
    setup_common(u8g2, rotation, byte_cb, gpio_cb, &s_info_128x64, s_tile_buf_128x64);
}

uint8_t u8x8_byte_empty(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    (void)u8x8; (void)msg; (void)arg_int; (void)arg_ptr;
    return 1;
}

uint8_t u8x8_dummy_cb(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    (void)u8x8; (void)msg; (void)arg_int; (void)arg_ptr;
    return 1;
}

/* ── Rotation constants ────────────────────────────────────────────────────── */

const u8g2_cb_t u8g2_cb_r0 = { NULL, NULL, NULL };

/* ── Font data (placeholder arrays satisfying extern declarations) ─────────── */

const uint8_t u8g2_font_5x7_mf[] = { 0 };
const uint8_t u8g2_font_helvB10_tr[] = { 0 };
const uint8_t u8g2_font_helvB12_tr[] = { 0 };
const uint8_t u8g2_font_helvR08_tf[] = { 0 };
const uint8_t u8g2_font_helvR08_tr[] = { 0 };
const uint8_t u8g2_font_helvR10_tr[] = { 0 };
const uint8_t u8g2_font_open_iconic_embedded_2x_t[] = { 0 };
