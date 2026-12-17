/* =====================================================================
 * uart_task.c  -  功能 4：串口回显 + 命令解析（优先级 4）
 *
 * USART1 RX ISR --xQueueSendFromISR--> g_qSerial --> 本任务：
 *   原样回显（发什么回什么），再按单字符命令分发给其它任务。
 *
 * 命令集（沿用裸机版并保留旧框架兼容）：
 *   '1'/'7' 七色闪烁开   '2' 七色闪烁关   '0' 全部关闭
 *   '3' SOS 循环开       '4' SOS 停        'S'/'B' 播放一遍 SOS
 *   'L' 板载 LED 亮      'l' 板载 LED 灭
 *   'T' 立即触发一次采样上报（任务通知）
 *   其它字符只回显，不动作。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskUart(void *arg)
{
    (void)arg;
    uint8_t ch;

    for (;;) {
        if (xQueueReceive(g_qSerial, &ch, portMAX_DELAY) == pdTRUE) {
            USART1_Putc(ch);                     /* 回显 */
            if (ch == '\r') USART1_Putc('\n');

            switch (ch) {
                case CMD_RGB_ON:
                case CMD_RGB_CYCLE:
                    Log("UART", "cmd seven-color ON\r\n");
                    TriggerLed(ACT_RGB_ON);
                    break;
                case CMD_RGB_OFF:
                    Log("UART", "cmd seven-color OFF\r\n");
                    TriggerLed(ACT_RGB_OFF);
                    break;
                case CMD_SOS_START:
                    Log("UART", "cmd SOS loop ON\r\n");
                    TriggerBeep(ACT_BEEP_SOS_START);
                    break;
                case CMD_SOS_STOP:
                    Log("UART", "cmd SOS OFF\r\n");
                    TriggerBeep(ACT_BEEP_SOS_STOP);
                    break;
                case CMD_SOS_ONCE:
                case CMD_BEEP:
                    Log("UART", "cmd SOS once\r\n");
                    TriggerBeep(ACT_BEEP_SOS_ONCE);
                    break;
                case CMD_ALL_OFF:
                    Log("UART", "cmd ALL OFF\r\n");
                    TriggerLed(ACT_ALL_OFF);
                    TriggerBeep(ACT_BEEP_SOS_STOP);
                    break;
                case CMD_LED_ON:
                    Log("UART", "cmd board LED ON\r\n");
                    TriggerLed(ACT_LED_ON);
                    break;
                case CMD_LED_OFF:
                    Log("UART", "cmd board LED OFF\r\n");
                    TriggerLed(ACT_LED_OFF);
                    break;
                case CMD_TEMP:
                    Log("UART", "cmd sample now\r\n");
                    xTaskNotifyGive(g_hTaskDht11);
                    break;
                default:
                    break;              /* 非命令字符：ISR 已回显，不动作 */
            }
        }
    }
}
