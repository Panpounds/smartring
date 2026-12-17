/* =====================================================================
 * bsp_usart.c  -  USART1 (PA9/PA10, 115200), RX interrupt -> RTOS queue
 * ===================================================================== */
#include "bsp.h"
#include "main.h"
#include "app_tasks.h"

void BSP_USART1_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;

    GPIOA->CRH &= ~((0xFU << 4) | (0xFU << 8));
    GPIOA->CRH |=  ((0xBU << 4) | (0x4U << 8));  /* PA9 AF push-pull, PA10 float input */

    USART1->BRR = 72000000UL / 115200UL;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    NVIC_SetPriority(USART1_IRQn, 6);
    NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_Putc(int ch)
{
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = (uint16_t)(unsigned char)ch;
}

void USART1_Puts(const char *s)
{
    while (*s) USART1_Putc(*s++);
}

/* 改名：真正的 USART1_IRQHandler 由单文件版 main.c 提供（含回显+TXE 中断），
 * 这里只保留框架实现，避免 L6200E 重复定义；USART1_Putc/Puts 仍供 Log() 使用。 */
void BSP_USART1_IRQHandler(void)
{
    if (USART1->SR & USART_SR_RXNE) {
        uint8_t ch = (uint8_t)(USART1->DR & 0xFFU);
        App_SerialRxFromISR(ch);
    }
}
