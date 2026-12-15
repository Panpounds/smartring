#include "key.h"
#include "beep.h"

/* 在 bsp_rgb.c 中实现 */
extern void RGB_NextColor(void);

/* 在 bsp_tick.c 中实现：灯循环播放开关（K1 控制） */
extern volatile uint8_t g_rgb_loop_en;

/* 软件延时消抖（不用定时器，纯循环） */
static void KEY_Debounce(void)
{
    volatile uint32_t i;
    for (i = 0; i < 10000; i++) { __NOP(); }
}

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 外部中断必须开 AFIO 时钟；同时开两个按键端口时钟 */
    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* K1(PA0)、K2(PC13)：内部下拉输入，未按键为低，按下接高 -> 上升沿 */
    GPIO_InitStructure.GPIO_Pin   = KEY1_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);

    /* 引脚连接到对应外部中断线 */
    GPIO_EXTILineConfig(KEY1_GPIO_SOURCE, KEY1_PIN_SOURCE);
    GPIO_EXTILineConfig(KEY2_GPIO_SOURCE, KEY2_PIN_SOURCE);

    /* EXTI0(PA0) 与 EXTI13(PC13)，上升沿触发 */
    EXTI_InitStructure.EXTI_Line    = KEY1_EXTI_LINE | KEY2_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);

    /* K1 -> EXTI0 */
    NVIC_InitStructure.NVIC_IRQChannel                   = KEY1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* K2 -> EXTI15_10 (PC13 属于 EXTI13) */
    NVIC_InitStructure.NVIC_IRQChannel                   = KEY2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 2;
    NVIC_Init(&NVIC_InitStructure);
}

/* K1 中断处理：打开灯的循环播放 */
void KEY_EXTI0_Handler(void)
{
    KEY_Debounce();
    g_rgb_loop_en = 1;   /* 打开循环开关 -> 灯开始自动循环 */
    RGB_NextColor();     /* 立即换一次色，按键马上有反馈 */
}

/* K2 中断处理：蜂鸣器 响/停 翻转 */
void KEY_EXTI13_Handler(void)
{
    KEY_Debounce();
    BEEP_Toggle();
}

/* ===== 中断服务函数：入口在启动文件向量表中 ===== */

/* EXTI0 -> K1(PA0) -> RGB 换色 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);
        KEY_EXTI0_Handler();
    }
}

/* EXTI15_10 -> K2(PC13/EXTI13) -> 蜂鸣器翻转
 * 注意：PC13 属于 EXTI13，中断函数是 EXTI15_10_IRQHandler，不是 EXTI1_IRQHandler */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
        KEY_EXTI13_Handler();
    }
}
