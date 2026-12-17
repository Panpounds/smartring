/* =====================================================================
 * led_task.c - LED experiment module (priority 6, event driven)
 *
 * Interrupt/queue -> key_task / exti_task -> g_semLed -> this task.
 * The 1s semaphore timeout is also the "SysTick replaces delay" demo:
 * the task blocks on the RTOS tick instead of spinning in a delay loop.
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskLed(void *arg)
{
    (void)arg;

    for (;;) {
        if (xSemaphoreTake(g_semLed, pdMS_TO_TICKS(PERIOD_TICK_MS)) == pdTRUE) {
            switch (g_ledAction) {
                case ACT_LED_TOGGLE: LED_Toggle(); break;
                case ACT_LED_ON:     LED_On();     break;
                case ACT_LED_OFF:    LED_Off();    break;
                default: break;
            }
        } else {
            /* timed out on the RTOS tick, no busy delay */
            Log("TICK", "SysTick = %lu ms (vTaskDelay-based, no busy loop)\r\n",
                (unsigned long)BSP_GetTickMs());
        }
    }
}
