#ifndef __USART_H
#define __USART_H

#include "bsp.h"

#define USART1_BAUDRATE  115200U

void USART1_Init(void);
void USART1_Printf(const char *fmt, ...);

#endif /* __USART_H */
