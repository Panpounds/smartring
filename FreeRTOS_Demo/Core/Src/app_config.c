/* =====================================================================
 * app_config.c  -  global RTOS objects + AppTaskCreate starter task
 *
 * 标准 RTOS 入口形式：
 *   main() 只创建一个 starter task -> 临界区内创建 5 个功能任务和 IPC
 *   -> vTaskDelete(NULL) 自删除 -> 调度器接管 5 个固定优先级任务。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include <stdio.h>
#include <stdarg.h>

/* ---------------- Global IPC objects ---------------- */
QueueHandle_t     g_qKey     = NULL;
QueueHandle_t     g_qSerial  = NULL;
QueueHandle_t     g_qLed     = NULL;
QueueHandle_t     g_qBeep    = NULL;
SemaphoreHandle_t g_mtxPrint = NULL;

/* ---------------- Task handles ---------------- */
TaskHandle_t g_hTaskCreate = NULL;
TaskHandle_t g_hTaskLed    = NULL;
TaskHandle_t g_hTaskBeep   = NULL;
TaskHandle_t g_hTaskKey    = NULL;
TaskHandle_t g_hTaskUart    = NULL;
TaskHandle_t g_hTaskDht11  = NULL;

/* =====================================================================
 * AppTaskCreate - create IPC objects + 5 fixed-priority subtasks
 * ===================================================================== */
void AppTaskCreate(void *arg)
{
    (void)arg;

    taskENTER_CRITICAL();

    g_qKey     = xQueueCreate(Q_KEY_LEN,    sizeof(uint8_t));
    g_qSerial  = xQueueCreate(Q_SERIAL_LEN, sizeof(uint8_t));
    g_qLed     = xQueueCreate(Q_LED_LEN,    sizeof(uint8_t));
    g_qBeep    = xQueueCreate(Q_BEEP_LEN,  sizeof(uint8_t));
    g_mtxPrint = xSemaphoreCreateMutex();

    configASSERT(g_qKey);
    configASSERT(g_qSerial);
    configASSERT(g_qLed);
    configASSERT(g_qBeep);
    configASSERT(g_mtxPrint);

    xTaskCreate(vTaskLed,   "LED",   STK_TASK_LED,   NULL, PRIO_TASK_LED,   &g_hTaskLed);
    xTaskCreate(vTaskBeep,  "BEEP",  STK_TASK_BEEP,  NULL, PRIO_TASK_BEEP,  &g_hTaskBeep);
    xTaskCreate(vTaskKey,   "KEY",   STK_TASK_KEY,   NULL, PRIO_TASK_KEY,   &g_hTaskKey);
    xTaskCreate(vTaskUart,  "UART",  STK_TASK_UART,  NULL, PRIO_TASK_UART,  &g_hTaskUart);
    xTaskCreate(vTaskDht11, "DHT11", STK_TASK_DHT11, NULL, PRIO_TASK_DHT11, &g_hTaskDht11);

    taskEXIT_CRITICAL();

    vTaskDelete(NULL);       /* starter task has done its job */
}

/* =====================================================================
 * FromISR helpers: ISR only enqueues and requests a context switch
 * ===================================================================== */
void App_KeyEventFromISR(uint8_t key)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(g_qKey, &key, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void App_SerialRxFromISR(uint8_t ch)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(g_qSerial, &ch, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* =====================================================================
 * Task-context helpers: send action codes into the LED / BEEP queues
 * ===================================================================== */
void TriggerLed(uint8_t action)
{
    if (g_qLed) xQueueSend(g_qLed, &action, 0);
}

void TriggerBeep(uint8_t action)
{
    if (g_qBeep) xQueueSend(g_qBeep, &action, 0);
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
