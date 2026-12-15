#include "stm32f10x.h"
#include "beep.h"
#include "key.h"
#include "bsp_tick.h"      /* 1ms 心跳中断：用于灯自动循环 */

/* rgb.c 中实现的 RGB 初始化 */
extern void RGB_Init(void);

int main(void)
{
    RGB_Init();          /* RGB 灯初始化 */
    BEEP_Init();         /* 蜂鸣器初始化 */
    KEY_Init();          /* K1/K2 外部中断（手动换色/蜂鸣器） */
    Tick_Init();         /* 启动 1ms 心跳中断 —— 灯自动循环靠它 */

    while (1)
    {
        /* 所有事情都在中断里完成，主循环空闲 */
    }
}
