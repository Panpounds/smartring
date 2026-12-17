#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* =====================================================================
 * FreeRTOSConfig.h   ——  STM32F103C8T6 (Cortex-M3, 72MHz)
 * 关键点(对应第二张图"固定优先级 + 抢占 + 时间片轮转"):
 *   configUSE_PREEMPTION = 1  : 抢占式调度(高优先级就绪立即抢占)
 *   configUSE_TIME_SLICING= 1  : 同优先级任务时间片轮转
 *   每个任务创建时给定优先级,运行中不改变 => 固定优先级
 * ===================================================================== */

/* 不再 include app_config.h：该头文件里的 KEY1_PIN / BEEP_PIN 等引脚宏
 * 会与单文件版 main.c 自己的寄存器宏重名，产生 #47-D 宏重定义警告。
 * 本文件的配置项全部使用字面值，不依赖 app_config.h。 */

/* ---------- 调度策略 ---------- */
#define configUSE_PREEMPTION                    1   /* 1=抢占式(必须) */
#define configUSE_TIME_SLICING                  1   /* 1=同优先级时间片轮转 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0   /* 通用方式选择最高优先级任务 */
#define configUSE_TICKLESS_IDLE                 0
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_IDLE_HOOK                     0   /* 新内核强制要求显式定义 */
#define configUSE_TICK_HOOK                     0   /* 新内核强制要求显式定义 */
#define configNUMBER_OF_CORES                   1   /* 单核 */
#define configUSE_PASSIVE_IDLE_HOOK             0

/* ---------- 时钟 ---------- */
#define configCPU_CLOCK_HZ                      (72000000UL)
#define configTICK_RATE_HZ                      (1000UL)   /* 1kHz:1ms 一次 tick */
#define configMAX_PRIORITIES                    (8U)       /* 优先级 0~7 */

/* ---------- 栈与堆 ---------- */
#define configMINIMAL_STACK_SIZE                ((uint16_t)128)
#define configTOTAL_HEAP_SIZE                   ((size_t)(12 * 1024))
#define configMAX_TASK_NAME_LEN                 (16U)

/* ---------- 功能模块开关 ---------- */
#define configUSE_MUTEXES                       1   /* 互斥量 */
#define configUSE_RECURSIVE_MUTEXES             1
#define configUSE_COUNTING_SEMAPHORES           1   /* 计数信号量 */
#define configUSE_TASK_NOTIFICATIONS            1   /* 任务通知 */
#define configUSE_QUEUE_SETS                    0
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0

/* ---------- 软件定时器(本工程不用,关闭以省 RAM) ---------- */
#define configUSE_TIMERS                        0

/* ---------- 内存分配 ---------- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1   /* xTaskCreate 动态创建任务 */
#define configSUPPORT_STATIC_ALLOCATION         0

/* ---------- 错误检查钩子 ---------- */
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_MALLOC_FAILED_HOOK            1
#define configASSERT(x)    do { if ((x) == 0) { taskDISABLE_INTERRUPTS(); for (;;); } } while (0)

/* ---------- 内核中断优先级(Cortex-M3,4 位优先级,数值越小越高) ---------- */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         0x0F
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY \
        (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
        (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/* ---------- 将 portable 层中断处理函数映射到 STM32 向量名 ---------- */
#define vPortSVCHandler        SVC_Handler
#define xPortPendSVHandler     PendSV_Handler
#define xPortSysTickHandler    SysTick_Handler

/* ---------- 需要显式使能的 API ---------- */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xTaskGetTickCount               1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskNotifyGive                 1   /* T4 -> T5 立即触发读取 */
#define INCLUDE_ulTaskNotifyTake                1

#endif /* FREERTOS_CONFIG_H */
