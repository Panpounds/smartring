/**
 * bsp_tick.c —— 【时基模块】只负责 SysTick 1ms 心跳
 * ---------------------------------------------------------------------------
 * 职责边界：
 *   只做一件事：每 1ms 中断一次，把毫秒计数 g_uwTick 加 1，并通过 Tick_Get()
 *   对外提供时间戳。任何 LED 换色、蜂鸣器翻转都不在这里做（那是 main 调度层
 *   和 bsp_rgb / bsp_beep 的事），否则中断里夹带业务逻辑会破坏模块分工，
 *   也让定时不准（中断里做 GPIO 操作会拖长中断时间）。
 *
 * 精准原理：LOAD = SystemCoreClock/1000 - 1 = 71999（72MHz，内核时钟 HCLK），
 *   硬件每 1ms 触发一次 SysTick 异常，不受主频优化等级、循环次数影响。
 *   应用层用 (Tick_Get() - last >= 500) 判断，并 last += 500 推进，
 *   长期运行零累积漂移 —— 这就是"精准 500ms"，不再是 delay 的 490/520。
 * ---------------------------------------------------------------------------
 * 引用：bsp_tick.h -> stm32f10x.h（提供 SystemCoreClock 与 SysTick_Config）
 */
#include "bsp_tick.h"

volatile uint32_t g_uwTick = 0;   /* 毫秒时基，SysTick 中断中递增 */

void Tick_Init(void)
{
    /* 1ms SysTick 中断（Cortex-M3 内核异常，不是 TIM 外设定时器） */
    SysTick_Config(SystemCoreClock / 1000);
}

uint32_t Tick_Get(void)
{
    return g_uwTick;
}

/* SysTick 中断服务函数：全工程唯一一处，只递增时基 */
void SysTick_Handler(void)
{
    g_uwTick++;
}
