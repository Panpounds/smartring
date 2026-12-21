/* =====================================================================
 * GUI_X_FreeRTOS.c - emWin <-> FreeRTOS OS / timing interface
 *
 * 替换 emWin 自带的 Sample/GUI_X/GUI_X.c (裸机忙等延时版)。
 * GUI_CM3_L.lib 需要以下 12 个 GUI_X_* 符号, 全部在此实现:
 *   GUI_X_Config(在 GUIConf.c), GUI_X_Init, GUI_X_InitOS,
 *   GUI_X_Lock, GUI_X_Unlock, GUI_X_GetTaskId,
 *   GUI_X_GetTime, GUI_X_Delay, GUI_X_ExecIdle,
 *   GUI_X_Log, GUI_X_Warn, GUI_X_ErrorOut
 *
 * 延时全部基于 FreeRTOS 滴答 (configTICK_RATE_HZ = 1000, 1 tick = 1ms),
 * 不使用任何忙等循环, 与"滴答系统时钟替代 delay"的要求一致。
 * ===================================================================== */
#include "GUI.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

static SemaphoreHandle_t s_guiMutex = NULL;

GUI_TIMER_TIME GUI_X_GetTime(void)
{
    return (GUI_TIMER_TIME)xTaskGetTickCount();
}

void GUI_X_Delay(int ms)
{
    if (ms > 0) vTaskDelay(pdMS_TO_TICKS(ms));
}

void GUI_X_Init(void)
{
}

void GUI_X_ExecIdle(void)
{
    GUI_X_Delay(1);
}

/* ---------- 多任务互斥 (GUI_OS = 1) ---------- */
void GUI_X_InitOS(void)
{
    if (s_guiMutex == NULL) s_guiMutex = xSemaphoreCreateMutex();
}

void GUI_X_Lock(void)
{
    if (s_guiMutex) xSemaphoreTake(s_guiMutex, portMAX_DELAY);
}

void GUI_X_Unlock(void)
{
    if (s_guiMutex) xSemaphoreGive(s_guiMutex);
}

U32 GUI_X_GetTaskId(void)
{
    return (U32)xTaskGetCurrentTaskHandle();
}

/* ---------- 日志 (发布版留空) ---------- */
void GUI_X_Log     (const char *s) { GUI_USE_PARA(s); }
void GUI_X_Warn    (const char *s) { GUI_USE_PARA(s); }
void GUI_X_ErrorOut(const char *s) { GUI_USE_PARA(s); }
