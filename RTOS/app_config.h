#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

/* =====================================================================
 * app_config.h - fixed priorities / stacks / periods / pin map
 *
 * FreeRTOS manages the 5 experiment modules as 5 fixed-priority tasks.
 * Larger number = higher priority; assigned once in AppTaskCreate() and
 * never changed at run time (configUSE_PREEMPTION = 1).
 *
 *   Experiment module   Task file       Priority
 *   -----------------   -------------   --------
 *   LED                 led_task.c      6
 *   BEEP                beep_task.c     6
 *   EXT / interrupt     exti_task.c     5
 *   K (K1/K2 key)       key_task.c      4
 *   DHT11               dht11_task.c    3
 *   LCD (P1/P2 UI)      lcd_task.c      2   <-- 第三步新增
 *   MPU6050 (steps)     mpu6050_task.c  3   <-- 最后任务新增
 * ===================================================================== */

/* ---------- Fixed task priorities ---------- */
#define PRIO_TASK_CREATE     (1U)   /* AppTaskCreate starter (self-deletes) */
#define PRIO_TASK_LED        (6U)
#define PRIO_TASK_BEEP       (6U)
#define PRIO_TASK_EXTI       (5U)
#define PRIO_TASK_KEY        (4U)
#define PRIO_TASK_DHT11      (3U)
#define PRIO_TASK_LCD        (2U)   /* LCD 刷屏耗时, 放最低优先级 */
#define PRIO_TASK_MPU6050    (3U)   /* 第 7 个任务: 50ms 采样计步 */

/* ---------- Stack depth (Word = 4 bytes) ---------- */
#define STK_TASK_CREATE      (256U)
#define STK_TASK_LED         (160U)
#define STK_TASK_BEEP        (160U)
#define STK_TASK_EXTI        (224U)
#define STK_TASK_KEY         (160U)
#define STK_TASK_DHT11       (256U)
#define STK_TASK_LCD         (512U) /* emWin 窗口回调需要较大栈 */
#define STK_TASK_MPU6050     (256U) /* 软件 I2C + 计步状态机 */

/* ---------- Periods (ms), all based on the RTOS SysTick ---------- */
#define PERIOD_TICK_MS       (1000U)  /* 1s tick report, replaces delay loop */
#define PERIOD_DHT11_MS      (2000U)  /* DHT11 sample period */
#define KEY_DEBOUNCE_MS      (30U)
#define BEEP_ON_MS           (120U)
#define K1_LONG_PRESS_MS     (1000U)  /* K1 长按约 1s 切换 LCD 界面 (与触屏入口并存) */

/* ---------- Queue lengths ---------- */
#define Q_EXTI_LEN           (8U)
#define Q_KEY_LEN            (8U)
#define Q_SERIAL_LEN         (32U)

/* ---------- Pin map (STM32F103, register level) ---------- */
#define KEY1_PIN             (1U << 0)   /* PA0 / EXTI0, active low */
#define KEY2_PIN             (1U << 1)   /* PA1 / EXTI1, active low */
#define LED_PIN              (1U << 13)  /* PC13, low = on */
#define BEEP_PIN             (1U << 8)   /* PB8, high = on */
#define DHT11_PIN            (1U << 0)   /* PB0, needs 4.7K pull-up */
/* USART1: PA9=TX / PA10=RX, 115200 */

/* ---------- Event / command codes ---------- */
#define EVT_KEY1             (0x01U)
#define EVT_KEY2             (0x02U)
#define ACT_LED_TOGGLE       (0x10U)
#define ACT_LED_ON           (0x11U)
#define ACT_LED_OFF          (0x12U)
#define CMD_LED_ON           'L'
#define CMD_LED_OFF          'l'
#define CMD_BEEP             'B'
#define CMD_TEMP             'T'

#endif /* __APP_CONFIG_H */
