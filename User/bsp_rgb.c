#include "bsp_rgb.h"

/* 1 = on, 0 = off (active low) */
static const RGB_TypeDef RGB_Table[] =
{
    {1, 0, 0},   /* red */
    {0, 1, 0},   /* green */
    {0, 0, 1},   /* blue */
    {1, 1, 0},   /* yellow */
    {1, 0, 1},   /* magenta */
    {0, 1, 1},   /* cyan */
    {1, 1, 1}    /* white */
};

void RGB_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* all LEDs off */
    GPIO_SetBits(GPIOB, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5);
}

void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) GPIO_ResetBits(GPIOB, GPIO_Pin_5);
    else   GPIO_SetBits(GPIOB, GPIO_Pin_5);

    if (g) GPIO_ResetBits(GPIOB, GPIO_Pin_0);
    else   GPIO_SetBits(GPIOB, GPIO_Pin_0);

    if (b) GPIO_ResetBits(GPIOB, GPIO_Pin_1);
    else   GPIO_SetBits(GPIOB, GPIO_Pin_1);
}

void RGB_ShowColor(uint8_t index)
{
    if (index >= RGB_GetColorCount())
    {
        return;
    }
    RGB_Set(RGB_Table[index].r, RGB_Table[index].g, RGB_Table[index].b);
}

uint8_t RGB_GetColorCount(void)
{
    return (uint8_t)(sizeof(RGB_Table) / sizeof(RGB_Table[0]));
}
