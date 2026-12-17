#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

/* =====================================================================
 * app_config.h  -  fixed priorities / stacks / periods / pin map
 *
 * 五个功能 <-> 五个固定优先级任务（configUSE_PREEMPTION = 1，抢占式）：
 *   1 七色闪烁状态   -> vTaskLed    (prio 6)
 *   2 蜂鸣器 SOS 节奏 -> vTaskBeep   (prio 6)
 *   3 K1/K2 中断+消抖 -> vTaskKey    (prio 5)
 *   4 串口回显        -> vTaskUart   (prio 4)
 *   5 采样+串口上报   -> vTaskDht11  (prio 3)
 * 数值越大优先级越高，只在 xTaskCreate() 指定一次，运行中不改变。
 * ===================================================================== */

/* ---------- Fixed task priorities ---------- */
#define PRIO_TASK_CREATE     (1U)   /* AppTaskCreate starter (self-deletes) */
#define PRIO_TASK_LED        (6U)   /* 七色闪烁状态机, 500ms 精准节拍 */
#define PRIO_TASK_BEEP       (6U)   /* SOS 节奏播放 */
#define PRIO_TASK_KEY        (5U)   /* K1/K2 中断延迟处理 + 消抖 */
#define PRIO_TASK_UART       (4U)   /* 串口回显 + 命令解析 */
#define PRIO_TASK_DHT11      (3U)   /* DHT11 采样 + 串口上报 */

/* ---------- Stack depth (Word = 4 bytes) ---------- */
#define STK_TASK_CREATE      (256U)
#define STK_TASK_LED         (192U)
#define STK_TASK_BEEP        (192U)
#define STK_TASK_KEY         (160U)
#define STK_TASK_UART        (224U)
#define STK_TASK_DHT11       (256U)

/* ---------- Periods (ms), 全部基于 RTOS SysTick ---------- */
#define PERIOD_TICK_MS       (1000U)  /* 1s 心跳报告：SysTick 取代软件延时 */
#define PERIOD_DHT11_MS      (2000U)  /* DHT11 采样周期 */
#define KEY_DEBOUNCE_MS      (30U)    /* 按键消抖窗口 */

/* ---------- 七色闪烁状态机 ---------- */
#define RGB_STEP_MS          (500U)  /* 亮 500ms / 灭 500ms，每轮亮相位换一色 */
#define RGB_COLOR_COUNT      (7U)    /* 红 绿 蓝 黄 紫 青 白 */

/* ---------- 蜂鸣器 SOS 节奏（莫尔斯 ... --- ...） ---------- */
#define SOS_DIT_MS           (100U)  /* 短音 "·" */
#define SOS_DAH_MS           (300U)  /* 长音 "—"（3 倍短音） */
#define SOS_GAP_MS           (100U)  /* 同一字母内元素间隔 */
#define SOS_CHAR_GAP_MS      (300U)  /* 字母间隔 */
#define SOS_CYCLE_GAP_MS     (1000U) /* 一轮 SOS 结束后的停顿 */

/* ---------- Queue lengths ---------- */
#define Q_KEY_LEN            (8U)
#define Q_SERIAL_LEN         (32U)
#define Q_LED_LEN            (8U)
#define Q_BEEP_LEN           (8U)

/* ---------- Pin map (STM32F103C8T6, 寄存器级 BSP) ----------
 * 已占用：PA0/PA1=K1/K2, PA9/PA10=USART1, PC13=板载LED,
 *         PB8=蜂鸣器, PB0=DHT11
 * 七色 RGB 为外接共阳极 RGB 灯（低电平点亮），三路都在 GPIOB->CRL 范围，
 * 按实际接线修改下面三个宏即可，不影响其余功能。
 * ------------------------------------------------------------ */
#define KEY1_PIN             (1U << 0)   /* PA0 / EXTI0, active low */
#define KEY2_PIN             (1U << 1)   /* PA1 / EXTI1, active low */
#define LED_PIN              (1U << 13)  /* PC13, low = on */
#define BEEP_PIN             (1U << 8)   /* PB8, high = on */
#define DHT11_PIN            (1U << 0)   /* PB0, needs 4.7K pull-up */
#define RGB_R_PIN            (1U << 5)   /* PB5 = R */
#define RGB_G_PIN            (1U << 1)   /* PB1 = G */
#define RGB_B_PIN            (1U << 6)   /* PB6 = B */
#define RGB_ALL_PINS         (RGB_R_PIN | RGB_G_PIN | RGB_B_PIN)
/* USART1: PA9=TX / PA10=RX, 115200 */

/* ---------- Event codes (ISR -> queue) ---------- */
#define EVT_KEY1             (0x01U)
#define EVT_KEY2             (0x02U)

/* ---------- Action codes (task -> g_qLed / g_qBeep) ---------- */
#define ACT_RGB_TOGGLE       (0x20U)  /* 七色循环 开/关 切换 */
#define ACT_RGB_ON           (0x21U)
#define ACT_RGB_OFF          (0x22U)
#define ACT_LED_TOGGLE       (0x10U)  /* 板载 PC13 LED */
#define ACT_LED_ON           (0x11U)
#define ACT_LED_OFF          (0x12U)
#define ACT_ALL_OFF          (0x30U)  /* 灯全灭 + 蜂鸣器停 */
#define ACT_BEEP_SOS_ONCE    (0x40U)  /* 播放一遍 SOS */
#define ACT_BEEP_SOS_START   (0x41U)  /* 循环播放 SOS */
#define ACT_BEEP_SOS_STOP    (0x42U)  /* 停止 SOS */

/* ---------- Serial single-char commands ---------- */
#define CMD_RGB_ON           '1'     /* 兼容裸机版：七色闪烁开 */
#define CMD_RGB_OFF          '2'     /* 七色闪烁关 */
#define CMD_SOS_START        '3'     /* SOS 循环开（原"蜂鸣器响"） */
#define CMD_SOS_STOP         '4'     /* SOS 停（原"蜂鸣器停"） */
#define CMD_ALL_OFF          '0'     /* 全部关闭 */
#define CMD_RGB_CYCLE        '7'     /* 兼容模块模板：七色循环 */
#define CMD_SOS_ONCE         'S'     /* 单次 SOS */
#define CMD_LED_ON           'L'
#define CMD_LED_OFF          'l'
#define CMD_BEEP             'B'     /* 兼容旧版：单次 SOS */
#define CMD_TEMP             'T'     /* 立即采样上报 */

#endif /* __APP_CONFIG_H */
