/* =====================================================================
 * bsp_dht11.c  -  DHT11 1-wire temperature / humidity sensor (PE6)
 * The bus timing is protected by taskENTER_CRITICAL() so a task switch
 * cannot corrupt the waveform; microsecond delays use the DWT counter.
 * ===================================================================== */
#include "bsp.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

void BSP_DHT11_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPEEN;
    GPIOE->CRL &= ~(0xFU << 24);
    GPIOE->CRL |=  (0x1U << 24);      /* push-pull output, 10MHz */
    GPIOE->ODR |= DHT11_PIN;         /* idle high */
}

static void DHT11_ModeOut(void)
{
    GPIOE->CRL &= ~(0xFU << 24);
    GPIOE->CRL |=  (0x1U << 24);
}

static void DHT11_ModeIn(void)
{
    GPIOE->CRL &= ~(0xFU << 24);
    GPIOE->CRL |=  (0x4U << 24);      /* floating input, external pull-up */
}

static uint8_t DHT11_ReadByte(void)
{
    uint8_t v = 0;
    uint32_t guard;

    for (int i = 0; i < 8; i++) {
        /* 每个等待都加超时。读 DHT11 时中断是关的, 万一传感器断线,
           无限 while 会把整个 RTOS 卡死; 超时返回 0 会让校验失败 -> OK 变 ERR。 */
        guard = 0U;
        while (!(GPIOE->IDR & DHT11_PIN)) {  /* wait 50us low preamble */
            if (++guard > 200000UL) return 0U;
        }
        DWT_DelayUs(40);                     /* 26us = 0, 70us = 1 */
        if (GPIOE->IDR & DHT11_PIN) v |= (1U << (7 - i));
        guard = 0U;
        while (GPIOE->IDR & DHT11_PIN) {     /* wait end of high level */
            if (++guard > 200000UL) break;
        }
    }
    return v;
}

int DHT11_Read(DHT11_Data_t *out)
{
    uint8_t buf[5] = {0};
    uint32_t timeout;

    taskENTER_CRITICAL();

    DHT11_ModeOut();
    GPIOE->ODR &= ~DHT11_PIN;
    DWT_DelayUs(20000);                      /* start: low >= 18ms */
    GPIOE->ODR |=  DHT11_PIN;
    DWT_DelayUs(30);
    DHT11_ModeIn();

    timeout = 0;
    while (GPIOE->IDR & DHT11_PIN) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }
    timeout = 0;
    while (!(GPIOE->IDR & DHT11_PIN)) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }
    timeout = 0;
    while (GPIOE->IDR & DHT11_PIN) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }

    for (int i = 0; i < 5; i++) buf[i] = DHT11_ReadByte();

    DHT11_ModeOut();
    GPIOE->ODR |= DHT11_PIN;                 /* release bus */
    taskEXIT_CRITICAL();

    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4]) return -2;

    out->humi_int = buf[0];
    out->humi_dec = buf[1];
    out->temp_int = buf[2];
    out->temp_dec = buf[3];
    return 0;
}
