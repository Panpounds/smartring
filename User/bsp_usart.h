#ifndef __BSP_USART_H
#define __BSP_USART_H

#include "stm32f10x.h"

/*
 * USART1 : PA9=TX, PA10=RX, 115200-8-N-1（经 CH340 转 USB 到串口助手）
 * 接收：RXNE/IDLE 中断收数字命令，交 main 处理
 * 发送：轮询 TXE 发送字节 / 字符串（用于把温度打印到串口助手）
 * 说明：寄存器方式实现，无需 stm32f10x_usart.c
 */
void USART1_Init(void);
char USART1_GetCmd(void);             /* 返回接收到的命令字符，0=无 */

void USART1_SendByte(uint8_t byte);   /* 发送一个字节 */
void USART1_SendString(const char *str); /* 发送以 '\0' 结尾的字符串 */

#endif
