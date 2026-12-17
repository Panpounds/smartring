/* =====================================================================
 * key_task.c  -  功能 3：K1/K2 按键（外部中断 + 消抖，优先级 5）
 *
 * 中断延迟处理（ISR 只入队，不做业务）：
 *   EXTI0/EXTI1 ISR --xQueueSendFromISR--> g_qKey --> 本任务
 *   本任务做 30ms 非阻塞消抖（基于 xTaskGetTickCount，不用延时循环），
 *   再向高优先级的 LED / BEEP 任务分发动作码。
 *
 * 分工：K1 = 七色闪烁 开/关切换；K2 = 播放一遍 SOS。
 * 两个按键各自独立计时消抖，快速交替按不会互相吃掉。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskKey(void *arg)
{
    (void)arg;
    uint8_t key;
    uint8_t idx;
    TickType_t now;
    TickType_t lastTick[2] = {0, 0};   /* [0]=K1, [1]=K2 */

    for (;;) {
        if (xQueueReceive(g_qKey, &key, portMAX_DELAY) == pdTRUE) {
            idx = (key == EVT_KEY2) ? 1U : 0U;
            now = xTaskGetTickCount();
            if ((now - lastTick[idx]) < pdMS_TO_TICKS(KEY_DEBOUNCE_MS)) {
                continue;                    /* 30ms 消抖窗口内忽略 */
            }
            lastTick[idx] = now;

            if (key == EVT_KEY1) {
                Log("KEY", "K1 -> seven-color cycle toggle\r\n");
                TriggerLed(ACT_RGB_TOGGLE);
            } else if (key == EVT_KEY2) {
                Log("KEY", "K2 -> SOS once\r\n");
                TriggerBeep(ACT_BEEP_SOS_ONCE);
            }
        }
    }
}
