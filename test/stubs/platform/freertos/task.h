#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <unordered_set>

typedef void* TaskHandle_t;
#define pdPASS  1
#define pdTRUE  1
#define pdFALSE 0
typedef uint32_t configSTACK_DEPTH_TYPE;

/** Passed to ulTaskNotifyTake/xTaskNotifyWait to block indefinitely. */
#define portMAX_DELAY 0xFFFFFFFFUL

#ifndef tskIDLE_PRIORITY
#define tskIDLE_PRIORITY ((unsigned int)0U)
#endif
#ifndef tskNO_AFFINITY
#define tskNO_AFFINITY ((int)0x7FFFFFFF)
#endif

typedef void (*TaskFunction_t)(void*);

struct StubTaskYieldException {};

struct StubTaskControl {
    std::mutex mtx;
    std::condition_variable cv;
    uint32_t notifyCount = 0;
    bool stopRequested = false;
    std::thread workerThread;
};

inline bool& stub_real_worker_tasks_storage() {
    thread_local bool s_enabled = false;
    return s_enabled;
}

inline void stub_set_real_worker_tasks(bool enabled) {
    stub_real_worker_tasks_storage() = enabled;
}

inline TaskHandle_t& stub_current_task_handle_storage() {
    thread_local TaskHandle_t s_currentHandle = nullptr;
    return s_currentHandle;
}

inline void stub_set_current_task_handle(TaskHandle_t handle) {
    stub_current_task_handle_storage() = handle;
}

inline TaskHandle_t xTaskGetCurrentTaskHandle() {
    return stub_current_task_handle_storage();
}

inline std::mutex& stub_task_registry_mutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

inline std::unordered_set<StubTaskControl*>& stub_task_registry() {
    static std::unordered_set<StubTaskControl*> s_reg;
    return s_reg;
}

inline StubTaskControl* stub_lookup_task(TaskHandle_t handle) {
    if (handle == nullptr || handle == reinterpret_cast<TaskHandle_t>(1)) {
        return nullptr;
    }
    auto* candidate = static_cast<StubTaskControl*>(handle);
    std::lock_guard<std::mutex> lock(stub_task_registry_mutex());
    return (stub_task_registry().count(candidate) > 0) ? candidate : nullptr;
}

inline int xTaskCreateWithCaps(TaskFunction_t pxTaskCode, const char* const pcName,
                               const configSTACK_DEPTH_TYPE usStackDepth, void* const pvParameters,
                               uint32_t uxPriority, TaskHandle_t* const pxCreatedTask,
                               uint32_t uxMemoryCaps) {
    (void)pcName;
    (void)usStackDepth;
    (void)uxPriority;
    (void)uxMemoryCaps;
    if (stub_real_worker_tasks_storage()) {
        auto* ctrl = new StubTaskControl();
        {
            std::lock_guard<std::mutex> lock(stub_task_registry_mutex());
            stub_task_registry().insert(ctrl);
        }
        if (pxCreatedTask) {
            *pxCreatedTask = static_cast<TaskHandle_t>(ctrl);
        }
        ctrl->workerThread = std::thread([pxTaskCode, pvParameters, ctrl]() {
            stub_set_current_task_handle(static_cast<TaskHandle_t>(ctrl));
            try {
                pxTaskCode(pvParameters);
            } catch (const StubTaskYieldException&) {
                // Task stopped via vTaskDelete / vTaskDeleteWithCaps — exit cleanly
            }
            stub_set_current_task_handle(nullptr);
        });
        return pdPASS;
    }

    if (pxCreatedTask) {
        // Give the caller a non-null sentinel handle so _taskHandle != nullptr
        // after begin() returns, allowing performUpdate() to pass the guard check.
        *pxCreatedTask = reinterpret_cast<TaskHandle_t>(1);
    }
    try {
        pxTaskCode(pvParameters);
    } catch (const StubTaskYieldException&) {
        // Task blocked (ulTaskNotifyTake / vTaskDelay) — exit cleanly
    }
    return pdPASS;
}

inline int xTaskCreate(TaskFunction_t pxTaskCode, const char* const pcName,
                       const configSTACK_DEPTH_TYPE usStackDepth, void* const pvParameters,
                       uint32_t uxPriority, TaskHandle_t* const pxCreatedTask) {
    return xTaskCreateWithCaps(pxTaskCode, pcName, usStackDepth, pvParameters, uxPriority, pxCreatedTask, 0);
}

inline void vTaskDelete(TaskHandle_t xTaskToDelete) {
    if (xTaskToDelete == nullptr || xTaskToDelete == reinterpret_cast<TaskHandle_t>(1)) {
        return;
    }
    auto* ctrl = static_cast<StubTaskControl*>(xTaskToDelete);
    bool removed = false;
    {
        std::lock_guard<std::mutex> regLock(stub_task_registry_mutex());
        removed = (stub_task_registry().erase(ctrl) > 0);
        if (removed) {
            std::lock_guard<std::mutex> taskLock(ctrl->mtx);
            ctrl->stopRequested = true;
            ctrl->cv.notify_all();
        }
    }
    if (!removed) {
        return;
    }
    if (ctrl->workerThread.joinable() &&
        ctrl->workerThread.get_id() != std::this_thread::get_id()) {
        ctrl->workerThread.join();
    }
    delete ctrl;
}

inline void vTaskDelay(uint32_t xTicksToDelay) { (void)xTicksToDelay; throw StubTaskYieldException(); }

/**
 * @brief Stub: blocks the persistent worker task loop on real StubTaskControl
 *        threads, or throws StubTaskYieldException in synchronous legacy stubs.
 */
inline uint32_t ulTaskNotifyTake(int xClearCountOnExit, uint32_t xTicksToWait) {
    StubTaskControl* ctrl = stub_lookup_task(xTaskGetCurrentTaskHandle());
    if (ctrl == nullptr) {
        throw StubTaskYieldException();
        return 0;
    }
    std::unique_lock<std::mutex> lock(ctrl->mtx);
    auto ready = [ctrl] { return ctrl->notifyCount > 0 || ctrl->stopRequested; };
    if (xTicksToWait == portMAX_DELAY) {
        ctrl->cv.wait(lock, ready);
    } else if (xTicksToWait > 0) {
        const uint64_t waitMs = static_cast<uint64_t>(xTicksToWait) * 10u;
        ctrl->cv.wait_for(lock, std::chrono::milliseconds(waitMs), ready);
    }
    if (ctrl->stopRequested) {
        throw StubTaskYieldException();
    }
    const uint32_t count = ctrl->notifyCount;
    if (count > 0) {
        if (xClearCountOnExit) {
            ctrl->notifyCount = 0;
        } else {
            --ctrl->notifyCount;
        }
    }
    return count;
}

/**
 * @brief Stub: wakes a real StubTaskControl thread if registered, or acts as a
 *        no-op for legacy sentinel task handles.
 */
inline void xTaskNotifyGive(TaskHandle_t xTaskToNotify) {
    if (xTaskToNotify == nullptr || xTaskToNotify == reinterpret_cast<TaskHandle_t>(1)) {
        return;
    }
    auto* candidate = static_cast<StubTaskControl*>(xTaskToNotify);
    std::lock_guard<std::mutex> regLock(stub_task_registry_mutex());
    if (stub_task_registry().count(candidate) == 0) {
        return;
    }
    std::lock_guard<std::mutex> taskLock(candidate->mtx);
    ++candidate->notifyCount;
    candidate->cv.notify_all();
}

typedef uint32_t StackType_t;
// Unsigned counterpart of BaseType_t — needed by callers that store counts
// (e.g. stack high water marks) which are never negative on real FreeRTOS.
typedef unsigned int UBaseType_t;
inline TaskHandle_t xTaskGetHandle(const char* pcNameToQuery) { (void)pcNameToQuery; return nullptr; }
inline uint32_t uxTaskGetStackHighWaterMark(TaskHandle_t xTask) { (void)xTask; return 1000; }

// Tick counter type. Native tests do not exercise real timing, so a plain
// uint32_t (matching FreeRTOS.h's pdMS_TO_TICKS 10ms-per-tick convention) is
// enough — callers only need a monotonically-nondecreasing value to diff.
typedef uint32_t TickType_t;

/**
 * @brief Stub: returns a fixed tick count. Native tests do not exercise real
 * timing, so callers that gate periodic work on elapsed ticks (e.g.
 * DataManager's stack-watermark telemetry) simply see no elapsed time.
 */
inline TickType_t xTaskGetTickCount() { return 0; }
