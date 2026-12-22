/* =====================================================================
 * bsp_beep.c  -  active buzzer (PA8, high level = on)
 * ===================================================================== */
#include "bsp.h"
#include "main.h"

void BSP_BEEP_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    GPIOA->CRH &= ~(0xFU << 0);
    GPIOA->CRH |=  (0x1U << 0);        /* push-pull output, 10MHz */
    GPIOA->ODR &= ~BEEP_PIN;           /* off */
}

void BEEP_On(void)     { GPIOA->ODR |=  BEEP_PIN; }
void BEEP_Off(void)    { GPIOA->ODR &= ~BEEP_PIN; }
void BEEP_Toggle(void) { GPIOA->ODR ^=  BEEP_PIN; }
