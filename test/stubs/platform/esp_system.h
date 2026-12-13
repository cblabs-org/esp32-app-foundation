#pragma once
#include <cstdint>

#ifndef RTC_NOINIT_ATTR
#define RTC_NOINIT_ATTR
#endif

typedef enum {
    ESP_RST_UNKNOWN = 0,
    ESP_RST_POWERON = 1,
    ESP_RST_EXT = 2,
    ESP_RST_SW = 3,
    ESP_RST_PANIC = 4,
    ESP_RST_INT_WDT = 5,
    ESP_RST_TASK_WDT = 6,
    ESP_RST_WDT = 7,
    ESP_RST_BROWNOUT = 9
} esp_reset_reason_t;

inline esp_reset_reason_t& stub_reset_reason_storage() {
    static esp_reset_reason_t s_reason = ESP_RST_POWERON;
    return s_reason;
}

inline esp_reset_reason_t esp_reset_reason() {
    return stub_reset_reason_storage();
}

inline void stub_set_reset_reason(esp_reset_reason_t r) {
    stub_reset_reason_storage() = r;
}

inline int& stub_esp_restart_count_storage() {
    static int s_restartCount = 0;
    return s_restartCount;
}

inline int stub_esp_restart_count() {
    return stub_esp_restart_count_storage();
}

inline void stub_reset_esp_restart_count() {
    stub_esp_restart_count_storage() = 0;
}

inline void esp_restart() {
    ++stub_esp_restart_count_storage();
}

class ESPClass {
public:
    const char* getChipModel() { return "ESP32-S3-STUB"; }
    uint32_t getCpuFreqMHz() { return 240; }
    const char* getSdkVersion() { return "v1.0.0-stub"; }
    uint32_t getFlashChipSize() { return 4194304; }
    void restart() {}

    int getFreeSketchSpace() { return 1000000; }

};
inline ESPClass ESP;
