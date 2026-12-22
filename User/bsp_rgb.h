#ifndef __BSP_RGB_H
#define __BSP_RGB_H

#include "stm32f10x.h"

/*
 * Adapted from pan/qisedeng (seven-color LED code).
 * PB5 = R, PB0 = G, PB1 = B, LOW level turns LED on.
 */
typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB_TypeDef;

void RGB_GPIO_Init(void);
void RGB_Set(uint8_t r, uint8_t g, uint8_t b);
void RGB_ShowColor(uint8_t index);
uint8_t RGB_GetColorCount(void);
void RGB_NextColor(void);   /* 切到下一个颜色 */
uint8_t RGB_Tick(void);     /* 灯任务节拍: 开着才换色, 返回开关状态 */
void RGB_AllOff(void);      /* 七色灯全灭 */
void RGB_SetOn(uint8_t on); /* 开/关七色循环 */
void RGB_Toggle(void);      /* 按一次开、再按一次关 */
uint8_t RGB_IsOn(void);     /* 当前是否开启 */
uint8_t RGB_GetColorIndex(void); /* 当前颜色编号 0..6, 供 UI 高亮色块 */

#endif
