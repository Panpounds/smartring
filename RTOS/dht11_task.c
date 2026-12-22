/* =====================================================================
 * dht11_task.c - DHT11 temperature/humidity module (priority 3)
 *
 * 1000ms period via ulTaskNotifyTake() timeout (RTOS tick, no delay loop).
 * Result updates LCD and prints a fixed [DATA] line on USART1 with
 * temperature / humidity / steps / cadence / activity / MPU status.
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"          /* 把真实温湿度送到 LCD P1 界面(串口输出保留) */
#include "pedometer.h"       /* 组合打印 [DATA] 温湿度 + 步数 + 步频 + 状态 */

void vTaskDht11(void *arg)
{
    (void)arg;
    DHT11_Data_t d;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PERIOD_DHT11_MS));

        int ret = DHT11_Read(&d);
        if (ret == 0) {
            Pedometer_Info_t p;

            LCD_UI_SetTH((int)d.temp_int, (int)d.humi_int);  /* 界面显示真实值 */
            LCD_UI_SetDhtOK(1U);                              /* 状态行 DHT11 OK */
            Log("DHT11", "Humi=%u.%u %%  Temp=%u.%u C\r\n",
                (unsigned)d.humi_int, (unsigned)d.humi_dec,
                (unsigned)d.temp_int, (unsigned)d.temp_dec);

            /* 固定格式汇总行: 温湿度 + 步数 + 步频 + 运动状态 + MPU 状态 */
            Pedometer_Get(&p);
            Log("DATA", "Temp=%u.%u C  Humi=%u.%u %%RH  Steps=%06lu  Cadence=%03uSPM  Activity=%s  MPU=%s\r\n",
                (unsigned)d.temp_int, (unsigned)d.temp_dec,
                (unsigned)d.humi_int, (unsigned)d.humi_dec,
                (unsigned long)p.steps, (unsigned)p.cadence,
                Pedometer_ActivityName(p.activity),
                p.online ? "ONLINE" : "OFFLINE");
        } else if (ret == -1) {
            LCD_UI_SetDhtOK(0U);
            Log("DHT11", "no response (check wiring)\r\n");
        } else {
            LCD_UI_SetDhtOK(0U);
            Log("DHT11", "checksum error\r\n");
        }
    }
}
