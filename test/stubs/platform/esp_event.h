#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "Arduino.h"

#ifndef ESP_EVENT_BASE_T_DEFINED
#define ESP_EVENT_BASE_T_DEFINED
typedef const char* esp_event_base_t;
#endif

typedef void* esp_event_handler_instance_t;
typedef void (*esp_event_handler_t)(void* event_handler_arg,
                                    esp_event_base_t event_base,
                                    int32_t event_id,
                                    void* event_data);

#ifndef ESP_EVENT_ANY_ID
#define ESP_EVENT_ANY_ID (-1)
#endif

struct EspEventStubEntry {
    bool inUse = false;
    esp_event_base_t base = nullptr;
    int32_t id = 0;
    esp_event_handler_t handler = nullptr;
    void* arg = nullptr;
};

struct EspEventStubState {
    static constexpr size_t MAX_HANDLERS = 16;
    EspEventStubEntry entries[MAX_HANDLERS]{};
    int registerCalls = 0;
    int unregisterCalls = 0;

    void reset() {
        for (auto& e : entries) {
            e = EspEventStubEntry{};
        }
        registerCalls = 0;
        unregisterCalls = 0;
    }

    int activeHandlerCount() const {
        int count = 0;
        for (const auto& e : entries) {
            if (e.inUse) ++count;
        }
        return count;
    }
};

inline EspEventStubState& esp_event_stub() {
    static EspEventStubState state;
    return state;
}

inline esp_err_t esp_event_handler_instance_register(esp_event_base_t event_base,
                                                     int32_t event_id,
                                                     esp_event_handler_t event_handler,
                                                     void* event_handler_arg,
                                                     esp_event_handler_instance_t* instance) {
    auto& st = esp_event_stub();
    ++st.registerCalls;
    for (auto& e : st.entries) {
        if (!e.inUse) {
            e.inUse = true;
            e.base = event_base;
            e.id = event_id;
            e.handler = event_handler;
            e.arg = event_handler_arg;
            if (instance) {
                *instance = &e;
            }
            return ESP_OK;
        }
    }
    return ESP_FAIL;
}

inline esp_err_t esp_event_handler_instance_unregister(esp_event_base_t event_base,
                                                       int32_t event_id,
                                                       esp_event_handler_instance_t instance) {
    (void)event_base;
    (void)event_id;
    auto& st = esp_event_stub();
    ++st.unregisterCalls;
    if (!instance) return ESP_OK;
    auto* entry = static_cast<EspEventStubEntry*>(instance);
    if (entry >= &st.entries[0] && entry < &st.entries[EspEventStubState::MAX_HANDLERS]) {
        entry->inUse = false;
        entry->base = nullptr;
        entry->id = 0;
        entry->handler = nullptr;
        entry->arg = nullptr;
    }
    return ESP_OK;
}

inline void esp_event_stub_dispatch(esp_event_base_t event_base,
                                    int32_t event_id,
                                    void* event_data) {
    auto& st = esp_event_stub();
    for (const auto& e : st.entries) {
        if (!e.inUse || !e.handler) continue;
        const bool baseMatches = (e.base == event_base) ||
                                 (e.base != nullptr && event_base != nullptr && std::strcmp(e.base, event_base) == 0);
        if (baseMatches && (e.id == ESP_EVENT_ANY_ID || e.id == event_id)) {
            e.handler(e.arg, event_base, event_id, event_data);
        }
    }
}
