/**
 * bsp_tick.h —— 【时基模块】对外接口
 * 其它模块只通过 Tick_Init() / Tick_Get() 使用这个模块，
 * 不要再 extern g_uwTick 直接读写（用函数取值，方便以后换时基实现）。
 */
#ifndef __BSP_TICK_H
#define __BSP_TICK_H

#include "stm32f10x.h"

void     Tick_Init(void);   /* 配置 SysTick 为 1ms 中断 */
uint32_t Tick_Get(void);    /* 返回上电以来的毫秒数 */

#endif /* __BSP_TICK_H */
