#pragma once
#include <cstdbool>
#include <cstddef>
#include <cstdint>
#include "Arduino.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*neighbor_rep_request_cb)(void *ctx, const uint8_t *report, size_t report_len);

#ifdef __cplusplus
}
#endif

struct EspRrmStubState {
    bool rrmSupported = false;
    int neighborReportReqCalls = 0;
    int neighborReportReqResult = 0;

    void reset() {
        rrmSupported = false;
        neighborReportReqCalls = 0;
        neighborReportReqResult = 0;
    }
};

inline EspRrmStubState& esp_rrm_stub() {
    static EspRrmStubState state;
    return state;
}

inline bool esp_rrm_is_rrm_supported_connection(void) {
    return esp_rrm_stub().rrmSupported;
}

inline int esp_rrm_send_neighbor_report_request(void) {
    auto& st = esp_rrm_stub();
    ++st.neighborReportReqCalls;
    return st.neighborReportReqResult;
}
