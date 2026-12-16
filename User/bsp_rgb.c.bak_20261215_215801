#include "stm32f10x.h"

/* RGB ????,??????? */
#define RGB_R_PORT   GPIOB
#define RGB_R_PIN    GPIO_Pin_0
#define RGB_G_PORT   GPIOB
#define RGB_G_PIN    GPIO_Pin_1
#define RGB_B_PORT   GPIOB
#define RGB_B_PIN    GPIO_Pin_5

/* ?? RGB:??????????,? SET/RESET ????? */
#define RGB_ON       Bit_RESET
#define RGB_OFF      Bit_SET

/* ???:??? R G B,1=???? */
static const uint8_t color_table[][3] = {
    {0, 0, 0},   /* ? */
    {1, 0, 0},   /* ? */
    {0, 1, 0},   /* ? */
    {0, 0, 1},   /* ? */
    {1, 1, 0},   /* ? */
    {0, 1, 1},   /* ? */
    {1, 0, 1},   /* ? */
    {1, 1, 1}    /* ? */
};
#define COLOR_COUNT  (sizeof(color_table) / sizeof(color_table[0]))

static uint8_t color_idx = 0;

/* ?????:state ? RGB_ON/RGB_OFF */
static void RGB_WritePin(GPIO_TypeDef* port, uint16_t pin, uint8_t state)
{
    if (state == RGB_ON)
        GPIO_ResetBits(port, pin);
    else
        GPIO_SetBits(port, pin);
}

static void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    RGB_WritePin(RGB_R_PORT, RGB_R_PIN, r ? RGB_ON : RGB_OFF);
    RGB_WritePin(RGB_G_PORT, RGB_G_PIN, g ? RGB_ON : RGB_OFF);
    RGB_WritePin(RGB_B_PORT, RGB_B_PIN, b ? RGB_ON : RGB_OFF);
}

void RGB_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    RGB_Set(0, 0, 0);   /* ???? */
}

/* ???? K1 ????????,?? */
void RGB_NextColor(void)
{
    color_idx++;
    if (color_idx >= COLOR_COUNT)
        color_idx = 0;

    RGB_Set(color_table[color_idx][0],
            color_table[color_idx][1],
            color_table[color_idx][2]);
}
