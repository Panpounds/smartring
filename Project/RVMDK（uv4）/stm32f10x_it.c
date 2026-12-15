#include "stm32f10x_it.h"
#include "bsp_exti_key.h"
#include "bsp_led.h"
#include "bsp_beep.h"

/*
 * EXTI0_IRQHandler:KEY1(PA0) ????
 * ??:?? LED ??
 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        LED_TOGGLE();

        /* ??????????????????,????????? */
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);
    }
}

/*
 * EXTI1_IRQHandler:KEY2(PA1) ????
 * ??:???????(? / ?)
 */
void EXTI1_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        BEEP_TOGGLE();

        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
    }
}
