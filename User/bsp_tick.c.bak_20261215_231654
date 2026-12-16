#include "bsp_tick.h"

/* 灯自动循环换色的间隔（单位 ms）。
 * 想快一点就改小（如 200），慢一点改大（如 1000）。 */
#define RGB_AUTO_INTERVAL_MS   500

volatile uint32_t g_uwTick = 0;

/* 灯循环播放开关：0=停止(上电/Reset后默认), 1=循环。由 K1 中断置 1 */
volatile uint8_t g_rgb_loop_en = 0;

/* 由 bsp_rgb.c 实现：切换到下一个颜色 */
extern void RGB_NextColor(void);

void Tick_Init(void)
{
    /* 1ms SysTick 中断（内核心跳，不是 TIM 定时器） */
    SysTick_Config(SystemCoreClock / 1000);
}

uint32_t Tick_Get(void)
{
    return g_uwTick;
}

/* SysTick 中断服务函数：每 1ms 进入一次 */
void SysTick_Handler(void)
{
    static uint32_t s_last_color_tick = 0;

    g_uwTick++;

    /* 只有 K1 把开关打开后才循环换色；上电/Reset 后开关=0，灯停止 */
    if (g_rgb_loop_en && ((g_uwTick - s_last_color_tick) >= RGB_AUTO_INTERVAL_MS))
    {
        s_last_color_tick = g_uwTick;
        RGB_NextColor();
    }
}
