/* =====================================================================
 * exti_task.c - INTERRUPT experiment module (priority 5)
 *
 * Deferred interrupt processing: the ISR only pushes an event into a
 * queue (xQueueSendFromISR), all real work runs here in task context.
 *
 *   EXTI0/1 ISR --> g_qExti   --> forward to g_qKey (key_task)
 *   USART1 RX   --> g_qSerial --> echo + command parser
 *   无轮询补发: K1 由 EXTI0 单事件源覆盖(轮询补发会造成一次按键两事件,
 *   表现为"摁一下跳两页"), K2 由 led_task 直读 PC13, 不再需要补发。
 *
 * Commands: 1 = LED on, 2 = LED off, 3 = SOS on, 4 = beep off, 0 = all off
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskExti(void *arg)
{
    (void)arg;
    uint8_t ev, ch;

    for (;;) {
        /* 10ms RTOS-tick timeout gives this task its sampling period */
        if (xQueueReceive(g_qExti, &ev, pdMS_TO_TICKS(10)) == pdTRUE) {
            xQueueSend(g_qKey, &ev, 0);          /* interrupt -> K module */
        }

        /* 不再轮询补发按键事件: 同一次 K1 按键若既由 EXTI0 中断又由
           轮询补发各产生一个 EVT_KEY1, key_task 会处理两次并各发一次
           LCD_UI_RequestSwitch(), 正是"摁一下跳两页"的根因。 */

        /* Serial input interrupt: echo + single-char command parser */
        if (xQueueReceive(g_qSerial, &ch, 0) == pdTRUE) {
            USART1_Putc(ch);
            if (ch == '\r') USART1_Putc('\n');

            g_last_cmd = ch;                 /* 记录最近命令, 供状态页显示 */
            switch (ch) {
                case CMD_LED_ON:             /* '1' 七色灯开启并循环 */
                    Log("UART", "cmd 1 LED ON\r\n");
                    TriggerLed(ACT_LED_ON);
                    break;
                case CMD_LED_OFF:            /* '2' 七色灯关闭 */
                    Log("UART", "cmd 2 LED OFF\r\n");
                    TriggerLed(ACT_LED_OFF);
                    break;
                case CMD_SOS_ON:             /* '3' 蜂鸣器播放 SOS */
                    Log("UART", "cmd 3 SOS ON\r\n");
                    g_sos_on = 1U;
                    TriggerBeep();           /* 唤醒蜂鸣器任务 */
                    break;
                case CMD_SOS_OFF:            /* '4' 蜂鸣器关闭 */
                    Log("UART", "cmd 4 SOS OFF\r\n");
                    g_sos_on = 0U;
                    TriggerBeep();           /* 唤醒任务立即停 */
                    break;
                case CMD_ALL_OFF:            /* '0' 全部关闭 */
                    Log("UART", "cmd 0 ALL OFF\r\n");
                    TriggerLed(ACT_LED_OFF);
                    g_sos_on = 0U;
                    TriggerBeep();
                    break;
                default:
                    break;
            }
        }
    }
}
