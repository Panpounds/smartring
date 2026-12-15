#include "beep.h"

static uint8_t beep_state = 0;

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_CLK, ENABLE);   /* BEEP_CLK = GPIOA(PA8)，之前误写成 GPIOB 导致不响 */

    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);

    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);   /* ???? */
}

void BEEP_Toggle(void)
{
    beep_state ^= 1;
    if (beep_state)
        GPIO_SetBits(BEEP_PORT, BEEP_PIN);     /* ? */
    else
        GPIO_ResetBits(BEEP_PORT, BEEP_PIN);   /* ? */
}
