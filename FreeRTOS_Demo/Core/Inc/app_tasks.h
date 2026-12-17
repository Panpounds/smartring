#ifndef __APP_TASKS_H
#define __APP_TASKS_H

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stdint.h>

/* =====================================================================
 * app_tasks.h  -  5 subtasks + IPC objects
 *
 * 中断延迟处理（ISR 只入队，实际工作在任务上下文完成）：
 *   EXTI0/1 (K1/K2) --xQueueSendFromISR--> g_qKey    --> vTaskKey (消抖/分发)
 *   USART1 RX       --xQueueSendFromISR--> g_qSerial --> vTaskUart (回显/命令)
 *   vTaskKey / vTaskUart --g_qLed-->  vTaskLed   (七色状态机)
 *                        --g_qBeep--> vTaskBeep  (SOS 节奏)
 *   'T' 命令 --xTaskNotifyGive--> vTaskDht11 (立即采样上报)
 *   Log() --g_mtxPrint--> 串口打印互斥，避免多任务输出交错
 * ===================================================================== */

/* ---------- Global IPC objects (defined in app_config.c) ---------- */
extern QueueHandle_t     g_qKey;       /* key ISR   -> key_task */
extern QueueHandle_t     g_qSerial;    /* USART ISR -> uart_task */
extern QueueHandle_t     g_qLed;       /* -> led_task  (action codes) */
extern QueueHandle_t     g_qBeep;      /* -> beep_task (action codes) */
extern SemaphoreHandle_t g_mtxPrint;   /* mutex: serialize log output */

/* ---------- Task handles ---------- */
extern TaskHandle_t g_hTaskCreate;
extern TaskHandle_t g_hTaskLed;
extern TaskHandle_t g_hTaskBeep;
extern TaskHandle_t g_hTaskKey;
extern TaskHandle_t g_hTaskUart;
extern TaskHandle_t g_hTaskDht11;

/* ---------- Public API ---------- */
void AppTaskCreate(void *arg);   /* starter task: creates 5 tasks, then deletes itself */
void Log(const char *tag, const char *fmt, ...);   /* mutex-protected serial log */

/* FromISR helpers (defined in app_config.c) */
void App_KeyEventFromISR(uint8_t key);
void App_SerialRxFromISR(uint8_t ch);

/* Task-context helpers: send an action into the LED / BEEP queues */
void TriggerLed(uint8_t action);
void TriggerBeep(uint8_t action);

/* ---------- The 5 subtasks ---------- */
void vTaskLed  (void *arg);   /* led_task.c    - 七色闪烁状态 */
void vTaskBeep (void *arg);   /* beep_task.c   - 蜂鸣器 SOS 节奏 */
void vTaskKey  (void *arg);   /* key_task.c    - K1/K2 中断+消抖 */
void vTaskUart (void *arg);   /* uart_task.c   - 串口回显 */
void vTaskDht11(void *arg);   /* dht11_task.c  - 采样+串口上报 */

/* ---------- FreeRTOS hooks ---------- */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName);
void vApplicationMallocFailedHook(void);

#endif /* __APP_TASKS_H */
