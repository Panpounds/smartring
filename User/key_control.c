#include "stm32f10x.h"

/* ================= 野火指南者原理图引脚定义 ================= */
/* 按键：按下为高电平，未按下为低电平（外部下拉） */
#define KEY1_PORT        GPIOA
#define KEY1_PIN         GPIO_Pin_0
#define KEY1_CLK         RCC_APB2Periph_GPIOA
#define KEY2_PORT        GPIOC
#define KEY2_PIN         GPIO_Pin_13
#define KEY2_CLK         RCC_APB2Periph_GPIOC

/* 七色灯：PB5=R，PB0=G，PB1=B，低电平点亮 */
#define RGB_PORT         GPIOB
#define RGB_R_PIN        GPIO_Pin_5
#define RGB_G_PIN        GPIO_Pin_0
#define RGB_B_PIN        GPIO_Pin_1
#define RGB_CLK          RCC_APB2Periph_GPIOB

/* 蜂鸣器：PA8，高电平响 */
#define BEEP_PORT        GPIOA
#define BEEP_PIN         GPIO_Pin_8
#define BEEP_CLK         RCC_APB2Periph_GPIOA

/* ================= 七色灯颜色表（1=亮，0=灭，低电平有效） ================= */
typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB_Color_TypeDef;

static const RGB_Color_TypeDef RGB_Color_Table[] =
{
    {1, 0, 0},   /* 红 */
    {0, 1, 0},   /* 绿 */
    {0, 0, 1},   /* 蓝 */
    {1, 1, 0},   /* 黄 */
    {1, 0, 1},   /* 品红 */
    {0, 1, 1},   /* 青 */
    {1, 1, 1}    /* 白 */
};
#define RGB_COLOR_COUNT ((uint8_t)(sizeof(RGB_Color_Table) / sizeof(RGB_Color_Table[0])))
#define RGB_CYCLE_MS    500U

/* ================= 1ms 时基（不占用 SysTick 中断，无需改 stm32f10x_it.c） ================= */
static volatile uint32_t g_ms_tick = 0;

static void Tick_Init(void)
{
    SysTick->LOAD = (SystemCoreClock / 1000U) - 1U;
    SysTick->VAL  = 0U;
    SysTick->CTRL = 0x00000005U;   /* 使能 SysTick，不产生中断 */
}

static void Tick_Update(void)
{
    if (SysTick->CTRL & 0x00010000U)   /* COUNTFLAG，读 CTRL 会自动清零 */
    {
        g_ms_tick++;
    }
}

/* ================= 按键状态机：非阻塞消抖，返回 1 表示新的一次按下 ================= */
typedef struct
{
    uint32_t last_time;
    uint8_t  last_level;
    uint8_t  stable_level;
} KeyState_TypeDef;

static KeyState_TypeDef key1_state = {0, 0, 0};
static KeyState_TypeDef key2_state = {0, 0, 0};

static uint8_t Key_Pressed(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, KeyState_TypeDef* ks)
{
    uint8_t level = (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == 1U) ? 1U : 0U;

    if (level != ks->last_level)
    {
        ks->last_level = level;
        ks->last_time = g_ms_tick;
    }

    if ((uint32_t)(g_ms_tick - ks->last_time) >= 20U && ks->stable_level != level)
    {
        ks->stable_level = level;
        if (level == 1U)
        {
            return 1U;   /* 稳定按下沿 */
        }
    }
    return 0U;
}

/* ================= 外设初始化 ================= */
static void Hardware_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK | RGB_CLK | BEEP_CLK, ENABLE);

    /* K1、K2：浮空输入（外部已下拉） */
    GPIO_InitStructure.GPIO_Pin = KEY1_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);

    /* 七色灯：推挽输出，初始全灭 */
    GPIO_InitStructure.GPIO_Pin = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(RGB_PORT, &GPIO_InitStructure);
    GPIO_SetBits(RGB_PORT, RGB_R_PIN | RGB_G_PIN | RGB_B_PIN);

    /* 蜂鸣器：推挽输出，初始不响 */
    GPIO_InitStructure.GPIO_Pin = BEEP_PIN;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
}

static void RGB_Show(uint8_t index)
{
    RGB_Color_TypeDef c = RGB_Color_Table[index];

    if (c.r) GPIO_ResetBits(RGB_PORT, RGB_R_PIN); else GPIO_SetBits(RGB_PORT, RGB_R_PIN);
    if (c.g) GPIO_ResetBits(RGB_PORT, RGB_G_PIN); else GPIO_SetBits(RGB_PORT, RGB_G_PIN);
    if (c.b) GPIO_ResetBits(RGB_PORT, RGB_B_PIN); else GPIO_SetBits(RGB_PORT, RGB_B_PIN);
}

static void RGB_Off(void)
{
    GPIO_SetBits(RGB_PORT, RGB_R_PIN | RGB_G_PIN | RGB_B_PIN);
}

static void Beep_Set(uint8_t on)
{
    if (on)
    {
        GPIO_SetBits(BEEP_PORT, BEEP_PIN);
    }
    else
    {
        GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
    }
}

/* ================= 主程序：K1 与 K2 各自独立开关 ================= */
int main(void)
{
    uint8_t rgb_on = 0;
    uint8_t beep_on = 0;
    uint8_t color_index = 0;
    uint32_t rgb_last_tick = 0;

    Tick_Init();
    Hardware_Init();

    while (1)
    {
        Tick_Update();

        /* K1：按一次七色灯亮并循环，再按一次灭 */
        if (Key_Pressed(KEY1_PORT, KEY1_PIN, &key1_state))
        {
            rgb_on ^= 1;
            if (rgb_on)
            {
                color_index = 0;
                rgb_last_tick = g_ms_tick;
                RGB_Show(color_index);
            }
            else
            {
                RGB_Off();
            }
        }

        /* K2：按一次蜂鸣器长鸣，再按一次停 */
        if (Key_Pressed(KEY2_PORT, KEY2_PIN, &key2_state))
        {
            beep_on ^= 1;
            Beep_Set(beep_on);
        }

        /* 七色灯亮时循环换色，不影响蜂鸣器 */
        if (rgb_on && (uint32_t)(g_ms_tick - rgb_last_tick) >= RGB_CYCLE_MS)
        {
            rgb_last_tick = g_ms_tick;
            color_index++;
            if (color_index >= RGB_COLOR_COUNT)
            {
                color_index = 0;
            }
            RGB_Show(color_index);
        }
    }
}
