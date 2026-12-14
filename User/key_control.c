#include "stm32f10x.h"

/* ================= 野火指南者原理图引脚定义 ================= */
/* 按键：按下为高电平，未按下为低电平（外部下拉） */
#define KEY1_PORT        GPIOA
#define KEY1_PIN         GPIO_Pin_0
#define KEY1_CLK         RCC_APB2Periph_GPIOA
#define KEY1_GPIO_SOURCE GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE  GPIO_PinSource0
#define KEY1_EXTI_LINE   EXTI_Line0
#define KEY1_EXTI_IRQn   EXTI0_IRQn

#define KEY2_PORT        GPIOC
#define KEY2_PIN         GPIO_Pin_13
#define KEY2_CLK         RCC_APB2Periph_GPIOC
#define KEY2_GPIO_SOURCE GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE  GPIO_PinSource13
#define KEY2_EXTI_LINE   EXTI_Line13
#define KEY2_EXTI_IRQn   EXTI15_10_IRQn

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

/* 按键在中断中改写的状态标志（volatile 保证主循环可见） */
static volatile uint8_t g_rgb_on  = 0;
static volatile uint8_t g_beep_on = 0;

/* ================= 纯软件毫秒延时（不使用任何定时器） ================= */
static void SoftDelay_ms(uint16_t ms)
{
    uint16_t i, j;
    for (i = 0; i < ms; i++)
        for (j = 0; j < 7200; j++);
}

/* ================= GPIO / EXTI / NVIC 初始化 ================= */
static void Hardware_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK | RGB_CLK | BEEP_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* K1、K2：浮空输入（外部已下拉），上升沿表示按下 */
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

    /* EXTI 线映射到按键引脚 */
    GPIO_EXTILineConfig(KEY1_GPIO_SOURCE, KEY1_PIN_SOURCE);
    GPIO_EXTILineConfig(KEY2_GPIO_SOURCE, KEY2_PIN_SOURCE);

    /* K1 -> EXTI0，上升沿中断 */
    EXTI_InitStructure.EXTI_Line = KEY1_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    /* K2 -> EXTI13，上升沿中断 */
    EXTI_InitStructure.EXTI_Line = KEY2_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    /* NVIC：使能两个外部中断 */
    NVIC_InitStructure.NVIC_IRQChannel = KEY1_EXTI_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = KEY2_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);
}

/* ================= 外设控制函数 ================= */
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
    if (on) GPIO_SetBits(BEEP_PORT, BEEP_PIN);
    else    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
}

/* ================= 中断服务函数 ================= */
/* K1：PA0 -> EXTI0 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);          /* 先清挂起位 */
        EXTI->IMR &= ~KEY1_EXTI_LINE;                    /* 屏蔽本线，防止抖动期间重复进中断 */
        SoftDelay_ms(20);                                /* 软件消抖 */
        if (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) == 1) /* 确认仍按下 */
        {
            g_rgb_on ^= 1;      /* 按一次开，再按一次关 */
            if (g_rgb_on == 0)
            {
                RGB_Off();      /* 关灯在中断里立即执行，不等主循环 */
            }
        }
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);          /* 清掉抖动残留的挂起位 */
        EXTI->IMR |= KEY1_EXTI_LINE;                     /* 恢复中断 */
    }
}

/* K2：PC13 -> EXTI13，与 EXTI10~15 共用中断向量 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
        EXTI->IMR &= ~KEY2_EXTI_LINE;
        SoftDelay_ms(20);
        if (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) == 1) /* 确认仍按下 */
        {
            g_beep_on ^= 1;     /* 按一次响，再按一次停 */
            Beep_Set(g_beep_on);/* 蜂鸣器在中断里立即动作，不等主循环 */
        }
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
        EXTI->IMR |= KEY2_EXTI_LINE;
    }
}

/* ================= 主程序：只根据中断设置的标志动作 ================= */
int main(void)
{
    uint8_t color_index = 0;

    Hardware_Init();

    while (1)
    {
        if (g_rgb_on)
        {
            RGB_Show(color_index);
            SoftDelay_ms(RGB_CYCLE_MS);
            color_index++;
            if (color_index >= RGB_COLOR_COUNT)
            {
                color_index = 0;
            }
        }
        else
        {
            SoftDelay_ms(10);
        }
    }
}
