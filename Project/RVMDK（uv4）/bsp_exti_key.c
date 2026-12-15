#include "bsp_exti_key.h"

/*
 * EXTI_KEY1_Config:??? KEY1(PA0) ?????
 */
static void EXTI_KEY1_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* ??:?????????? AFIO ?? */
    RCC_APB2PeriphClockCmd(KEY1_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 1. GPIO ??????????,???????????? */
    GPIO_InitStructure.GPIO_Pin  = KEY1_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    /* 2. ? PA0 ???????? 0 */
    GPIO_EXTILineConfig(KEY1_PORT_SOURCE, KEY1_PIN_SOURCE);

    /* 3. EXTI ???:????????????? */
    EXTI_InitStructure.EXTI_Line    = KEY1_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    /* 4. NVIC ???:???????? */
    NVIC_InitStructure.NVIC_IRQChannel                   = KEY1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/*
 * EXTI_KEY2_Config:??? KEY2(PA1) ?????
 */
static void EXTI_KEY2_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(KEY2_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    GPIO_InitStructure.GPIO_Pin  = KEY2_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);

    GPIO_EXTILineConfig(KEY2_PORT_SOURCE, KEY2_PIN_SOURCE);

    EXTI_InitStructure.EXTI_Line    = KEY2_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel                   = KEY2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/*
 * EXTI_KEY_Config:????,???????????
 */
void EXTI_KEY_Config(void)
{
    /* ?????:1 ?????? + 3 ????? */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);

    EXTI_KEY1_Config();
    EXTI_KEY2_Config();
}
