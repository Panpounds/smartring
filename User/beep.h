#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/* Fire "Guide" STM32F103VET6: buzzer on PA8, active HIGH (1 = ON). */
#define BEEP_PORT   GPIOA
#define BEEP_PIN    GPIO_Pin_8
#define BEEP_CLK    RCC_APB2Periph_GPIOA
#define BEEP_ON     Bit_SET
#define BEEP_OFF    Bit_RESET

void BEEP_Init(void);
void BEEP_Toggle(void);

#endif
