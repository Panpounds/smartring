#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "stm32f10x.h"

/*
 * Buzzer is connected to PA8, active high.
 * Adapted from pan/fengmingqi, simplified to continuous ON/OFF control.
 */
void BEEP_Init(void);
void BEEP_Set(uint8_t on);
void BEEP_Toggle(void);   /* 兼容老工程按键翻转逻辑 */

#endif
