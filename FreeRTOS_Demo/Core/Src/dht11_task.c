/* =====================================================================
 * dht11_task.c  -  功能 5：采样 + 串口上报（优先级 3，最低）
 *
 * 每 PERIOD_DHT11_MS(2s) 用 ulTaskNotifyTake() 超时唤醒一次，
 * 超时本身就是周期（RTOS SysTick，无延时循环）；串口 'T' 命令用
 * xTaskNotifyGive() 立即唤醒，做一次即时采样。
 *
 * 上报格式与裸机版一致：
 *   [CLASSROOM] TEMP: 25.0 C   HUMI: 15.0 %RH
 * DHT11 单总线时序在 taskENTER_CRITICAL() 内完成，不被任务切换打断。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

void vTaskDht11(void *arg)
{
    (void)arg;
    DHT11_Data_t d;
    int ret;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PERIOD_DHT11_MS));

        ret = DHT11_Read(&d);
        if (ret == 0) {
            Log("CLASSROOM", "TEMP: %u.%u C   HUMI: %u.%u %%RH\r\n",
                (unsigned)d.temp_int, (unsigned)d.temp_dec,
                (unsigned)d.humi_int, (unsigned)d.humi_dec);
        } else if (ret == -1) {
            Log("DHT11", "no response (check wiring)\r\n");
        } else {
            Log("DHT11", "checksum error\r\n");
        }
    }
}
