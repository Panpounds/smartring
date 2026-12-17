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
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void BSP_Init(void)
{
    Clock_Init();
    DWT_Init();
    BSP_LED_Init();
    BSP_RGB_Init();
    BSP_BEEP_Init();
    BSP_Key_Init();
    BSP_USART1_Init();
    BSP_DHT11_Init();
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
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((DWT->CYCCNT - start) < ticks);
}
