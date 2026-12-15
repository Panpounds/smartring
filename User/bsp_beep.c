#include "bsp_beep.h"

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_8;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_ResetBits(GPIOA, GPIO_Pin_8);   /* 上电默认不响 */
}

void BEEP_Set(uint8_t on)
{
    if (on)
    {
        GPIO_SetBits(GPIOA, GPIO_Pin_8);    /* 高电平响 */
    }
    else
    {
        GPIO_ResetBits(GPIOA, GPIO_Pin_8);  /* 低电平停 */
    }
}

/* 兼容老工程 key.c 的按键翻转逻辑：响/停翻转 */
void BEEP_Toggle(void)
{
    static uint8_t s_state = 0;
    s_state ^= 1;
    BEEP_Set(s_state);
}
