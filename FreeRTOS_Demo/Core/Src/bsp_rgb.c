/* =====================================================================
 * bsp_rgb.c  -  七色灯驱动（外接共阳极 RGB，低电平点亮）
 *
 * 红 绿 蓝 黄 紫 青 白 = 三路 GPIO 的 7 种组合。
 * 用 BSRR / BRR 原子置位、清零，避免多任务并发改 ODR 时丢位
 * （RGB 与蜂鸣器、DHT11 同在 GPIOB，这一点很重要）。
 * ===================================================================== */
#include "bsp.h"
#include "main.h"

/* 七色表：1 = 该通道点亮，0 = 熄灭 */
static const struct {
    uint8_t r, g, b;
} s_rgbTable[RGB_COLOR_COUNT] =
{
    {1, 0, 0},   /* 0 红 */
    {0, 1, 0},   /* 1 绿 */
    {0, 0, 1},   /* 2 蓝 */
    {1, 1, 0},   /* 3 黄 = 红 + 绿 */
    {1, 0, 1},   /* 4 紫 = 红 + 蓝 */
    {0, 1, 1},   /* 5 青 = 绿 + 蓝 */
    {1, 1, 1}    /* 6 白 = 红 + 绿 + 蓝 */
};

void BSP_RGB_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

    /* PB1 / PB5 / PB6 都在 CRL：推挽输出 10MHz (0x1) */
    GPIOB->CRL &= ~((0xFU << (4 * 1)) | (0xFU << (4 * 5)) | (0xFU << (4 * 6)));
    GPIOB->CRL |=  ((0x1U << (4 * 1)) | (0x1U << (4 * 5)) | (0x1U << (4 * 6)));

    GPIOB->BSRR = RGB_ALL_PINS;    /* 共阳极：输出高 = 全灭 */
}

void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    if (r) GPIOB->BRR  = RGB_R_PIN; else GPIOB->BSRR = RGB_R_PIN;
    if (g) GPIOB->BRR  = RGB_G_PIN; else GPIOB->BSRR = RGB_G_PIN;
    if (b) GPIOB->BRR  = RGB_B_PIN; else GPIOB->BSRR = RGB_B_PIN;
}

void RGB_ShowColor(uint8_t index)
{
    if (index >= RGB_COLOR_COUNT) return;
    RGB_Set(s_rgbTable[index].r, s_rgbTable[index].g, s_rgbTable[index].b);
}

void RGB_Off(void)
{
    GPIOB->BSRR = RGB_ALL_PINS;
}

uint8_t RGB_GetColorCount(void)
{
    return (uint8_t)RGB_COLOR_COUNT;
}
