#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <unordered_set>

typedef void* SemaphoreHandle_t;
#ifndef pdTRUE
#define pdTRUE 1
#endif
#ifndef pdFALSE
#define pdFALSE 0
#endif
#ifndef portMAX_DELAY
#define portMAX_DELAY 0xFFFFFFFF
#endif

struct StubBinarySemaphore {
    std::mutex mtx;
    std::condition_variable cv;
    bool given = false;
};

inline bool& stub_blocking_binary_semaphores_storage() {
    thread_local bool s_enabled = false;
    return s_enabled;
}

inline void stub_set_blocking_binary_semaphores(bool enabled) {
    stub_blocking_binary_semaphores_storage() = enabled;
}

inline std::mutex& stub_binary_sem_registry_mutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

inline std::unordered_set<StubBinarySemaphore*>& stub_binary_sem_registry() {
    static std::unordered_set<StubBinarySemaphore*> s_reg;
    return s_reg;
}

inline StubBinarySemaphore* stub_lookup_binary_sem(SemaphoreHandle_t xSemaphore) {
    if (xSemaphore == nullptr || xSemaphore == reinterpret_cast<SemaphoreHandle_t>(1)) {
        return nullptr;
    }
    auto* candidate = static_cast<StubBinarySemaphore*>(xSemaphore);
    std::lock_guard<std::mutex> lock(stub_binary_sem_registry_mutex());
    return (stub_binary_sem_registry().count(candidate) > 0) ? candidate : nullptr;
}

inline SemaphoreHandle_t xSemaphoreCreateMutex() { return (SemaphoreHandle_t)1; }

inline SemaphoreHandle_t xSemaphoreCreateBinary() {
    if (!stub_blocking_binary_semaphores_storage()) {
        return reinterpret_cast<SemaphoreHandle_t>(1);
    }
    auto* sem = new StubBinarySemaphore();
    {
        std::lock_guard<std::mutex> lock(stub_binary_sem_registry_mutex());
        stub_binary_sem_registry().insert(sem);
    }
    return static_cast<SemaphoreHandle_t>(sem);
}

inline int xSemaphoreTake(SemaphoreHandle_t xSemaphore, uint32_t xBlockTime) {
    StubBinarySemaphore* sem = stub_lookup_binary_sem(xSemaphore);
    if (sem == nullptr) {
        return pdTRUE;
    }
    std::unique_lock<std::mutex> lock(sem->mtx);
    if (xBlockTime == 0) {
        bool wasGiven = sem->given;
        sem->given = false;
        return wasGiven ? pdTRUE : pdFALSE;
    }
    if (xBlockTime == portMAX_DELAY) {
        sem->cv.wait(lock, [sem] { return sem->given; });
        sem->given = false;
        return pdTRUE;
    }
    const uint64_t waitMs = static_cast<uint64_t>(xBlockTime) * 10u;
    const bool ok = sem->cv.wait_for(
        lock, std::chrono::milliseconds(waitMs), [sem] { return sem->given; });
    if (ok) {
        sem->given = false;
    }
    return ok ? pdTRUE : pdFALSE;
}

inline int xSemaphoreGive(SemaphoreHandle_t xSemaphore) {
    if (xSemaphore == nullptr || xSemaphore == reinterpret_cast<SemaphoreHandle_t>(1)) {
        return pdTRUE;
    }
    auto* candidate = static_cast<StubBinarySemaphore*>(xSemaphore);
    std::lock_guard<std::mutex> regLock(stub_binary_sem_registry_mutex());
    if (stub_binary_sem_registry().count(candidate) == 0) {
        return pdTRUE;
    }
    std::lock_guard<std::mutex> semLock(candidate->mtx);
    candidate->given = true;
    candidate->cv.notify_all();
    return pdTRUE;
}

inline void vSemaphoreDelete(SemaphoreHandle_t xSemaphore) {
    if (xSemaphore == nullptr || xSemaphore == reinterpret_cast<SemaphoreHandle_t>(1)) {
        return;
    }
    auto* candidate = static_cast<StubBinarySemaphore*>(xSemaphore);
    bool removed = false;
    {
        std::lock_guard<std::mutex> regLock(stub_binary_sem_registry_mutex());
        removed = (stub_binary_sem_registry().erase(candidate) > 0);
    }
    if (removed) {
        delete candidate;
    }
}
