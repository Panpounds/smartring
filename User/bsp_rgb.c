#include "bsp_rgb.h"

/* 七色表：1 = 该通道点亮，0 = 熄灭（底层低电平有效，由 RGB_Set 转换） */
static const RGB_TypeDef RGB_Table[] =
{
    {1, 0, 0},   /* 0 红 */
    {0, 1, 0},   /* 1 绿 */
    {0, 0, 1},   /* 2 蓝 */
    {1, 1, 0},   /* 3 黄 = 红 + 绿 */
    {1, 0, 1},   /* 4 紫 = 红 + 蓝 */
    {0, 1, 1},   /* 5 青 = 绿 + 蓝 */
    {1, 1, 1}    /* 6 白 = 红 + 绿 + 蓝 */
};

void RGB_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 低电平点亮，所以上电先输出高电平 = 全灭 */
    GPIO_SetBits(GPIOB, GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5);
}

/* r/g/b: 1=点亮, 0=熄灭；硬件低电平有效 */
void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) GPIO_ResetBits(GPIOB, GPIO_Pin_5); else GPIO_SetBits(GPIOB, GPIO_Pin_5);
    if (g) GPIO_ResetBits(GPIOB, GPIO_Pin_0); else GPIO_SetBits(GPIOB, GPIO_Pin_0);
    if (b) GPIO_ResetBits(GPIOB, GPIO_Pin_1); else GPIO_SetBits(GPIOB, GPIO_Pin_1);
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

/* 兼容老工程 bsp_tick.c 的自动换色循环：切到下一个颜色 */
void RGB_NextColor(void)
{
    static uint8_t s_idx = 0;
    s_idx++;
    if (s_idx >= RGB_GetColorCount()) s_idx = 0;
    RGB_ShowColor(s_idx);
}
