/* =====================================================================
 * bsp_led.c  -  on-board LED (PC13, low level = on)
 * ===================================================================== */
#include "bsp.h"
#include "main.h"

void BSP_LED_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
    GPIOC->CRH &= ~(0xFU << (4 * 5));
    GPIOC->CRH |=  (0x1U << (4 * 5));   /* push-pull output, 10MHz */
    GPIOC->ODR |= LED_PIN;              /* off */
}

void LED_On(void)     { GPIOC->ODR &= ~LED_PIN; }
void LED_Off(void)    { GPIOC->ODR |=  LED_PIN; }
void LED_Toggle(void) { GPIOC->ODR ^=  LED_PIN; }
