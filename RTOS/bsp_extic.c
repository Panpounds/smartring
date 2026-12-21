/* =====================================================================
 * bsp_extic.c  -  K1/K2 external interrupt (PA0/EXTI0, PA1/EXTI1)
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
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN;

    GPIOA->CRL &= ~((0xFU << 0) | (0xFU << 4));
    GPIOA->CRL |=  ((0x8U << 0) | (0x8U << 4));  /* input pull-up/down */
    GPIOA->ODR |= (KEY1_PIN | KEY2_PIN);          /* pull-up, pressed to GND */

    AFIO->EXTICR[0] &= ~((0xFU << 0) | (0xFU << 4));  /* 0000 = PAx */

    EXTI->IMR  |= (KEY1_PIN | KEY2_PIN);
    EXTI->FTSR |= (KEY1_PIN | KEY2_PIN);          /* falling edge = press */
    EXTI->RTSR &= ~(KEY1_PIN | KEY2_PIN);

    NVIC_SetPriority(EXTI0_IRQn, 6);
    NVIC_SetPriority(EXTI1_IRQn, 6);
    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI1_IRQn);
}

void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & KEY1_PIN) {
        EXTI->PR = KEY1_PIN;                 /* write 1 to clear */
        App_ExtiEventFromISR(EVT_KEY1);
    }
}

void EXTI1_IRQHandler(void)
{
    if (EXTI->PR & KEY2_PIN) {
        EXTI->PR = KEY2_PIN;
        App_ExtiEventFromISR(EVT_KEY2);
    }
}

/* Polling scan complement for the K module (returns 0 / EVT_KEY1 / EVT_KEY2) */
uint8_t BSP_KeyScan(void)
{
    if (!(GPIOA->IDR & KEY1_PIN)) return EVT_KEY1;
    if (!(GPIOA->IDR & KEY2_PIN)) return EVT_KEY2;
    return 0;
}

/* K1 电平查询: 长按检测在任务里用 RTOS tick 采样, 不改 EXTI 配置 */
uint8_t BSP_Key1Pressed(void)
{
    return (!(GPIOA->IDR & KEY1_PIN)) ? 1U : 0U;
}
