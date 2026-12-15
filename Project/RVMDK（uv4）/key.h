#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/*
 * Fire "Guide" STM32F103VET6 - keys are active HIGH (press = 1), rising edge.
 *   K1 -> PA0  -> EXTI_Line0  -> EXTI0_IRQn
 *   K2 -> PC13 -> EXTI_Line13 -> EXTI15_10_IRQn   (NOTE: not EXTI1!)
 */
#define KEY1_PORT        GPIOA
#define KEY1_PIN         GPIO_Pin_0
#define KEY1_CLK         RCC_APB2Periph_GPIOA
#define KEY1_GPIO_SOURCE GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE  GPIO_PinSource0
#define KEY1_EXTI_LINE   EXTI_Line0
#define KEY1_IRQn        EXTI0_IRQn

#define KEY2_PORT        GPIOC
#define KEY2_PIN         GPIO_Pin_13
#define KEY2_CLK         RCC_APB2Periph_GPIOC
#define KEY2_GPIO_SOURCE GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE  GPIO_PinSource13
#define KEY2_EXTI_LINE   EXTI_Line13
#define KEY2_IRQn        EXTI15_10_IRQn

void KEY_Init(void);
void KEY_EXTI0_Handler(void);
void KEY_EXTI13_Handler(void);

#endif
