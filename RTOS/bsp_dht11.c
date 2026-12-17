/* =====================================================================
 * bsp_dht11.c  -  DHT11 1-wire temperature / humidity sensor (PB0)
 * The bus timing is protected by taskENTER_CRITICAL() so a task switch
 * cannot corrupt the waveform; microsecond delays use the DWT counter.
 * ===================================================================== */
#include "bsp.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

void BSP_DHT11_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    GPIOB->CRL &= ~(0xFU << 0);
    GPIOB->CRL |=  (0x1U << 0);      /* push-pull output, 10MHz */
    GPIOB->ODR |= DHT11_PIN;         /* idle high */
}

static void DHT11_ModeOut(void)
{
    GPIOB->CRL &= ~(0xFU << 0);
    GPIOB->CRL |=  (0x1U << 0);
}

static void DHT11_ModeIn(void)
{
    GPIOB->CRL &= ~(0xFU << 0);
    GPIOB->CRL |=  (0x4U << 0);      /* floating input, external pull-up */
}

static uint8_t DHT11_ReadByte(void)
{
    uint8_t v = 0;
    for (int i = 0; i < 8; i++) {
        while (!(GPIOB->IDR & DHT11_PIN));    /* wait 50us low preamble */
        DWT_DelayUs(40);                     /* 26us = 0, 70us = 1 */
        if (GPIOB->IDR & DHT11_PIN) v |= (1U << (7 - i));
        while (GPIOB->IDR & DHT11_PIN);       /* wait end of high level */
    }
    return v;
}

int DHT11_Read(DHT11_Data_t *out)
{
    uint8_t buf[5] = {0};
    uint32_t timeout;

    taskENTER_CRITICAL();

    DHT11_ModeOut();
    GPIOB->ODR &= ~DHT11_PIN;
    DWT_DelayUs(20000);                      /* start: low >= 18ms */
    GPIOB->ODR |=  DHT11_PIN;
    DWT_DelayUs(30);
    DHT11_ModeIn();

    timeout = 0;
    while (GPIOB->IDR & DHT11_PIN) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }
    timeout = 0;
    while (!(GPIOB->IDR & DHT11_PIN)) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }
    timeout = 0;
    while (GPIOB->IDR & DHT11_PIN) {
        if (++timeout > 10000) { taskEXIT_CRITICAL(); return -1; }
        DWT_DelayUs(1);
    }

    for (int i = 0; i < 5; i++) buf[i] = DHT11_ReadByte();

    DHT11_ModeOut();
    GPIOB->ODR |= DHT11_PIN;                 /* release bus */
    taskEXIT_CRITICAL();

    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4]) return -2;

    out->humi_int = buf[0];
    out->humi_dec = buf[1];
    out->temp_int = buf[2];
    out->temp_dec = buf[3];
    return 0;
}
