#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include <stdint.h>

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
#define STK_TASK_LCD         (768U) /* 三页UI绘制含snprintf/局部缓冲, 加大防溢出 */
#define STK_TASK_MPU6050     (256U) /* 软件 I2C + 计步状态机 */

/* ---------- Periods (ms), all based on the RTOS SysTick ---------- */
#define PERIOD_TICK_MS       (1000U)  /* 1s tick report, replaces delay loop */
#define PERIOD_DHT11_MS      (1000U)  /* DHT11 采样周期: 1000ms */
#define PERIOD_RGB_MS        (500U)   /* 七色灯换色节拍: 每 500ms 一色 */
#define KEY_DEBOUNCE_MS      (30U)
#define BEEP_ON_MS           (120U)
#define K1_LONG_PRESS_MS     (1000U)  /* K1 长按约 1s 切换 LCD 背光 (与短按 SOS 互斥) */
#define K2_LONG_PRESS_MS     (1000U)  /* K2 长按约 1s 切七色灯 (与短按翻页互斥) */

/* ---------- Queue lengths ---------- */
#define Q_EXTI_LEN           (8U)
#define Q_KEY_LEN            (8U)
#define Q_SERIAL_LEN         (32U)

/* ---------- Pin map (STM32F103, register level) ---------- */
#define KEY1_PIN             (1U << 0)   /* PA0 / EXTI0, 高电平有效, 上升沿 */
#define KEY2_PIN             (1U << 13)  /* PC13 / EXTI13, 高电平有效, 上升沿 */
#define LED_PIN              (1U << 13)  /* PC13 已让给 KEY2, 板载单灯驱动保留但未使用 */
#define BEEP_PIN             (1U << 8)   /* PA8, high = on */
#define DHT11_PIN            (1U << 6)   /* PE6, needs 4.7K pull-up (原理图实际接线) */
/* USART1: PA9=TX / PA10=RX, 115200 */

/* ---------- Event / command codes ---------- */
#define EVT_KEY1             (0x01U)
#define EVT_KEY2             (0x02U)
/* EVT_TOUCH 弃用: 翻页只用 TPAD 电容键, 不走中断事件 */
#define ACT_LED_TOGGLE       (0x10U)
#define ACT_LED_ON           (0x11U)
#define ACT_LED_OFF          (0x12U)

/* 串口单字符命令 (需求规格) */
#define CMD_LED_ON           '1'   /* 七色灯开启并循环 */
#define CMD_LED_OFF          '2'   /* 七色灯关闭 */
#define CMD_SOS_ON           '3'   /* 蜂鸣器播放 SOS */
#define CMD_SOS_OFF          '4'   /* 蜂鸣器关闭 */
#define CMD_ALL_OFF          '0'   /* 全部关闭 */

/* 最近按键动作码 (供 UI 显示, 见状态页 KEY 行) */
#define KEYACT_NONE          (0U)
#define KEYACT_K1_SOS        (1U)   /* K1 短按: SOS 开关 */
#define KEYACT_K1_BACKLIGHT  (2U)   /* K1 长按 1s: 切换背光 */
#define KEYACT_K2_LED        (3U)   /* K2 长按 1s: 七色灯开关 */
#define KEYACT_K2_PAGE       (4U)   /* K2 短按: 切换页面 */

/* K2 短按翻页 / 长按切七色灯 的按键请求标志 (key_task 写, lcd_task 消费) */
extern volatile uint8_t g_page_sw_req;

#endif /* __APP_CONFIG_H */
