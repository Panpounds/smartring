#include "bsp_led.h"

void LED2_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(LED2_GPIO_CLK, ENABLE);

    gpio.GPIO_Pin   = LED2_GPIO_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED2_GPIO_PORT, &gpio);

    /* ?????;???????????,???? GPIO_ResetBits */
    GPIO_SetBits(LED2_GPIO_PORT, LED2_GPIO_PIN);
}

void LED2_Toggle(void)
{
    LED2_GPIO_PORT->ODR ^= LED2_GPIO_PIN;
}
