#include "stm32f10x.h"
#include "bsp_rgb.h"
#include "bsp_beep.h"
#include "bsp_tick.h"
#include "bsp_usart.h"

/*=============================================================================
 * main.c  --  Host (PC serial) control of RGB LED and buzzer
 *
 * Send a string of digits, e.g. "123" -> MCU echoes the LAST digit "3"
 * and runs command '3'; send "5" -> echoes "5" and turns beep on.
 *
 * Command table (digits, 115200):
 *   '0' -> all off (RGB off + beep off)
 *   '1' -> RED on
 *   '2' -> GREEN on
 *   '3' -> YELLOW on (red + green)
 *   '4' -> BLUE on
 *   '5' -> BEEP on
 *   '6' -> BEEP off
 *   '7' -> RGB auto cycle (7 colors, 500ms each, timed by SysTick)
 *
 * Modules:
 *   bsp_usart.c : USART1 RXNE+IDLE interrupt (echo last digit + command)
 *   bsp_rgb.c   : seven-color LED drive (PB5/PB0/PB1)
 *   bsp_beep.c  : buzzer drive (PA8)
 *   bsp_tick.c  : SysTick 1ms time base (replaces inaccurate for-loop delay)
 *===========================================================================*/

static uint8_t  s_cycle      = 0;   /* RGB auto-cycle enable */
static uint8_t  s_color_idx  = 0;   /* current color index in cycle */
static uint32_t s_last_cycle = 0;   /* last color-change time (ms) */

/*---------------- command interpreter ----------------*/
static void Handle_Cmd(char c)
{
    switch (c)
    {
        case '0':                       /* all off */
            s_cycle = 0;
            RGB_Set(0, 0, 0);           /* all LEDs off (active low) */
            BEEP_Set(0);
            break;
        case '1':                       /* red */
            s_cycle = 0; RGB_ShowColor(0); break;
        case '2':                       /* green */
            s_cycle = 0; RGB_ShowColor(1); break;
        case '3':                       /* yellow = red + green */
            s_cycle = 0; RGB_ShowColor(3); break;
        case '4':                       /* blue */
            s_cycle = 0; RGB_ShowColor(2); break;
        case '5':                       /* beep on */
            BEEP_Set(1); break;
        case '6':                       /* beep off */
            BEEP_Set(0); break;
        case '7':                       /* RGB auto cycle */
            s_cycle = 1;
            s_color_idx = 0;
            s_last_cycle = Tick_Get();
            RGB_ShowColor(0);
            break;
        default:
            break;
    }
}

/*---------------- main ----------------*/
int main(void)
{
    RGB_GPIO_Init();
    BEEP_Init();
    Tick_Init();        /* SysTick 1ms time base */
    USART1_Init();      /* USART1 RXNE + IDLE interrupt */

    while (1)
    {
        char c = USART1_GetCmd();
        if (c)
        {
            Handle_Cmd(c);
        }

        /* 7-color cycle timed by SysTick clock (500ms per color) */
        if (s_cycle && (uint32_t)(Tick_Get() - s_last_cycle) >= 500)
        {
            s_last_cycle = Tick_Get();
            RGB_ShowColor(s_color_idx++);
            if (s_color_idx >= RGB_GetColorCount()) s_color_idx = 0;
        }
    }
}
