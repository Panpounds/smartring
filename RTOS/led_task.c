/* =====================================================================
 * led_task.c - 七色灯实验模块 (priority 6)
 *
 * 开关: K2 已统一交给 key_task 处理(短按翻页 / 长按 1s 切七色灯),
 *       本任务只响应 TriggerLed() 送来的动作, 不再直读 PC13, 避免一按触发两次。
 * 换色: 用 RTOS 滴答计时, 每 500ms 调 RGB_Tick() 自动换一色(开着才换)。
 * 串口: 1/2 命令仍通过 g_semLed 开/关七色循环。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "bsp_rgb.h"

#define LED_POLL_MS   (20U)   /* K2 电平轮询周期 */

void vTaskLed(void *arg)
{
    (void)arg;
    TickType_t lastColor = xTaskGetTickCount();

    for (;;) {
        /* 串口 1/2 命令 或 K2 长按, 都通过 g_semLed 送来动作;
           等一个很短的超时, 同时充当 20ms 轮询节拍 */
        if (xSemaphoreTake(g_semLed, pdMS_TO_TICKS(LED_POLL_MS)) == pdTRUE) {
            switch (g_ledAction) {
                case ACT_LED_TOGGLE: RGB_Toggle();  break;
                case ACT_LED_ON:     RGB_SetOn(1U); break;
                case ACT_LED_OFF:    RGB_SetOn(0U); break;
                default: break;
            }
        }

        /* K2 的短按/长按判断已移到 key_task.c, 这里只读结果不再碰 PC13,
           否则一次按键会被两个任务各处理一次。 */

        /* 每 500ms 换一色; 关灯状态打印原来的滴答演示 */
        if (xTaskGetTickCount() - lastColor >= pdMS_TO_TICKS(PERIOD_RGB_MS)) {
            lastColor = xTaskGetTickCount();
            if (!RGB_Tick()) {
                Log("TICK", "SysTick = %lu ms (vTaskDelay-based, no busy loop)\r\n",
                    (unsigned long)BSP_GetTickMs());
            }
        }
    }
}
