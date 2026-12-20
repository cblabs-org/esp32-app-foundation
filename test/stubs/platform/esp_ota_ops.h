#pragma once
#include "esp_partition.h"
#include "esp_app_desc.h"
#include "esp_system.h" // for esp_err_t
#include <cstring>

#ifndef ESP_OK
#define ESP_OK 0
#endif

struct MockOtaOpsState {
    int nextUpdatePartitionCalls = 0;
    bool returnNullUpdatePartition = false;
    esp_partition_t updatePartition{"ota_1"};
    int setBootPartitionCalls = 0;
    const esp_partition_t* lastBootPartition = nullptr;
    esp_err_t setBootPartitionResult = ESP_OK;
    esp_err_t getPartitionDescResult = ESP_OK;
    esp_app_desc_t partitionDesc{};
    esp_err_t getRunningPartitionDescResult = ESP_OK;
    esp_app_desc_t runningPartitionDesc{};
};

inline MockOtaOpsState& _mockOtaOpsState() {
    static MockOtaOpsState state;
    return state;
}

inline int esp_ota_mark_app_valid_cancel_rollback() { return ESP_OK; }

inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t *start_from) {
    (void)start_from;
    auto& st = _mockOtaOpsState();
    st.nextUpdatePartitionCalls++;
    if (st.returnNullUpdatePartition) return nullptr;
    return &st.updatePartition;
}

inline int esp_ota_set_boot_partition(const esp_partition_t* partition) {
    auto& st = _mockOtaOpsState();
    st.setBootPartitionCalls++;
    st.lastBootPartition = partition;
    return st.setBootPartitionResult;
}

inline esp_err_t esp_ota_get_partition_description(const esp_partition_t* partition, esp_app_desc_t* app_desc) {
    auto& st = _mockOtaOpsState();
    if (!partition || !app_desc) return -1;
    if (partition == esp_ota_get_running_partition()) {
        if (st.getRunningPartitionDescResult != ESP_OK) return st.getRunningPartitionDescResult;
        std::memcpy(app_desc, &st.runningPartitionDesc, sizeof(esp_app_desc_t));
        return ESP_OK;
    }
    if (st.getPartitionDescResult != ESP_OK) return st.getPartitionDescResult;
    std::memcpy(app_desc, &st.partitionDesc, sizeof(esp_app_desc_t));
    return ESP_OK;
}
