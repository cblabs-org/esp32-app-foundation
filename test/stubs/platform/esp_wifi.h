#pragma once
#include <cstdint>
#include <cstring>
#include "Arduino.h"
#include "esp_event.h"

typedef enum {
    WIFI_IF_STA = 0,
    WIFI_IF_AP  = 1,
} wifi_interface_t;

inline constexpr char kWifiEventBaseName[] = "WIFI_EVENT";
inline constexpr esp_event_base_t WIFI_EVENT = kWifiEventBaseName;

typedef enum {
    WIFI_EVENT_STA_START         = 2,
    WIFI_EVENT_STA_CONNECTED     = 4,
    WIFI_EVENT_STA_DISCONNECTED  = 5,
    WIFI_EVENT_STA_BSS_RSSI_LOW  = 40,
} wifi_event_t;

typedef struct {
    uint8_t ssid[32];
    uint8_t ssid_len;
    uint8_t bssid[6];
    uint8_t channel;
    int authmode;
    uint16_t aid;
} wifi_event_sta_connected_t;

typedef struct {
    int32_t rssi;
} wifi_event_bss_rssi_low_t;

typedef struct {
    int8_t rssi;
    int authmode;
} wifi_scan_threshold_t;

typedef struct {
    uint8_t ssid[32];
    uint8_t password[64];
    uint8_t scan_method;
    bool bssid_set;
    uint8_t bssid[6];
    uint8_t channel;
    uint8_t sort_method;
    wifi_scan_threshold_t threshold;
    uint32_t rm_enabled : 1;
    uint32_t btm_enabled : 1;
    uint32_t mbo_enabled : 1;
    uint32_t ft_enabled : 1;
    uint32_t owe_enabled : 1;
    uint32_t transition_disable : 1;
} wifi_sta_config_t;

typedef union {
    wifi_sta_config_t sta;
} wifi_config_t;

struct EspWifiStubState {
    wifi_config_t config{};
    int restoreCalls = 0;
    int getConfigCalls = 0;
    int setConfigCalls = 0;
    int connectCalls = 0;
    int setRssiThresholdCalls = 0;
    int32_t lastRssiThreshold = 0;
    esp_err_t getConfigResult = ESP_OK;
    esp_err_t setConfigResult = ESP_OK;
    esp_err_t setRssiThresholdResult = ESP_OK;

    void reset() {
        std::memset(&config, 0, sizeof(config));
        restoreCalls = 0;
        getConfigCalls = 0;
        setConfigCalls = 0;
        connectCalls = 0;
        setRssiThresholdCalls = 0;
        lastRssiThreshold = 0;
        getConfigResult = ESP_OK;
        setConfigResult = ESP_OK;
        setRssiThresholdResult = ESP_OK;
    }
};

inline EspWifiStubState& esp_wifi_stub() {
    static EspWifiStubState state;
    return state;
}

inline void esp_wifi_restore() {
    ++esp_wifi_stub().restoreCalls;
}

inline esp_err_t esp_wifi_get_config(wifi_interface_t interface, wifi_config_t* conf) {
    (void)interface;
    auto& st = esp_wifi_stub();
    ++st.getConfigCalls;
    if (st.getConfigResult != ESP_OK) return st.getConfigResult;
    if (!conf) return ESP_FAIL;
    *conf = st.config;
    return ESP_OK;
}

inline esp_err_t esp_wifi_set_config(wifi_interface_t interface, wifi_config_t* conf) {
    (void)interface;
    auto& st = esp_wifi_stub();
    ++st.setConfigCalls;
    if (st.setConfigResult != ESP_OK) return st.setConfigResult;
    if (!conf) return ESP_FAIL;
    st.config = *conf;
    return ESP_OK;
}

inline esp_err_t esp_wifi_connect(void) {
    ++esp_wifi_stub().connectCalls;
    return ESP_OK;
}

inline esp_err_t esp_wifi_set_rssi_threshold(int32_t rssi) {
    auto& st = esp_wifi_stub();
    ++st.setRssiThresholdCalls;
    st.lastRssiThreshold = rssi;
    return st.setRssiThresholdResult;
}
