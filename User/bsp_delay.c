/**
 * bsp_delay.c —— 【精确延时模块】基于 Cortex-M3 DWT->CYCCNT
 * ---------------------------------------------------------------------------
 * SystemCoreClock = 72MHz（指南者 8MHz 晶振 * 9 倍频），即 1us = 72 个时钟周期。
 * DWT->CYCCNT 是 32 位内核周期计数器，每个 HCLK 周期 +1，直接读它即可精确计时。
 *
 * 为什么不用 SysTick 做 us 延时：
 *   bsp_tick.c 已把 SysTick 配成 1ms 中断并写了 SysTick_Handler，
 *   再用它做 us 延时会打断心跳、造成重复定义，故改用内核 DWT 外设。
 *
 * 注意：DWT 属于调试模块，正常运行（不接调试器）同样可用；
 *       在 Keil 调试模式下若被调试器接管，重新执行 Delay_Init() 即可。
 */
#include "bsp_delay.h"

/*
 * 本工程 CMSIS 为 v1.30，core_cm3.h 未定义 DWT 结构体，
 * 这里自行映射 DWT 寄存器（基址 0xE0001000，Cortex-M3 内核标准地址）。
 */
typedef struct
{
    __IO uint32_t CTRL;      /* 0x00 控制寄存器，bit0=CYCCNTENA */
    __IO uint32_t CYCCNT;    /* 0x04 周期计数器 */
} DWT_Type;
#define DWT                ((DWT_Type *)0xE0001000u)
#define DWT_CTRL_CYCCNTENA (1u << 0)

/* 每微秒的内核周期数：72MHz -> 72 */
static uint32_t s_cycles_per_us = 72u;

void Delay_Init(void)
{
    /* 使能 DWT 及其 CYCCNT 计数器（TRCENA 位在 DEMCR 中） */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0u;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA;

    /* 按实际系统时钟计算，避免硬编码主频 */
    s_cycles_per_us = SystemCoreClock / 1000000u;
}

void Delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * s_cycles_per_us;
    while ((DWT->CYCCNT - start) < ticks)
    {
        /* 空转等周期计数到达 */
    }
}

void Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        Delay_us(1000u);
    }
}
