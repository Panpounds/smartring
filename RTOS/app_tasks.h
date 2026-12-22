#ifndef __APP_TASKS_H
#define __APP_TASKS_H

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stdint.h>

/* =====================================================================
 * app_tasks.h - main task + 5 subtasks + IPC objects
 *
 * Deferred interrupt processing (ISR -> queue -> task):
 *   EXTI0/1 ISR --xQueueSendFromISR--> g_qExti   --> vTaskExti
 *   USART1 RX   --xQueueSendFromISR--> g_qSerial --> vTaskExti
 *   vTaskExti forwards key events to g_qKey      --> vTaskKey
 *   vTaskKey / vTaskExti --g_semLed/g_semBeep--> vTaskLed / vTaskBeep
 *   'T' command --xTaskNotifyGive--> vTaskDht11
 * ===================================================================== */

/* ---------- Global IPC objects (defined in app_config.c) ---------- */
extern QueueHandle_t     g_qExti;      /* EXTI ISR    -> exti_task */
extern QueueHandle_t     g_qSerial;    /* USART ISR   -> exti_task */
extern QueueHandle_t     g_qKey;       /* exti_task   -> key_task  */
extern SemaphoreHandle_t g_semLed;     /* -> led_task  (binary) */
extern SemaphoreHandle_t g_semBeep;    /* -> beep_task (binary) */
extern SemaphoreHandle_t g_mtxPrint;   /* mutex: serialize log output */

/* ---------- Task handles ---------- */
extern TaskHandle_t g_hTaskCreate;
extern TaskHandle_t g_hTaskLed;
extern TaskHandle_t g_hTaskBeep;
extern TaskHandle_t g_hTaskExti;
extern TaskHandle_t g_hTaskKey;
extern TaskHandle_t g_hTaskDht11;
extern TaskHandle_t g_hTaskLcd;
extern TaskHandle_t g_hTaskMpu6050;

/* ---------- Action code consumed by led_task ---------- */
extern volatile uint8_t g_ledAction;

/* ---------- 全局状态 (app_config.c 定义) ---------- */
extern volatile uint8_t g_last_key;   /* 最近按键动作码 KEYACT_xxx */
extern volatile uint8_t g_last_cmd;   /* 最近串口命令字符 */
extern volatile uint8_t g_sos_on;     /* SOS 蜂鸣器开关 */

/* ---------- Public API ---------- */
void AppTaskCreate(void *arg);   /* main task: creates 5 subtasks, then deletes itself */
void Log(const char *tag, const char *fmt, ...);

/* FromISR helpers (defined in app_config.c) */
void App_ExtiEventFromISR(uint8_t key);
void App_SerialRxFromISR(uint8_t ch);

/* Helpers usable from task context */
void TriggerLed(uint8_t action);
void TriggerBeep(void);

/* ---------- The 5 original subtasks + LCD subtask ---------- */
void vTaskLed   (void *arg);   /* led_task.c   - LED experiment */
void vTaskBeep  (void *arg);   /* beep_task.c  - BEEP experiment */
void vTaskExti  (void *arg);   /* exti_task.c  - interrupt experiment */
void vTaskKey   (void *arg);   /* key_task.c   - K1/K2 experiment */
void vTaskDht11 (void *arg);   /* dht11_task.c - temperature / humidity */
void vTaskLcd   (void *arg);   /* lcd_task.c   - P1/P2 UI (6th task) */
void vTaskMpu6050(void *arg);  /* mpu6050_task.c - IMU 计步 (7th task) */

/* ---------- FreeRTOS hooks ---------- */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName);
void vApplicationMallocFailedHook(void);

#endif /* __APP_TASKS_H */
