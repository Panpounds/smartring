#ifndef __BSP_TPAD_H
#define __BSP_TPAD_H

/* =====================================================================
 * bsp_tpad.h - 板载电容触摸按键 TPAD1 (PA1 / TIM5_CH2 输入捕获)
 *
 * 硬件: PA1 经 R20 上拉到 3V3, 手指触摸相当于给对地并了一个电容,
 *       充电变慢 -> TIM5 捕获到的计数值变大。
 * 参数: TIM5 预分频 47 (1.5MHz), ARR=0xFFFF, 上升沿捕获, ICFilter=3;
 *       空载捕获值约 218, 按下门限 +100, 松手门限 +50。
 * 校准: 5 次采样取中位数作为基准, 异常时回退 218。
 * 去抖: 二次确认 + 锁存, 按住不连发。
 *
 * 翻页只用这个电容按键, 不再轮询 XPT2046 电阻触摸屏 (驱动文件保留)。
 * ===================================================================== */

#include "stm32f10x.h"
#include <stdint.h>

#define TPAD_GPIO_CLK        RCC_APB2Periph_GPIOA
#define TPAD_GPIO_PORT       GPIOA
#define TPAD_GPIO_PIN        GPIO_Pin_1

#define TPAD_TIM_PSC         (47U)     /* 72MHz/(47+1) = 1.5MHz */
#define TPAD_TIM_ARR         (0xFFFFU)
#define TPAD_IC_FILTER       (0x3U)    /* IC2F = 0011 */
#define TPAD_DEFAULT_VAL     (218U)    /* 空载基准回退值 */
#define TPAD_PRESS_DELTA     (100U)    /* 按下门限: 基准 + 100 */
#define TPAD_RELEASE_DELTA   (50U)     /* 松手门限: 基准 + 50 */
#define TPAD_CONFIRM_CNT     (2U)      /* 二次确认去抖 */
#define TPAD_BASE_MIN        (50U)
#define TPAD_BASE_MAX        (1000U)

void     TPAD_Init(void);       /* 定时器/IO 初始化 + 5 次中位数校准基准 */
uint16_t TPAD_GetVal(void);     /* 一次充放电捕获值 */
uint16_t TPAD_GetBase(void);    /* 当前校准基准, 便于串口调试 */
uint8_t  TPAD_Scan(void);       /* 返回 1 = 一次有效按下 (按住不连发) */

#endif /* __BSP_TPAD_H */
