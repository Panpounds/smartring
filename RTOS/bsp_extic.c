/* =====================================================================
 * bsp_extic.c  -  K1/K2 external interrupt (PA0/EXTI0, PC13/EXTI13)
 *
 * The ISR only clears the pending bit and pushes an event into the RTOS
 * queue (deferred interrupt processing). Real work happens in key_task.
 * NVIC priority 6 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY(5),
 * which makes the ...FromISR API calls legal.
 * ===================================================================== */
#include "bsp.h"
#include "main.h"
#include "app_tasks.h"

void BSP_Key_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    /* K1 = PA0, K2 = PC13: 原理图按键按下接 3V3 -> 高电平有效、上升沿。
       CNF=10(0x8) + ODR=0 -> 内部下拉, 松开时稳定为 0, 不悬空。 */
    GPIOA->CRL &= ~((0xFU << 0));
    GPIOA->CRL |=  ((0x8U << 0));
    GPIOA->ODR &= ~KEY1_PIN;

    GPIOC->CRH &= ~((0xFU << 20));                 /* PC13 = CRH[23:20] */
    GPIOC->CRH |=  ((0x8U << 20));
    GPIOC->ODR &= ~KEY2_PIN;

    AFIO->EXTICR[0] &= ~((0xFU << 0));             /* EXTI0  <- PA0 (0000) */
    AFIO->EXTICR[3] &= ~((0xFU << 4));             /* EXTI13 <- PC13 (0010) */
    AFIO->EXTICR[3] |=  ((0x2U << 4));

    EXTI->IMR  |= (KEY1_PIN | KEY2_PIN);
    EXTI->RTSR |= (KEY1_PIN | KEY2_PIN);           /* rising edge = press */
    EXTI->FTSR &= ~(KEY1_PIN | KEY2_PIN);

    NVIC_SetPriority(EXTI0_IRQn, 6);
    NVIC_SetPriority(EXTI15_10_IRQn, 6);
    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);

    /* XPT2046 驱动文件保留但不再用于翻页; PENIRQ(PE4) 不开 EXTI4,
       避免屏线噪声误触发翻页。翻页唯一入口是 TPAD1(PA1) 电容键。 */
}

void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & KEY1_PIN) {
        EXTI->PR = KEY1_PIN;                 /* write 1 to clear */
        App_ExtiEventFromISR(EVT_KEY1);
    }
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & KEY2_PIN) {
        EXTI->PR = KEY2_PIN;
        App_ExtiEventFromISR(EVT_KEY2);
    }
}

/* Polling scan complement for the K module (returns 0 / EVT_KEY1 / EVT_KEY2) */
uint8_t BSP_KeyScan(void)
{
    if (GPIOA->IDR & KEY1_PIN) return EVT_KEY1;
    if (GPIOC->IDR & KEY2_PIN) return EVT_KEY2;
    return 0;
}

/* K1 电平查询: 高电平=按下。长按检测在任务里用 RTOS tick 采样, 不改 EXTI 配置 */
uint8_t BSP_Key1Pressed(void)
{
    return ((GPIOA->IDR & KEY1_PIN) != 0U) ? 1U : 0U;
}
