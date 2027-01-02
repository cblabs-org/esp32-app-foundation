#pragma once
#include <cstdbool>
#include <cstdint>

enum btm_query_reason {
    REASON_UNSPECIFIED = 0,
    REASON_FRAME_LOSS = 1,
    REASON_DELAY = 2,
    REASON_BANDWIDTH = 3,
    REASON_LOAD_BALANCE = 4,
    REASON_RSSI = 5,
    REASON_RETRANSMISSIONS = 6,
    REASON_INTERFERENCE = 7,
    REASON_GRAY_ZONE = 8,
    REASON_PREMIUM_AP = 9,
};

struct EspWnmStubState {
    bool btmSupported = false;
    int btmQueryCalls = 0;
    enum btm_query_reason lastQueryReason = REASON_UNSPECIFIED;
    const char* lastBtmCandidates = nullptr;
    int lastCandList = 0;
    int btmQueryResult = 0;

    void reset() {
        btmSupported = false;
        btmQueryCalls = 0;
        lastQueryReason = REASON_UNSPECIFIED;
        lastBtmCandidates = nullptr;
        lastCandList = 0;
        btmQueryResult = 0;
    }
};

inline EspWnmStubState& esp_wnm_stub() {
    static EspWnmStubState state;
    return state;
}

inline bool esp_wnm_is_btm_supported_connection(void) {
    return esp_wnm_stub().btmSupported;
}

inline int esp_wnm_send_bss_transition_mgmt_query(enum btm_query_reason query_reason,
                                                  const char *btm_candidates,
                                                  int cand_list) {
    auto& st = esp_wnm_stub();
    ++st.btmQueryCalls;
    st.lastQueryReason = query_reason;
    st.lastBtmCandidates = btm_candidates;
    st.lastCandList = cand_list;
    return st.btmQueryResult;
}
