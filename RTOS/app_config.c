/* =====================================================================
 * app_config.c - global RTOS objects + AppTaskCreate MAIN TASK
 *
 * Standard RTOS entry form (same as the reference project):
 *   main() creates ONE main task -> inside a critical section it creates
 *   the 5 subtasks (LED, BEEP, EXT, KEY, DHT11) plus the LCD display
 *   task and the MPU6050 step task -> vTaskDelete(NULL).
 *   From then on the FreeRTOS scheduler owns and manages all 7 modules.
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include <stdio.h>
#include <stdarg.h>

/* ---------------- 全局显示状态 (各任务写, LCD 任务读) ---------------- */
volatile LCD_UI_State_t g_ui;      /* UI 显示用的状态汇总 */
volatile uint8_t g_last_key = 0U;  /* 最近按键动作码 KEYACT_xxx */
volatile uint8_t g_last_cmd = 0U;  /* 最近串口命令字符 */
volatile uint8_t g_sos_on   = 0U;  /* SOS 蜂鸣器开关: 0=IDLE 1=PLAYING */
volatile uint8_t g_page_sw_req = 0U; /* K2 短按翻页请求: key_task 置1, lcd_task 消费 */

/* ---------------- Global IPC objects ---------------- */
QueueHandle_t     g_qExti    = NULL;
QueueHandle_t     g_qSerial  = NULL;
QueueHandle_t     g_qKey     = NULL;
SemaphoreHandle_t g_semLed   = NULL;
SemaphoreHandle_t g_semBeep  = NULL;
SemaphoreHandle_t g_mtxPrint = NULL;

/* ---------------- Task handles ---------------- */
TaskHandle_t g_hTaskCreate  = NULL;
TaskHandle_t g_hTaskLed     = NULL;
TaskHandle_t g_hTaskBeep    = NULL;
TaskHandle_t g_hTaskExti    = NULL;
TaskHandle_t g_hTaskKey     = NULL;
TaskHandle_t g_hTaskDht11   = NULL;
TaskHandle_t g_hTaskLcd     = NULL;
TaskHandle_t g_hTaskMpu6050 = NULL;

volatile uint8_t g_ledAction = 0;

/* =====================================================================
 * AppTaskCreate - MAIN TASK: create IPC objects + 7 fixed-priority tasks
 * ===================================================================== */
void AppTaskCreate(void *arg)
{
    (void)arg;
    BaseType_t xLcdOk, xMpuOk;

    taskENTER_CRITICAL();

    g_qExti    = xQueueCreate(Q_EXTI_LEN,   sizeof(uint8_t));
    g_qSerial  = xQueueCreate(Q_SERIAL_LEN, sizeof(uint8_t));
    g_qKey     = xQueueCreate(Q_KEY_LEN,    sizeof(uint8_t));
    g_semLed   = xSemaphoreCreateBinary();
    g_semBeep  = xSemaphoreCreateBinary();
    g_mtxPrint = xSemaphoreCreateMutex();

    configASSERT(g_qExti);
    configASSERT(g_qSerial);
    configASSERT(g_qKey);
    configASSERT(g_semLed);
    configASSERT(g_semBeep);
    configASSERT(g_mtxPrint);

    /* The 5 original experiment modules + LCD display + MPU6050 step task */
    xTaskCreate(vTaskLed,   "LED",   STK_TASK_LED,   NULL, PRIO_TASK_LED,   &g_hTaskLed);
    xTaskCreate(vTaskBeep,  "BEEP",  STK_TASK_BEEP,  NULL, PRIO_TASK_BEEP,  &g_hTaskBeep);
    xTaskCreate(vTaskExti,  "EXTI",  STK_TASK_EXTI,  NULL, PRIO_TASK_EXTI,  &g_hTaskExti);
    xTaskCreate(vTaskKey,   "KEY",   STK_TASK_KEY,   NULL, PRIO_TASK_KEY,   &g_hTaskKey);
    xTaskCreate(vTaskDht11, "DHT11", STK_TASK_DHT11, NULL, PRIO_TASK_DHT11, &g_hTaskDht11);
    xLcdOk = xTaskCreate(vTaskLcd, "LCD", STK_TASK_LCD, NULL, PRIO_TASK_LCD, &g_hTaskLcd);
    xMpuOk = xTaskCreate(vTaskMpu6050, "MPU6050", STK_TASK_MPU6050,
                         NULL, PRIO_TASK_MPU6050, &g_hTaskMpu6050);

    taskEXIT_CRITICAL();

    /* 不再静默失败: 若堆不足导致任务没建起来, 串口立刻报出来 */
    if (xLcdOk != pdPASS) {
        USART1_Puts("\r\n[FATAL] LCD task create failed (not enough heap)\r\n");
    }
    if (xMpuOk != pdPASS) {
        USART1_Puts("\r\n[FATAL] MPU6050 task create failed (not enough heap)\r\n");
    }

    vTaskDelete(NULL);       /* main task has done its job */
}

/* =====================================================================
 * FromISR helpers: ISR only enqueues and requests a context switch
 * ===================================================================== */
void App_ExtiEventFromISR(uint8_t key)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(g_qExti, &key, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void App_SerialRxFromISR(uint8_t ch)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(g_qSerial, &ch, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* =====================================================================
 * Task-context helpers: wake the high-priority LED / BEEP tasks
 * ===================================================================== */
void TriggerLed(uint8_t action)
{
    g_ledAction = action;
    xSemaphoreGive(g_semLed);
}

void TriggerBeep(void)
{
    xSemaphoreGive(g_semBeep);
}

/* =====================================================================
 * Log - mutex protected serial output, no interleaving between tasks
 * ===================================================================== */
void Log(const char *tag, const char *fmt, ...)
{
    char buf[160];
    va_list ap;
    int n = snprintf(buf, sizeof(buf), "[%s] ", tag);

    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
    va_end(ap);

    if (g_mtxPrint && xSemaphoreTake(g_mtxPrint, pdMS_TO_TICKS(50)) == pdTRUE) {
        USART1_Puts(buf);
        xSemaphoreGive(g_mtxPrint);
    }
}

/* ---------------- FreeRTOS hooks ---------------- */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    taskDISABLE_INTERRUPTS();
    USART1_Puts("\r\n[FATAL] Stack overflow: ");
    USART1_Puts(pcTaskName);
    USART1_Puts("\r\n");
    for (;;);
}

void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    USART1_Puts("\r\n[FATAL] malloc failed\r\n");
    for (;;);
}
