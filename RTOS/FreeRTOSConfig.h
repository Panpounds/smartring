#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* =====================================================================
 * FreeRTOSConfig.h - STM32F103 (Cortex-M3, 72MHz), iSO-STM32 project
 *
 * Fixed priority + preemptive scheduling:
 *   configUSE_PREEMPTION  = 1 : higher priority ready task preempts at once
 *   configUSE_TIME_SLICING= 1 : round robin between equal priorities
 *   each task gets a priority once at creation and never changes it
 * ===================================================================== */

#include "app_config.h"   /* reuse PRIO_xxx / STK_xxx definitions */

/* ---------- Scheduling policy ---------- */
#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
#define configUSE_TICKLESS_IDLE                 0
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_IDLE_HOOK                     0   /* required explicitly by kernel v11 */
#define configUSE_TICK_HOOK                     0
#define configNUMBER_OF_CORES                   1
#define configUSE_PASSIVE_IDLE_HOOK             0

/* ---------- Clock ---------- */
#define configCPU_CLOCK_HZ                      (72000000UL)
#define configTICK_RATE_HZ                      (1000UL)   /* 1kHz: 1 tick = 1ms */
#define configMAX_PRIORITIES                    (8U)       /* 0 ~ 7 */

/* ---------- Stack and heap ---------- */
#define configMINIMAL_STACK_SIZE                ((uint16_t)128)
#define configTOTAL_HEAP_SIZE                   ((size_t)(20 * 1024))
#define configMAX_TASK_NAME_LEN                 (16U)

/* ---------- Feature switches ---------- */
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             1
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_QUEUE_SETS                    0
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
#define configUSE_TIMERS                        0

/* ---------- Memory allocation ---------- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0

/* ---------- Error hooks ---------- */
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_MALLOC_FAILED_HOOK            1
#define configASSERT(x)    do { if ((x) == 0) { taskDISABLE_INTERRUPTS(); for (;;); } } while (0)

/* ---------- Cortex-M3 interrupt priorities (4 bits) ---------- */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         0x0F
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY \
        (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
        (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/* ---------- Map portable handlers onto STM32 vector names ---------- */
#define vPortSVCHandler        SVC_Handler
#define xPortPendSVHandler     PendSV_Handler
#define xPortSysTickHandler    SysTick_Handler

/* ---------- APIs that must be enabled explicitly ---------- */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xTaskGetTickCount               1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskNotifyGive                 1
#define INCLUDE_ulTaskNotifyTake                1

#endif /* FREERTOS_CONFIG_H */
