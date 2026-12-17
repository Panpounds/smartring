/* =====================================================================
 * exti_task.c - INTERRUPT experiment module (priority 5)
 *
 * Deferred interrupt processing: the ISR only pushes an event into a
 * queue (xQueueSendFromISR), all real work runs here in task context.
 *
 *   EXTI0/1 ISR --> g_qExti   --> forward to g_qKey (key_task)
 *   USART1 RX   --> g_qSerial --> echo + command parser
 *   polling scan (10ms tick) --> g_qKey as a complement to EXTI
 *
 * Commands: L = LED on, l = LED off, B = beep, T = read DHT11 now
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskExti(void *arg)
{
    (void)arg;
    uint8_t ev, ch, scanned, lastScan = 0;

    for (;;) {
        /* 10ms RTOS-tick timeout gives this task its sampling period */
        if (xQueueReceive(g_qExti, &ev, pdMS_TO_TICKS(10)) == pdTRUE) {
            xQueueSend(g_qKey, &ev, 0);          /* interrupt -> K module */
        }

        /* Polling scan as a complement to the external interrupt */
        scanned = BSP_KeyScan();
        if (scanned && scanned != lastScan) {
            xQueueSend(g_qKey, &scanned, 0);
        }
        lastScan = scanned;

        /* Serial input interrupt: echo + single-char command parser */
        if (xQueueReceive(g_qSerial, &ch, 0) == pdTRUE) {
            USART1_Putc(ch);
            if (ch == '\r') USART1_Putc('\n');

            switch (ch) {
                case CMD_LED_ON:
                    Log("UART", "cmd LED ON\r\n");
                    TriggerLed(ACT_LED_ON);
                    break;
                case CMD_LED_OFF:
                    Log("UART", "cmd LED OFF\r\n");
                    TriggerLed(ACT_LED_OFF);
                    break;
                case CMD_BEEP:
                    Log("UART", "cmd BEEP\r\n");
                    TriggerBeep();
                    break;
                case CMD_TEMP:
                    Log("UART", "cmd TEMP\r\n");
                    xTaskNotifyGive(g_hTaskDht11);
                    break;
                default:
                    break;
            }
        }
    }
}
