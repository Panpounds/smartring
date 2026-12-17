/* =====================================================================
 * beep_task.c  -  功能 2：蜂鸣器 SOS 节奏（优先级 6）
 *
 * 莫尔斯 SOS = "··· ——— ···"，9 个元素，每个元素用 (响, 停) 表示：
 *   S: 短 短 短   O: 长 长 长   S: 短 短 短
 *   短=100ms, 长=300ms, 元素间 100ms, 字母间 300ms, 一轮后停 1s。
 *
 * 时长全部用 BSP_DelayMs() -> vTaskDelay()（RTOS SysTick），
 * 阻塞期间 CPU 让给其它任务，绝不是 for 循环空转延时。
 * 播放过程中非阻塞读 g_qBeep，可随时被 "停止" 命令打断。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"

#define SOS_SEQ_LEN  (9U)

static const uint16_t s_sosSeq[SOS_SEQ_LEN][2] =
{
    {SOS_DIT_MS, SOS_GAP_MS},      {SOS_DIT_MS, SOS_GAP_MS},      {SOS_DIT_MS, SOS_CHAR_GAP_MS},  /* S ··· */
    {SOS_DAH_MS, SOS_GAP_MS},      {SOS_DAH_MS, SOS_GAP_MS},      {SOS_DAH_MS, SOS_CHAR_GAP_MS},  /* O ——— */
    {SOS_DIT_MS, SOS_GAP_MS},      {SOS_DIT_MS, SOS_GAP_MS},      {SOS_DIT_MS, SOS_CYCLE_GAP_MS}  /* S ··· */
};

static volatile uint8_t s_sosLoop = 0;   /* 1 = 播完一遍继续循环 */

/* 播放一遍 SOS；返回 0 表示被 STOP 命令中止 */
static uint8_t PlayOneSOS(void)
{
    uint8_t cmd;
    uint8_t i;

    for (i = 0; i < SOS_SEQ_LEN; i++) {
        /* 每个元素前检查是否有新命令（非阻塞） */
        if (xQueueReceive(g_qBeep, &cmd, 0) == pdTRUE) {
            if (cmd == ACT_BEEP_SOS_STOP) {
                s_sosLoop = 0;
                BEEP_Off();
                Log("SOS", "stopped\r\n");
                return 0;
            }
            if (cmd == ACT_BEEP_SOS_START) s_sosLoop = 1;
        }

        BEEP_On();
        BSP_DelayMs(s_sosSeq[i][0]);
        BEEP_Off();
        BSP_DelayMs(s_sosSeq[i][1]);
    }
    return 1;
}

void vTaskBeep(void *arg)
{
    (void)arg;
    uint8_t act;

    BEEP_Off();

    for (;;) {
        if (xQueueReceive(g_qBeep, &act, portMAX_DELAY) != pdTRUE) continue;

        if (act == ACT_BEEP_SOS_STOP) {
            s_sosLoop = 0;
            BEEP_Off();
            Log("SOS", "stop\r\n");
            continue;
        }
        if (act == ACT_BEEP_SOS_START)      s_sosLoop = 1;
        else if (act == ACT_BEEP_SOS_ONCE)  s_sosLoop = 0;
        else continue;

        Log("SOS", "play ... --- ... (%s)\r\n", s_sosLoop ? "loop" : "once");
        do {
            if (!PlayOneSOS()) break;
        } while (s_sosLoop);

        BEEP_Off();
        if (!s_sosLoop) Log("SOS", "done\r\n");
    }
}
