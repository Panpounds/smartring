#ifndef __LED_BEEP_MODULE_H
#define __LED_BEEP_MODULE_H

#include "stm32f10x.h"

/*=============================================================================
 * led_beep_module.h  --  七色灯 + 蜂鸣器 单文件模块（对外接口）
 *
 * 硬件：
 *   RGB LED   PB5=R, PB0=G, PB1=B  低电平点亮
 *   蜂鸣器    PA8  高电平响
 *   USART1    PA9=TX, PA10=RX, 115200-8-N-1
 *
 * 定时：SysTick 1ms 系统时基（精准 500ms，替代不精准的 for 延时）
 *
 * 串口命令（上位机发单个数字字符，发一串只执行最后一个）：
 *   '0' 全部关闭        '1' 红灯        '2' 绿灯        '3' 蓝灯
 *   '4' 黄灯            '5' 蜂鸣器响    '6' 蜂鸣器停    '7' 七色循环(精准500ms)
 *   '8' 蜂鸣器精准500ms响/停交替
 *===========================================================================*/

/*---- SysTick 1ms 系统时基 ----*/
void     Tick_Init(void);
uint32_t Tick_Get(void);

/*---- 七色灯 ----*/
void    RGB_GPIO_Init(void);
void    RGB_Set(uint8_t r, uint8_t g, uint8_t b);   /* 1=点亮, 0=熄灭 */
void    RGB_ShowColor(uint8_t index);
uint8_t RGB_GetColorCount(void);

/*---- 蜂鸣器 ----*/
void BEEP_Init(void);
void BEEP_Set(uint8_t on);                          /* 1=响, 0=停 */

/*---- 串口 ----*/
void USART1_Init(void);
char USART1_GetCmd(void);                           /* 返回命令字符, 0=无 */

/*---- 模块顶层 API ----*/
void LEDBEEP_Init(void);        /* 一次性初始化全部外设 */
void LEDBEEP_HandleCmd(char c); /* 执行一条命令（也可外部直接调用）*/
void LEDBEEP_Process(void);     /* 主循环反复调用：收命令 + 精准定时 */

#endif /* __LED_BEEP_MODULE_H */
