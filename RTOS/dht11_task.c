/* =====================================================================
 * dht11_task.c - DHT11 temperature/humidity module (priority 3)
 *
 * 2s period via ulTaskNotifyTake() timeout (RTOS tick, no delay loop),
 * or an immediate read triggered by the UART 'T' command (task notify).
 * Result is printed on USART1 (serial display of temperature/humidity).
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"          /* 把真实温湿度送到 LCD P1 界面(串口输出保留) */

void vTaskDht11(void *arg)
{
    (void)arg;
    DHT11_Data_t d;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PERIOD_DHT11_MS));

        int ret = DHT11_Read(&d);
        if (ret == 0) {
            LCD_UI_SetTH((int)d.temp_int, (int)d.humi_int);  /* 界面显示真实值 */
            LCD_UI_SetDhtOK(1U);                              /* 状态行 DHT11 OK */
            Log("DHT11", "Humi=%u.%u %%  Temp=%u.%u C\r\n",
                (unsigned)d.humi_int, (unsigned)d.humi_dec,
                (unsigned)d.temp_int, (unsigned)d.temp_dec);
        } else if (ret == -1) {
            LCD_UI_SetDhtOK(0U);
            Log("DHT11", "no response (check wiring)\r\n");
        } else {
            LCD_UI_SetDhtOK(0U);
            Log("DHT11", "checksum error\r\n");
        }
    }
}
