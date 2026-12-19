#pragma once
#include "esp_partition.h"
#include "esp_app_format.h"

#ifndef ESP_IMAGE_HEADER_MAGIC
#define ESP_IMAGE_HEADER_MAGIC 0xE9
#endif

typedef enum {
    ESP_IMAGE_VERIFY = 0,
    ESP_IMAGE_VERIFY_SILENT = 1,
    ESP_IMAGE_VERIFY_CHIP_ID = 2
} esp_image_verify_mode_t;

typedef struct {
    uint32_t start_addr;
    uint32_t image_len;
} esp_image_metadata_t;

struct MockImageFormatState {
    esp_err_t verifyResult = ESP_OK;
    int verifyCalls = 0;
    bool lastDataWasNonNull = false;
    uint32_t lastOffset = 0;
    uint32_t lastSize = 0;
};

inline MockImageFormatState& _mockImageFormatState() {
    static MockImageFormatState state;
    return state;
}

inline esp_err_t esp_image_verify(esp_image_verify_mode_t mode,
                                  const esp_partition_pos_t* part,
                                  esp_image_metadata_t* data) {
    (void)mode;
    auto& st = _mockImageFormatState();
    st.verifyCalls++;
    st.lastDataWasNonNull = (data != nullptr);
    if (part == nullptr || data == nullptr) {
        return -1;
    }
    st.lastOffset = part->offset;
    st.lastSize = part->size;
    return st.verifyResult;
}
