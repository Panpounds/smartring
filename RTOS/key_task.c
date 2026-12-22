/* =====================================================================
 * key_task.c - K1/K2 机械按键任务 (优先级 4)
 *
 * K1(PA0):
 *   短按松开 -> SOS 蜂鸣器开关 (g_sos_on 取反)
 *   长按 1s  -> 切换 LCD 背光 (与短按互斥: 长按时不触发短按动作)
 * K2(PC13):
 *   按一下 -> 翻页 + 七色灯开关 (两个一起, 不依赖读电平判断长按)
 *
 * 长按检测在任务上下文用 RTOS tick 采样 BSP_Key1Pressed(), 不改 EXTI。
 * 松开时若未达长按阈值才执行短按 SOS 动作 -> 两者不会同时响应。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "bsp_rgb.h"
#include "lcd_ui.h"

void vTaskKey(void *arg)
{
    (void)arg;
    uint8_t key;
    TickType_t lastTick = 0U;

    for (;;)
    {
        if (xQueueReceive(g_qKey, &key, portMAX_DELAY) == pdTRUE)
        {
            TickType_t now = xTaskGetTickCount();
            if ((now - lastTick) < pdMS_TO_TICKS(KEY_DEBOUNCE_MS))
            {
                continue;                    /* 30ms 消抖 */
            }
            lastTick = now;

            if (key == EVT_KEY1)
            {
                TickType_t t0 = xTaskGetTickCount();
                uint8_t longTripped = 0U;

                /* 按住期间按 tick 采样, 长按只触发一次 */
                while (BSP_Key1Pressed())
                {
                    if (!longTripped &&
                        (xTaskGetTickCount() - t0) >= pdMS_TO_TICKS(K1_LONG_PRESS_MS))
                    {
                        longTripped = 1U;                    /* 防止连续重复 */
                        LCD_UI_ToggleBacklight();            /* 切换背光 */
                        g_last_key = KEYACT_K1_BACKLIGHT;
                        Log("KEY", "K1 LONG -> backlight toggle\r\n");
                    }
                    vTaskDelay(pdMS_TO_TICKS(10U));
                }

                if (!longTripped)
                {
                    /* 短按松开: SOS 开关, 与长按互斥 */
                    g_sos_on = (uint8_t)(g_sos_on ? 0U : 1U);
                    g_last_key = KEYACT_K1_SOS;
                    TriggerBeep();                           /* 唤醒蜂鸣器任务 */
                    Log("KEY", "K1 short -> SOS %s\r\n",
                        g_sos_on ? "ON" : "OFF");
                }
            }
            else if (key == EVT_KEY2)
            {
                /* K2 按一下: 翻页 + 七色灯开关 一起做, 不依赖读电平判断长按。
                   这样无论按键是哪种极性、按多久, 两个功能都立刻响应,
                   不会出现"能翻页但灯不亮"的情况。 */
                g_page_sw_req = 1U;                 /* 翻页, 由 lcd_task 消费 */
                TriggerLed(ACT_LED_TOGGLE);         /* 七色灯开/关 */
                g_last_key = KEYACT_K2_LED;
                Log("KEY", "K2 -> page + 7-color toggle\r\n");
            }
        }
    }
}
