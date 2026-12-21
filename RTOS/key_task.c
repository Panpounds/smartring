/* =====================================================================
 * key_task.c - K (K1/K2) experiment module (priority 4)
 *
 * 原有逻辑保持不变: 30ms 消抖, K1 单击 -> LED/RGB toggle, K2 -> BEEP。
 * 第三步新增: K1 长按约 1s 切换 LCD 界面, 只触发一次, 且不破坏单击。
 * 触摸按钮也可切页, 两种入口并存, 互不影响。
 *
 * 最小改动方案: EXTI 中断配置/中断服务程序一律不动 (下降沿只产生一次
 * 事件), 长按检测完全在任务上下文用 RTOS 滴答采样 BSP_Key1Pressed(),
 * 松开时若未达长按阈值才执行原来的单击动作。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"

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
                TickType_t t0 = xTaskGetTickCount();
                uint8_t longTripped = 0;

                /* 按住期间: 滴答采样, 不用忙等; 长按只置一次标志 */
                while (BSP_Key1Pressed()) {
                    if (!longTripped &&
                        (xTaskGetTickCount() - t0) >= pdMS_TO_TICKS(K1_LONG_PRESS_MS)) {
                        longTripped = 1;      /* 防止连续重复切换 */
                        LCD_UI_RequestSwitch();   /* 任务通知 -> LCD 任务切页 */
                    }
                    vTaskDelay(pdMS_TO_TICKS(10));
                }

                if (!longTripped) {
                    /* 短按: 完全保留原来的 LED/RGB 控制逻辑 */
                    Log("KEY", "K1 short -> LED toggle\r\n");
                    TriggerLed(ACT_LED_TOGGLE);
                } else {
                    Log("KEY", "K1 long -> LCD page switch\r\n");
                }
            } else if (key == EVT_KEY2) {
                Log("KEY", "K2 pressed -> BEEP on\r\n");
                TriggerBeep();
            }
        }
    }
}
