#include "bsp_key.h"
#include "bsp_tick.h"

static void KEY_Delay_ms(uint32_t ms)
{
    uint32_t start = g_uwTick;
    while ((g_uwTick - start) < ms)
    {
    }
}

void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = KEY1_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);
}

/*
 * Return KEY_ON only once for each new press (edge detection + debounce).
 */
uint8_t KEY_Scan(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin)
{
    if (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_ON)
    {
        KEY_Delay_ms(20);
        if (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_ON)
        {
            while (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_ON)
            {
            }
            KEY_Delay_ms(20);
            return KEY_ON;
        }
    }
    return KEY_OFF;
}
