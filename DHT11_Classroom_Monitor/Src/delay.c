#include "delay.h"

/*
 * 使用 Cortex-M3/M4 的 DWT->CYCCNT 做精确 us 延时。
 * 不占用 SysTick，所以不会影响 HAL_Delay() / HAL 时基。
 * 注意：STM32F0 没有 DWT，需要改用定时器实现。
 */
void Delay_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}

void Delay_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000U);
    uint32_t start = DWT->CYCCNT;

    while ((DWT->CYCCNT - start) < ticks)
    {
        /* 空循环等待 */
    }
}

void Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        Delay_us(1000U);
    }
}
