#include "bsp_usart.h"

/* APB2=72MHz, USARTDIV=72000000/(16*115200)=39.0625 -> BRR=0x0271 */
#define USART1_BRR_115200  ((uint16_t)0x0271)

/* last digit of a burst + command char handed to main (0 = none) */
static volatile char    s_last_digit = 0;
static volatile uint8_t s_has_digit  = 0;
static volatile char    s_cmd        = 0;

void USART1_Init(void)
{
    GPIO_InitTypeDef g;
    NVIC_InitTypeDef n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 -> TX, alternate push-pull */
    g.GPIO_Pin   = GPIO_Pin_9;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    /* PA10 -> RX, floating input */
    g.GPIO_Pin  = GPIO_Pin_10;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    /* 115200-8-N-1, RXNE + IDLE interrupts */
    USART1->BRR = USART1_BRR_115200;
    USART1->CR3 = 0x0000;
    USART1->CR2 = 0x0000;
    USART1->CR1 = USART_CR1_UE   | USART_CR1_TE |
                  USART_CR1_RE   | USART_CR1_RXNEIE |
                  USART_CR1_IDLEIE;

    n.NVIC_IRQChannel                   = USART1_IRQn;
    n.NVIC_IRQChannelPreemptionPriority = 0;
    n.NVIC_IRQChannelSubPriority        = 0;
    n.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&n);

    (void)USART1->SR;
    (void)USART1->DR;
}

/*=============================================================================
 * USART1 interrupt
 *   RXNE : keep overwriting s_last_digit with each digit (last one survives)
 *   IDLE : bus idle (burst finished) -> echo the last digit back AND
 *          hand it to main as the command
 *===========================================================================*/
void USART1_IRQHandler(void)
{
    uint16_t sr = USART1->SR;   /* snapshot status flags */

    if (sr & USART_SR_RXNE)
    {
        char c = (char)(USART1->DR & 0xFF);   /* read DR clears RXNE */
        if ((c >= '0') && (c <= '9'))
        {
            s_last_digit = c;    /* overwrite: only the last digit survives */
            s_has_digit  = 1;
        }
    }

    if (sr & USART_SR_IDLE)
    {
        volatile uint16_t tmp;
        tmp = USART1->SR;   /* read SR then DR to clear IDLE flag */
        tmp = USART1->DR;
        (void)tmp;

        if (s_has_digit)
        {
            /* echo exactly ONE digit (e.g. send "123" -> echo "3") */
            while (!(USART1->SR & USART_SR_TXE));
            USART1->DR = (uint16_t)s_last_digit;

            /* the same digit is also the command executed by main */
            s_cmd = s_last_digit;

            s_last_digit = 0;
            s_has_digit  = 0;
        }
    }
}

char USART1_GetCmd(void)
{
    char c;
    __disable_irq();
    c = s_cmd;
    s_cmd = 0;
    __enable_irq();
    return c;
}

/*=============================================================================
 * 发送函数（轮询 TXE）：把温度/湿度数据打印到串口助手
 *===========================================================================*/
void USART1_SendByte(uint8_t byte)
{
    while (!(USART1->SR & USART_SR_TXE));   /* 等待发送寄存器空 */
    USART1->DR = (uint16_t)byte;
}

void USART1_SendString(const char *str)
{
    if (str == (const char *)0)
    {
        return;
    }
    while (*str != '\0')
    {
        USART1_SendByte((uint8_t)(*str++));
    }
}
