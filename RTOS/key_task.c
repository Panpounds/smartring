/* =====================================================================
 * key_task.c - K (K1/K2) experiment module (priority 4)
 *
 * All key events (EXTI interrupt or polling scan) arrive through g_qKey.
 * This task does the 30ms debounce on the RTOS tick, identifies the key
 * and wakes the higher-priority LED / BEEP tasks (fixed priority preempt).
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskKey(void *arg)
{
    (void)arg;
    uint8_t key;
    TickType_t lastTick = 0;

    for (;;) {
        if (xQueueReceive(g_qKey, &key, portMAX_DELAY) == pdTRUE) {
            TickType_t now = xTaskGetTickCount();
            if ((now - lastTick) < pdMS_TO_TICKS(KEY_DEBOUNCE_MS)) {
                continue;                    /* 30ms debounce */
            }
            lastTick = now;

            if (key == EVT_KEY1) {
                Log("KEY", "K1 pressed -> LED toggle\r\n");
                TriggerLed(ACT_LED_TOGGLE);
            } else if (key == EVT_KEY2) {
                Log("KEY", "K2 pressed -> BEEP on\r\n");
                TriggerBeep();
            }
        }
    }
}
