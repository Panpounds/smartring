/* =====================================================================
 * led_task.c  -  功能 1：七色闪烁状态（优先级 6，最高）
 *
 * 状态机：STOP / RUN，RUN 下每 RGB_STEP_MS(500ms) 一拍，
 *   灭相位 -> 显示下一色并进入亮相位；亮相位 -> 熄灭。
 *   七色：红 绿 蓝 黄 紫 青 白，循环往复（与裸机版一致）。
 *
 * 关键点：用 RTOS SysTick 的绝对时间 xLastWake 推进节拍，
 *   xQueueReceive() 的超时时间 = 距离下一拍的剩余 tick：
 *     - 事件（K1/串口命令）到达 -> 立即处理，不推进节拍，响应无延迟；
 *     - 队列超时            -> 正好到拍，执行一次状态迁移。
 *   长期运行零累积漂移，且完全没有忙等延时（SysTick 取代 delay）。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskLed(void *arg)
{
    (void)arg;
    uint8_t act;
    uint8_t running = 0;        /* 七色循环开关 */
    uint8_t phase   = 0;       /* 0=灭相位, 1=亮相位 */
    uint8_t color   = 0;
    uint8_t tickCnt = 0;
    TickType_t xLastWake;
    TickType_t xStep = pdMS_TO_TICKS(RGB_STEP_MS);
    TickType_t now, next, wait;

    RGB_Off();
    LED_Off();
    xLastWake = xTaskGetTickCount();

    for (;;) {
        now  = xTaskGetTickCount();
        next = xLastWake + xStep;
        wait = (next > now) ? (next - now) : 0;

        /* 事件优先：不阻塞到下一拍，立即响应；节拍不因此重置 */
        if (xQueueReceive(g_qLed, &act, wait) == pdTRUE) {
            switch (act) {
                case ACT_RGB_TOGGLE:
                    running ^= 1U;
                    if (running) {
                        color = 0; phase = 0;
                        xLastWake = xTaskGetTickCount();   /* 从头开始精准 500ms */
                        Log("RGB", "seven-color cycle START (500ms/step)\r\n");
                    } else {
                        RGB_Off(); LED_Off();
                        Log("RGB", "seven-color cycle STOP\r\n");
                    }
                    break;
                case ACT_RGB_ON:
                    running = 1; color = 0; phase = 0;
                    xLastWake = xTaskGetTickCount();
                    Log("RGB", "seven-color cycle ON\r\n");
                    break;
                case ACT_RGB_OFF:
                    running = 0; RGB_Off(); LED_Off();
                    Log("RGB", "seven-color cycle OFF\r\n");
                    break;
                case ACT_LED_TOGGLE: LED_Toggle(); break;
                case ACT_LED_ON:    LED_On();     break;
                case ACT_LED_OFF:   LED_Off();     break;
                case ACT_ALL_OFF:
                    running = 0; RGB_Off(); LED_Off();
                    Log("RGB", "ALL OFF\r\n");
                    break;
                default: break;
            }
            continue;
        }

        /* 到拍：落后超过一拍时重新对齐，避免连续补拍造成颜色跳变 */
        if ((now - xLastWake) > xStep) xLastWake = now;
        else                           xLastWake += xStep;

        if (!running) continue;

        if (phase == 0) {
            RGB_ShowColor(color);           /* 亮相位：点亮当前色 */
            LED_On();                       /* 板载 LED 同步指示 */
            color = (uint8_t)((color + 1U) % RGB_GetColorCount());
            phase = 1;
        } else {
            RGB_Off();                      /* 灭相位：熄灭 */
            LED_Off();
            phase = 0;
        }

        /* 每 2 拍 = 1s：证明节拍来自 SysTick 而非软件延时循环 */
        if (++tickCnt >= 2U) {
            tickCnt = 0;
            Log("TICK", "SysTick = %lu ms (RTOS tick, no busy loop)\r\n",
                (unsigned long)BSP_GetTickMs());
        }
    }
}
