/* =====================================================================
 * beep_task.c - BEEP experiment module (priority 6, event driven)
 *
 * Woken by g_semBeep from key_task / exti_task; the ON duration uses
 * BSP_DelayMs() -> vTaskDelay() (SysTick), never a busy delay loop.
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskBeep(void *arg)
{
    (void)arg;

    for (;;) {
        if (xSemaphoreTake(g_semBeep, portMAX_DELAY) == pdTRUE) {
            BEEP_On();
            BSP_DelayMs(BEEP_ON_MS);
            BEEP_Off();
        }
    }
}
