/* =====================================================================
 * bsp_tpad.c - 板载电容触摸按键 TPAD1 (PA1 / TIM5_CH2 输入捕获)
 *
 * 野火 TPAD 经典做法: 先把 PA1 拉低放电, 再切成浮空输入由 R20 充电,
 * TIM5_CH2 捕获上升沿时的计数值。手指按下电容变大 -> 充电变慢 -> 值变大。
 * 只在任务上下文轮询, 不使用中断, 不改动其它任务的中断结构。
 * ===================================================================== */
#include "bsp_tpad.h"

static uint16_t s_base = TPAD_DEFAULT_VAL;

/* 约 1us @72MHz 的短延时, 只用于电容放电时序 */
static void TPAD_DelayUS(volatile uint32_t n)
{
    while (n--) {
        volatile uint8_t uc = 12U;
        while (uc--) { }
    }
}

/* 放电: PA1 推挽输出低, 清 TIM5 计数与捕获标志, 再切回浮空输入充电 */
static void TPAD_Reset(void)
{
    TPAD_GPIO_PORT->CRL &= ~((uint32_t)0xFUL << 4);   /* PA1 = CRL[7:4] */
    TPAD_GPIO_PORT->CRL |=  ((uint32_t)0x3UL << 4);   /* 推挽输出 50MHz */
    TPAD_GPIO_PORT->BRR  = (uint32_t)TPAD_GPIO_PIN;   /* 输出低, 放电 */
    TPAD_DelayUS(20);

    TIM5->CNT = 0U;
    TIM5->SR  = 0U;

    TPAD_GPIO_PORT->CRL &= ~((uint32_t)0xFUL << 4);
    TPAD_GPIO_PORT->CRL |=  ((uint32_t)0x4UL << 4);   /* 浮空输入, 开始充电 */
}

uint16_t TPAD_GetVal(void)
{
    TPAD_Reset();
    /* 等上升沿捕获; TIM5 计数接近溢出则放弃本次, 防止死等 */
    while ((TIM5->SR & TIM_SR_CC2IF) == 0U) {
        if (TIM5->CNT >= (uint16_t)(TPAD_TIM_ARR - 16U)) break;
    }
    return (uint16_t)TIM5->CCR2;
}

uint16_t TPAD_GetBase(void)
{
    return s_base;
}

/* 5 次采样取中位数作为空载基准 */
static uint16_t TPAD_Calibrate(void)
{
    uint16_t v[5], t;
    uint8_t i, j;

    for (i = 0U; i < 5U; i++) {
        v[i] = TPAD_GetVal();
        TPAD_DelayUS(200);
    }
    for (i = 0U; i < 4U; i++) {
        for (j = i + 1U; j < 5U; j++) {
            if (v[i] > v[j]) { t = v[i]; v[i] = v[j]; v[j] = t; }
        }
    }
    return v[2];
}

void TPAD_Init(void)
{
    RCC_APB2PeriphClockCmd(TPAD_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM5, ENABLE);

    /* PA1 浮空输入 (TPAD_Reset 会在放电时临时切成推挽输出) */
    TPAD_GPIO_PORT->CRL &= ~((uint32_t)0xFUL << 4);
    TPAD_GPIO_PORT->CRL |=  ((uint32_t)0x4UL << 4);

    TIM5->CR1   = 0U;
    TIM5->PSC   = TPAD_TIM_PSC;
    TIM5->ARR   = TPAD_TIM_ARR;
    TIM5->CCMR1 &= ~((uint32_t)0xFFUL << 8);          /* CH2 位清零 */
    TIM5->CCMR1 |=  ((uint32_t)0x1UL << 8);           /* CC2S=01: IC2 -> TI2 */
    TIM5->CCMR1 |=  ((uint32_t)TPAD_IC_FILTER << 12); /* IC2F */
    TIM5->CCER  &= ~((uint32_t)0x1UL << 5);           /* CC2P=0 上升沿 */
    TIM5->CCER  |=  ((uint32_t)0x1UL << 4);           /* CC2E=1 */
    TIM5->SR     = 0U;
    TIM5->CR1   |=  ((uint32_t)0x1UL << 0);           /* CEN */

    s_base = TPAD_Calibrate();
    if (s_base < TPAD_BASE_MIN || s_base > TPAD_BASE_MAX) {
        s_base = TPAD_DEFAULT_VAL;                     /* 异常回退 */
    }
}

/* 二次确认去抖 + 锁存: 一次按压只返回一次 1 */
uint8_t TPAD_Scan(void)
{
    static uint8_t s_latched = 0U;
    static uint8_t s_confirm = 0U;
    uint16_t v = TPAD_GetVal();

    if (v > (uint16_t)(s_base + TPAD_PRESS_DELTA)) {
        if (s_confirm < TPAD_CONFIRM_CNT) s_confirm++;
        if (s_confirm >= TPAD_CONFIRM_CNT && !s_latched) {
            s_latched = 1U;
            return 1U;
        }
        return 0U;
    }

    s_confirm = 0U;
    /* 回落到松手门限以下才解锁, 防止临界值反复触发 */
    if (v < (uint16_t)(s_base + TPAD_RELEASE_DELTA)) s_latched = 0U;
    return 0U;
}
