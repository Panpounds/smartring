/**
 * bsp_led.h —— 【LED2 模块】板上第二路普通 LED，与七色灯(RGB)是两码事
 * ---------------------------------------------------------------------------
 * 之前这个文件只声明了 LED2_Init / LED2_Toggle，却没定义 bsp_led.c 里用到的
 * LED2_GPIO_PORT / LED2_GPIO_CLK / LED2_GPIO_PIN 三个宏，导致编译报 5 个
 * "identifier ... is undefined"。这里补齐宏定义（引脚不对只改这一处即可）。
 *
 * 注意：七色灯在 bsp_rgb.h（PB5/PB0/PB1），蜂鸣器在 bsp_beep.h（PA8），
 *       不要在这个文件里重复定义它们。
 * ---------------------------------------------------------------------------
 * 引用：stm32f10x.h
 */
#ifndef BSP_LED_H
#define BSP_LED_H

#include "stm32f10x.h"

/* LED2 硬件连接：GPIOC.3，推挽输出，高电平灭（与 bsp_led.c 里 GPIO_SetBits 一致） */
#define LED2_GPIO_PORT   GPIOC
#define LED2_GPIO_CLK    RCC_APB2Periph_GPIOC
#define LED2_GPIO_PIN    GPIO_Pin_3

void LED2_Init(void);
void LED2_Toggle(void);

#endif /* BSP_LED_H */
