#include "stm32f10x.h"
#include "bsp_tick.h"
#include "bsp_key.h"
#include "bsp_rgb.h"
#include "bsp_beep.h"

#define RGB_CYCLE_INTERVAL_MS  500U

/*
 * New application entry (original User/main.c is left untouched).
 *
 * K1 (PA0) : press once -> seven-color LED starts cycling,
 *            press again -> LED off.
 * K2 (PC13): press once -> buzzer sounds continuously,
 *            press again -> buzzer off.
 */
int main(void)
{
    uint8_t rgb_on = 0;
    uint8_t beep_on = 0;
    uint8_t color_index = 0;
    uint32_t rgb_last_tick = 0;

    Tick_Init();
    KEY_GPIO_Config();
    RGB_GPIO_Init();
    BEEP_Init();

    RGB_Set(0, 0, 0);

    while (1)
    {
        if (KEY_Scan(KEY1_PORT, KEY1_PIN) == KEY_ON)
        {
            rgb_on ^= 1;
            if (rgb_on)
            {
                color_index = 0;
                rgb_last_tick = Tick_Get();
                RGB_ShowColor(color_index);
            }
            else
            {
                RGB_Set(0, 0, 0);
            }
        }

        if (KEY_Scan(KEY2_PORT, KEY2_PIN) == KEY_ON)
        {
            beep_on ^= 1;
            BEEP_Set(beep_on);
        }

        if (rgb_on && (uint32_t)(Tick_Get() - rgb_last_tick) >= RGB_CYCLE_INTERVAL_MS)
        {
            rgb_last_tick = Tick_Get();
            color_index++;
            if (color_index >= RGB_GetColorCount())
            {
                color_index = 0;
            }
            RGB_ShowColor(color_index);
        }
    }
}
