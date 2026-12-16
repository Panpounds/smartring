#include "usart.h"
#include <stdarg.h>

static UART_HandleTypeDef huart1;

/*
 * USART1 底层初始化：TX=PA9, RX=PA10
 * 若使用 CubeMX 生成的工程，且已经生成了 HAL_UART_MspInit，
 * 请删除本文件里的这个函数，避免重复定义。
 */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        GPIO_InitTypeDef gpio = {0};

        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_USART1_CLK_ENABLE();

        gpio.Pin   = GPIO_PIN_9 | GPIO_PIN_10;
        gpio.Mode  = GPIO_MODE_AF_PP;
        gpio.Pull  = GPIO_NOPULL;
        gpio.Speed = GPIO_SPEED_FREQ_HIGH;
#if defined(GPIO_AF7_USART1)
        gpio.Alternate = GPIO_AF7_USART1;   /* F4/F7 等系列需要；F1 没有该字段，自动跳过 */
#endif
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

void USART1_Init(void)
{
    huart1.Instance        = USART1;
    huart1.Init.BaudRate   = USART1_BAUDRATE;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits   = UART_STOPBITS_1;
    huart1.Init.Parity     = UART_PARITY_NONE;
    huart1.Init.Mode       = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl  = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
        while (1) { }
    }
}

/* 简化版 printf，直接发到 USART1，不依赖重定向 fputc */
void USART1_Printf(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (len > 0)
    {
    if (len > (int)sizeof(buf) - 1)
    {
        len = (int)sizeof(buf) - 1;
    }
        HAL_UART_Transmit(&huart1, (uint8_t *)buf, (uint16_t)len, HAL_MAX_DELAY);
    }
}
