/* =====================================================================
 * bsp_delay.c  -  system clock, RTOS-tick delay, DWT microsecond delay
 *
 * "Use the SysTick system clock instead of a delay loop":
 *   BSP_DelayMs() -> vTaskDelay()   (task blocks, CPU released)
 *   BSP_GetTickMs()-> xTaskGetTickCount()
 * Only the DHT11 1-wire bus needs real microsecond timing, done with the
 * DWT cycle counter so it never disturbs the FreeRTOS SysTick.
 * ===================================================================== */
#include "bsp.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "bsp_rgb.h"   /* 七色灯 GPIO 初始化 */

/* CMSIS V1.30 (2009) shipped with this teaching project has no DWT_Type,
   so map the Data Watchpoint cycle counter registers by address. */
#define BSP_DWT_CTRL           (*(volatile uint32_t *)(0xE0001000UL + 0x00UL))
#define BSP_DWT_CYCCNT         (*(volatile uint32_t *)(0xE0001000UL + 0x04UL))
#define BSP_DWT_CYCCNTENA_Msk  (1UL << 0)

static void Clock_Init(void)
{
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY));

    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    RCC->CFGR &= ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL | RCC_CFGR_HPRE |
                   RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 |
                 RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));

    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

    SystemCoreClock = 72000000UL;
}

static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    BSP_DWT_CYCCNT = 0;
    BSP_DWT_CTRL |= BSP_DWT_CYCCNTENA_Msk;
}

void BSP_Init(void)
{
    Clock_Init();
    DWT_Init();
    /* PC13 已改作 KEY2 输入, 不再初始化板载单灯输出(避免抢脚) */
    BSP_BEEP_Init();
    BSP_Key_Init();
    BSP_USART1_Init();
    BSP_DHT11_Init();
    RTC_Init();           /* 内部 RTC: LSE/LSI 回退, BKP 保持走时 */
    RGB_GPIO_Init();      /* 七色灯 PB5/PB0/PB1, 上电全灭, 等 K2 开启 */
}

void BSP_DelayMs(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));      /* tick-based, replaces bare-metal delay_ms() */
}

uint32_t BSP_GetTickMs(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

void DWT_DelayUs(uint32_t us)
{
    uint32_t start = BSP_DWT_CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((BSP_DWT_CYCCNT - start) < ticks);
}
