#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "esp_system.h"

typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
#ifndef ESP_FAIL
#define ESP_FAIL -1
#endif

#define ESP_PARTITION_TYPE_DATA 0x01
#define ESP_PARTITION_SUBTYPE_DATA_SPIFFS 0x82

typedef struct {
    const char* label;
    uint32_t address = 0;
    uint32_t size = 0;
} esp_partition_t;

typedef struct {
    uint32_t offset;
    uint32_t size;
} esp_partition_pos_t;

struct MockPartitionState {
    bool returnNullRunningPartition = false;
    esp_err_t getSha256Result = ESP_OK;
    uint8_t runningSha256[32] = {};
    uint8_t updateSha256[32] = {};
    esp_err_t readResult = ESP_OK;
    uint8_t firstByte = 0xE9;
    esp_err_t eraseResult = ESP_OK;
    int eraseCalls = 0;
    uint32_t lastEraseOffset = 0;
    uint32_t lastEraseSize = 0;
    const esp_partition_t* lastErasedPartition = nullptr;
};

inline MockPartitionState& _mockPartitionState() {
    static MockPartitionState state;
    return state;
}

inline const esp_partition_t* esp_ota_get_running_partition() {
    if (_mockPartitionState().returnNullRunningPartition) {
        return nullptr;
    }
    static esp_partition_t part = {"native"};
    return &part;
}

inline const esp_partition_t* esp_partition_find_first(uint8_t type, uint8_t subtype, const char* label) {
    (void)type;
    (void)subtype;
    (void)label;
    static esp_partition_t part = {"config"};
    return &part;
}

inline esp_err_t esp_partition_get_sha256(const esp_partition_t* partition, uint8_t* sha_256) {
    auto& st = _mockPartitionState();
    if (!partition || !sha_256) return -1;
    if (st.getSha256Result != ESP_OK) return st.getSha256Result;
    const uint8_t* src = (partition == esp_ota_get_running_partition())
        ? st.runningSha256
        : st.updateSha256;
    std::memcpy(sha_256, src, 32);
    return ESP_OK;
}

inline esp_err_t esp_partition_read(const esp_partition_t* partition, size_t src_offset, void* dst, size_t size) {
    auto& st = _mockPartitionState();
    if (!partition || !dst) return -1;
    if (st.readResult != ESP_OK) return st.readResult;
    if (size > 0) {
        auto* bytes = static_cast<uint8_t*>(dst);
        std::memset(bytes, 0, size);
        if (src_offset == 0) {
            bytes[0] = st.firstByte;
        }
    }
    return ESP_OK;
}

inline esp_err_t esp_partition_erase_range(const esp_partition_t* partition, size_t offset, size_t size) {
    auto& st = _mockPartitionState();
    if (!partition) return -1;
    st.eraseCalls++;
    st.lastErasedPartition = partition;
    st.lastEraseOffset = static_cast<uint32_t>(offset);
    st.lastEraseSize = static_cast<uint32_t>(size);
    return st.eraseResult;
}
