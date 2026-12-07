#pragma once
#include "esp_system.h" // for esp_err_t if needed

#ifndef ESP_OK
#define ESP_OK 0
#endif

#ifndef ESP_ERR_INVALID_ARG
#define ESP_ERR_INVALID_ARG 0x102
#endif

typedef int esp_err_t;

struct MockTaskWdtState {
    bool subscribed = false;
    int addCount = 0;
    int resetCount = 0;
    int deleteCount = 0;
    bool resetWhileUnsubscribed = false;

    void reset() {
        subscribed = false;
        addCount = 0;
        resetCount = 0;
        deleteCount = 0;
        resetWhileUnsubscribed = false;
    }
};

inline MockTaskWdtState& mockTaskWdtState() {
    static MockTaskWdtState state;
    return state;
}

inline esp_err_t esp_task_wdt_add(void* handle) {
    (void)handle;
    auto& st = mockTaskWdtState();
    if (st.subscribed) {
        return ESP_ERR_INVALID_ARG;
    }
    st.subscribed = true;
    ++st.addCount;
    return ESP_OK;
}

inline esp_err_t esp_task_wdt_reset() {
    auto& st = mockTaskWdtState();
    ++st.resetCount;
    if (!st.subscribed) {
        st.resetWhileUnsubscribed = true;
    }
    return ESP_OK;
}

inline esp_err_t esp_task_wdt_delete(void* handle) {
    (void)handle;
    auto& st = mockTaskWdtState();
    ++st.deleteCount;
    st.subscribed = false;
    return ESP_OK;
}
