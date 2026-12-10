#include "bsp_tick.h"

volatile uint32_t g_uwTick = 0;

void Tick_Init(void)
{
    /* 1ms SysTick interrupt */
    SysTick_Config(SystemCoreClock / 1000);
}

uint32_t Tick_Get(void)
{
    return g_uwTick;
}
