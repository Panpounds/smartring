#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/*
 * Fire "Guide" (STM32F103VET6) board:
 *   K1 -> PA0, active HIGH (external pulldown, press = 1)
 *   K2 -> PC13, active HIGH
 */
#define KEY1_PORT   GPIOA
#define KEY1_PIN    GPIO_Pin_0
#define KEY1_CLK    RCC_APB2Periph_GPIOA

#define KEY2_PORT   GPIOC
#define KEY2_PIN    GPIO_Pin_13
#define KEY2_CLK    RCC_APB2Periph_GPIOC

#define KEY_ON      1
#define KEY_OFF     0

void KEY_GPIO_Config(void);
uint8_t KEY_Scan(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);

#endif /* __BSP_KEY_H */
