/* ============================================================================
 * main.c  --  USART1 单字符回显（寄存器级，无 FWLib / 无数组缓冲）
 *
 * 只用一个 char 变量，没有数组/缓冲。
 * USART1 接收中断(RXNEIE) 里每收到一个字节就覆盖这个 char；
 * 空闲中断(IDLEIE) 判定一帧发完，主循环才把变量里剩下的
 * 最后一个字符回显一次。所以发 12345 只看到 5。
 * 想改成整串回显，把 bsp_usart_echo.c.bak_before_char 覆盖回来即可。
 *
 * 硬件: PA9 = USART1_TX, PA10 = USART1_RX, 115200-8-N-1
 * ============================================================================ */

#include "stm32f10x.h"

#define DEBUG_USART        USART1
#define USART1_BRR_115200  ((uint16_t)0x0271)   /* 72MHz/(16*115200) = 39.0625 */

/* 唯一的数据变量：每收到一个字节就覆盖，不保存历史 */
static volatile char g_last_char = 0;

/* 标志位（不是缓冲）：IDLE 中断置位，主循环回显一次后清零 */
static volatile uint8_t g_has_char   = 0;
static volatile uint8_t g_frame_done = 0;

/* ------------------------- USART1 初始化（寄存器级） ------------------------- */
static void USART1_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN | RCC_APB2ENR_AFIOEN;

    GPIOA->CRH &= ~((0xFU << 4) | (0xFU << 8));
    GPIOA->CRH |=  ((0xBU << 4) | (0x4U << 8));   /* PA9 复用推挽 50MHz, PA10 浮空输入 */

    DEBUG_USART->BRR = USART1_BRR_115200;
    DEBUG_USART->CR3 = 0x0000;
    DEBUG_USART->CR2 = 0x0000;
    DEBUG_USART->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE
                     | USART_CR1_RXNEIE | USART_CR1_IDLEIE;

    NVIC_SetPriority(USART1_IRQn, 5U);
    NVIC_EnableIRQ(USART1_IRQn);

    (void)DEBUG_USART->SR;      /* 清上电残留标志 */
    (void)DEBUG_USART->DR;
}

/* ------------------------------ USART1 中断 ------------------------------ */
void USART1_IRQHandler(void)
{
    uint16_t sr = DEBUG_USART->SR;

    if (sr & USART_SR_RXNE) {
        g_last_char = (char)(DEBUG_USART->DR & 0xFF);   /* 覆盖：只留最后一个 */
        g_has_char = 1U;
    }

    if (sr & USART_SR_IDLE) {
        volatile uint16_t tmp;
        tmp = DEBUG_USART->SR;      /* 读 SR 再读 DR 清 IDLE 标志 */
        tmp = DEBUG_USART->DR;
        (void)tmp;
        if (g_has_char) {
            g_frame_done = 1U;     /* 只置标志，回显交给主循环 */
        }
    }
}

/* --------------------------------- main --------------------------------- */
int main(void)
{
    USART1_Init();

    while (1) {
        if (g_frame_done) {
            g_frame_done = 0U;
            g_has_char   = 0U;

            while (!(DEBUG_USART->SR & USART_SR_TXE));
            DEBUG_USART->DR = (uint16_t)(unsigned char)g_last_char;  /* 回显一次 */
            g_last_char = 0;
        }
    }
}
