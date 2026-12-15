#ifndef __BSP_USART_H
#define __BSP_USART_H

#include "stm32f10x.h"

/*
 * USART1 : PA9=TX, PA10=RX, 115200-8-N-1
 * RXNE interrupt receives one char command and stores it.
 * No stm32f10x_usart.c needed (register based).
 */
void USART1_Init(void);
char USART1_GetCmd(void);   /* returns the received char, 0 if none */

#endif
