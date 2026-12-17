/* =====================================================================
 * bsp_beep.c  -  active buzzer (PB8, high level = on)
 * ===================================================================== */
#include "bsp.h"
#include "main.h"

void BSP_BEEP_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    GPIOB->CRH &= ~(0xFU << 0);
    GPIOB->CRH |=  (0x1U << 0);        /* push-pull output, 10MHz */
    GPIOB->BRR = BEEP_PIN;             /* off */
}

/* BSRR/BRR 原子操作：与同端口的 RGB、DHT11 并发时不丢位 */
void BEEP_On(void)     { GPIOB->BSRR = BEEP_PIN; }
void BEEP_Off(void)    { GPIOB->BRR  = BEEP_PIN; }
void BEEP_Toggle(void) { GPIOB->ODR ^= BEEP_PIN; }
