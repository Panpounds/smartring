#include "bsp_beep.h"

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_ResetBits(GPIOA, GPIO_Pin_8);
}

void BEEP_Set(uint8_t on)
{
    if (on)
    {
        GPIO_SetBits(GPIOA, GPIO_Pin_8);
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_8);
    }
}
