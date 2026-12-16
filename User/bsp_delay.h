/**
 * bsp_delay.h —— 【精确延时模块】对外接口
 * ---------------------------------------------------------------------------
 * 基于 Cortex-M3 内核的 DWT 周期计数器（CYCCNT）实现 us / ms 延时。
 * 优点：
 *   1. 不占用 SysTick（SysTick 已被 bsp_tick.c 用作 1ms 心跳），无中断冲突；
 *   2. 直接数内核时钟周期，精度高，不受编译优化等级影响；
 *   3. 初始化一次，之后 Delay_us / Delay_ms 可随时调用。
 * DHT11 单总线时序要求到 us 级（响应 83us、数据位 26us/70us），
 * 因此必须用 us 级精确延时，不能用 1ms 的 SysTick 时基。
 */
#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

void Delay_Init(void);       /* 使能 DWT CYCCNT，上电后调用一次 */
void Delay_us(uint32_t us);  /* 微秒延时 */
void Delay_ms(uint32_t ms);  /* 毫秒延时 */

#endif /* __BSP_DELAY_H */
