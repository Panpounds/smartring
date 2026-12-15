/**
 * key.c —— 【按键模块】只负责"检测按键并上报"
 * ---------------------------------------------------------------------------
 * 职责边界：
 *   只做 EXTI0(K1/PA0)、EXTI15_10(K2/PC13) 的初始化、中断入口和消抖；
 *   检测到按键后调用 app.h 里的 App_Key1Handler / App_Key2Handler 上报事件，
 *   不再直接改 g_rgb_loop_en、不再直接调 RGB_NextColor / BEEP_Toggle。
 *   灯怎么循环、蜂鸣器怎么响，由 main.c 调度层决定。
 *
 * 消抖也改用 SysTick：用 Tick_Get() 的时间差做 20ms 非阻塞消抖，
 * 去掉原来的 for(i=0;i<10000;i++) __NOP() 空循环延时（不精准且白占 CPU）。
 * ---------------------------------------------------------------------------
 * 引用：key.h -> stm32f10x.h
 *       app.h（应用接口，声明上报函数）
 *       bsp_tick.h（Tick_Get 时基）
 */
#include "key.h"
#include "app.h"
#include "bsp_tick.h"

#define KEY_DEBOUNCE_MS   20u

static volatile uint32_t s_last_key_tick = 0;

/* 基于 SysTick 时基的非阻塞消抖：距上次有效按键不足 20ms 则忽略 */
static uint8_t KEY_Debounce(void)
{
    uint32_t now = Tick_Get();

    if ((uint32_t)(now - s_last_key_tick) < KEY_DEBOUNCE_MS)
    {
        return 0;
    }
    s_last_key_tick = now;
    return 1;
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

/* K1 中断处理：只上报，不碰 LED 模块 */
void KEY_EXTI0_Handler(void)
{
    if (KEY_Debounce())
    {
        App_Key1Handler();
    }
}

/* K2 中断处理：只上报，不碰蜂鸣器模块 */
void KEY_EXTI13_Handler(void)
{
    if (KEY_Debounce())
    {
        App_Key2Handler();
    }
}

/* ===== 中断服务函数：入口在启动文件向量表中 ===== */

void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);
        KEY_EXTI0_Handler();
    }
}

/* PC13 属于 EXTI13，中断入口是 EXTI15_10_IRQHandler，不是 EXTI1_IRQHandler */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
        KEY_EXTI13_Handler();
    }
}
