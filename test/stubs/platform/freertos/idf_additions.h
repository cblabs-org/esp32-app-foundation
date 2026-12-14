#pragma once
#include "task.h"  // for TaskHandle_t

/**
 * @brief Stub: correct paired destructor for xTaskCreateWithCaps().
 *
 * Delegates to vTaskDelete(), which is a no-op for legacy sentinel handles and
 * cleanly stops/joins real StubTaskControl worker threads when enabled.
 */
inline void vTaskDeleteWithCaps(TaskHandle_t xTaskToDelete) {
    vTaskDelete(xTaskToDelete);
}
