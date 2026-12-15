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
void RGB_NextColor(void);   /* 兼容老工程自动换色循环 */

#endif
