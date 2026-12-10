#ifndef __BSP_TICK_H
#define __BSP_TICK_H

#include "stm32f10x.h"

extern volatile uint32_t g_uwTick;

void Tick_Init(void);
uint32_t Tick_Get(void);

#endif /* __BSP_TICK_H */
