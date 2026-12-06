#pragma once
#include <stdint.h>

typedef struct {
    uint8_t  magic;
    uint8_t  segment_count;
    uint8_t  spi_mode;
    uint8_t  spi_speed:4;
    uint8_t  spi_size:4;
    uint32_t entry_addr;
    uint8_t  wp_pin;
    uint8_t  spi_pin_drv[3];
    uint8_t  chip_id[2];
    uint8_t  min_chip_rev;
    uint16_t min_chip_rev_full;
    uint16_t max_chip_rev_full;
    uint8_t  reserved[4];
    uint8_t  hash_appended;
} __attribute__((packed)) esp_image_header_t;
static_assert(sizeof(esp_image_header_t) == 24, "esp_image_header_t must be 24 bytes");

typedef struct {
    uint32_t load_addr;
    uint32_t data_len;
} esp_image_segment_header_t;
static_assert(sizeof(esp_image_segment_header_t) == 8, "esp_image_segment_header_t must be 8 bytes");
