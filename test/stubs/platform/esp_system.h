#pragma once
#include <cstdint>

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
