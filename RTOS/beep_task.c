/* =====================================================================
 * beep_task.c - 蜂鸣器任务 (优先级 6, 事件驱动)
 *
 * SOS 状态机: 三短 (· · ·) + 三长 (- - -) + 三短 (· · ·), 循环播放。
 *   点 = 响 120ms, 划 = 响 360ms, 符号间隔 = 120ms, 组间隔 = 600ms。
 * 开关由全局 g_sos_on 控制:
 *   '3' 或 K1 短按 -> g_sos_on=1 开始; '4'/'0' 或再按 -> 0 立即停。
 * 用 vTaskDelay 让出 CPU, 不忙等; 每一步都检查 g_sos_on, 关闭后立刻静音。
 * 蜂鸣器是有源 PA8, 高电平响, 直接 BEEP_On/Off。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

#define SOS_DOT_MS     (120U)
#define SOS_DASH_MS    (360U)
#define SOS_GAP_MS     (120U)   /* 符号间间隔 */
#define SOS_LOOP_MS    (600U)   /* 一轮结束后间隔 */

/* 响一段后停一段, 期间若被关闭则返回 0 */
static uint8_t sos_tone(uint32_t on_ms, uint32_t gap_ms)
{
    if (g_sos_on == 0U) { return 0U; }
    BEEP_On();
    vTaskDelay(pdMS_TO_TICKS(on_ms));
    BEEP_Off();
    if (g_sos_on == 0U) { return 0U; }
    vTaskDelay(pdMS_TO_TICKS(gap_ms));
    return 1U;
}

void vTaskBeep(void *arg)
{
    (void)arg;

    for (;;)
    {
        /* 等待被唤醒: 串口命令或按键置 g_sos_on 后会 TriggerBeep() */
        xSemaphoreTake(g_semBeep, portMAX_DELAY);

        /* 若不是 SOS 打开状态, 确保静音后继续等 */
        if (g_sos_on == 0U)
        {
            BEEP_Off();
            continue;
        }

        /* SOS: ··· --- ··· 循环, 每步都可被关闭打断 */
        while (g_sos_on != 0U)
        {
            uint8_t i;

            for (i = 0U; i < 3U && g_sos_on != 0U; i++)   /* 三短 */
            {
                if (sos_tone(SOS_DOT_MS, SOS_GAP_MS) == 0U) { break; }
            }
            if (g_sos_on == 0U) { break; }

            for (i = 0U; i < 3U && g_sos_on != 0U; i++)   /* 三长 */
            {
                if (sos_tone(SOS_DASH_MS, SOS_GAP_MS) == 0U) { break; }
            }
            if (g_sos_on == 0U) { break; }

            for (i = 0U; i < 3U && g_sos_on != 0U; i++)   /* 三短 */
            {
                if (sos_tone(SOS_DOT_MS, SOS_GAP_MS) == 0U) { break; }
            }
            if (g_sos_on == 0U) { break; }

            /* 一轮结束, 停一段时间再来 */
            vTaskDelay(pdMS_TO_TICKS(SOS_LOOP_MS));
        }

        BEEP_Off();   /* 退出循环必然是关闭, 确保静音 */
    }
}
