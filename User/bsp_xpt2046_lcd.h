#ifndef __BSP_XPT2046_LCD_H
#define __BSP_XPT2046_LCD_H

/* =====================================================================
 * bsp_xpt2046_lcd.h - XPT2046 电阻触摸屏 (软件模拟 SPI)
 *
 * 依据野火官方《STM32 库开发实战指南(指南者版)》第 29 章
 * "电阻触摸屏—触摸画板" 的 bsp_xpt2046_lcd.h 引脚定义:
 *
 *   PENIRQ = PE4   (低电平有效, 轮询, 不用中断)
 *   DCLK   = PE0
 *   CS     = PD13  (低电平选中)
 *   DIN    = PE2   (MOSI)
 *   DOUT   = PE3   (MISO, 上拉输入)
 *
 * 与 ILI9341/FSMC 引脚不冲突: FSMC 占用 PD0/1/4/5/7/8/9/10/11/14/15
 * 与 PE7..PE15; RST=PE1, BK=PD12。
 * 若实际板不同, 只改本文件顶部的宏, 不动 .c 里的函数实现。
 * ===================================================================== */

#include "stm32f10x.h"
#include <stdint.h>

/* ---------- 引脚 (按原理图核对) ---------- */
#define XPT2046_PENIRQ_GPIO_CLK    RCC_APB2Periph_GPIOE
#define XPT2046_PENIRQ_GPIO_PORT   GPIOE
#define XPT2046_PENIRQ_GPIO_PIN    GPIO_Pin_4
#define XPT2046_PENIRQ_ACTIVE      (0U)

#define XPT2046_SPI_GPIO_CLK      (RCC_APB2Periph_GPIOE | RCC_APB2Periph_GPIOD)
#define XPT2046_SPI_CS_PORT       GPIOD
#define XPT2046_SPI_CS_PIN        GPIO_Pin_13
#define XPT2046_SPI_CLK_PORT      GPIOE
#define XPT2046_SPI_CLK_PIN       GPIO_Pin_0
#define XPT2046_SPI_MOSI_PORT     GPIOE
#define XPT2046_SPI_MOSI_PIN      GPIO_Pin_2
#define XPT2046_SPI_MISO_PORT     GPIOE
#define XPT2046_SPI_MISO_PIN      GPIO_Pin_3

/* ---------- 低层 IO 宏 ---------- */
#define XPT2046_PENIRQ_READ()     GPIO_ReadInputDataBit(XPT2046_PENIRQ_GPIO_PORT, XPT2046_PENIRQ_GPIO_PIN)
#define XPT2046_CS_SELECT()       GPIO_ResetBits(XPT2046_SPI_CS_PORT, XPT2046_SPI_CS_PIN)
#define XPT2046_CS_DESELECT()     GPIO_SetBits  (XPT2046_SPI_CS_PORT, XPT2046_SPI_CS_PIN)
#define XPT2046_CLK_HIGH()        GPIO_SetBits  (XPT2046_SPI_CLK_PORT, XPT2046_SPI_CLK_PIN)
#define XPT2046_CLK_LOW()         GPIO_ResetBits(XPT2046_SPI_CLK_PORT, XPT2046_SPI_CLK_PIN)
#define XPT2046_MOSI_1()          GPIO_SetBits  (XPT2046_SPI_MOSI_PORT, XPT2046_SPI_MOSI_PIN)
#define XPT2046_MOSI_0()          GPIO_ResetBits(XPT2046_SPI_MOSI_PORT, XPT2046_SPI_MOSI_PIN)
#define XPT2046_MISO()            GPIO_ReadInputDataBit(XPT2046_SPI_MISO_PORT, XPT2046_SPI_MISO_PIN)

/* ---------- 通道控制字 ---------- */
#define XPT2046_CHANNEL_X         0x90U   /* 通道 Y+, 得到 X 方向 AD 值 */
#define XPT2046_CHANNEL_Y         0xD0U   /* 通道 X+, 得到 Y 方向 AD 值 */

/* =====================================================================
 * 坐标映射与命中区域 (未做五点校准, 用可配置的线性映射)
 * 竖屏 240x320, 与 lcd_ui.h 的 LCD_UI_SCAN_MODE=3 对应。
 * 若发现触摸位置左右/上下颠倒, 把 INVERT 改成 1; 若偏差大, 调 MIN/MAX。
 * 串口会打印命中的 x/y, 便于按实测值调整。
 * ===================================================================== */
#define TOUCH_SCR_W              (240U)
#define TOUCH_SCR_H              (320U)
#define TOUCH_AD_X_MIN           (200)
#define TOUCH_AD_X_MAX           (3900)
#define TOUCH_AD_Y_MIN           (200)
#define TOUCH_AD_Y_MAX           (3900)
#define TOUCH_X_INVERT           (0U)
#define TOUCH_Y_INVERT           (0U)

/* 中间"黑条"在 P1/P2 里是 x=20..219, y=232..282 的浅蓝面板。
   默认把可点区域放宽到整个下半屏(y>=200), 容忍校准误差; 严格按黑条
   区域可改成 (20,219,232,282)。 */
#define TOUCH_HIT_X0             (0U)
#define TOUCH_HIT_X1             (239U)
#define TOUCH_HIT_Y0             (200U)
#define TOUCH_HIT_Y1             (319U)

/* 1 = 整屏任意位置按压都切页: 电阻屏校准不便时最灵敏, 不受 AD 映射影响 */
#define TOUCH_FULLSCREEN         (1U)
/* 1 = 当 AD 采样无效(映射不可信)时, 只要检测到有效按压也切页,
   保证 "触屏能切页" 一定生效; 想严格限制区域就改成 0。 */
#define TOUCH_ANY_FALLBACK       (1U)

/* ---------- 对外 API ---------- */
void     XPT2046_Init(void);
uint8_t  XPT2046_IsPressed(void);                     /* PENIRQ 是否有效 */
uint8_t  XPT2046_ReadRaw(int16_t *adx, int16_t *ady);/* 滤波后的 12bit AD 值 */
uint8_t  XPT2046_ReadScreen(uint16_t *x, uint16_t *y);/* 映射到屏幕坐标 */
uint8_t  XPT2046_HitPanel(uint16_t *x, uint16_t *y); /* 一次按压只触发一次 */

#endif /* __BSP_XPT2046_LCD_H */
