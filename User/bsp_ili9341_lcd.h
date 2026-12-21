#ifndef __BSP_ILI9341_LCD_H
#define __BSP_ILI9341_LCD_H

/* =====================================================================
 * bsp_ili9341_lcd.h - 3.2" 320x240 RGB565 ILI9341 (8080 parallel / FSMC)
 *
 * Rebuilt for the iSO-STM32 standard-peripheral-library project.
 * Ported in the style of the Wildfire "指南者" ILI9341 example, keeping
 * the original driver's API names so the STemWin LCD config layer can
 * call ILI9341_Init() / ILI9341_SetPointPixel() / ILI9341_FillColor().
 *
 *  <<< PINS TO VERIFY AGAINST YOUR BOARD SCHEMATIC >>>
 * 野火指南者(STM32F103VET6) 3.2寸屏常见接法, 集中放在这里便于核对:
 *   FSMC_D0  = PD14    FSMC_D1  = PD15    FSMC_D2  = PD0    FSMC_D3  = PD1
 *   FSMC_D4  = PE7 ... FSMC_D12 = PE15    FSMC_D13 = PD8   FSMC_D14 = PD9
 *   FSMC_D15 = PD10
 *   FSMC_NE1 = PD7  (CS)      FSMC_A16 = PD11 (RS / D-CX)
 *   FSMC_NOE = PD4  (RD)      FSMC_NWE = PD5  (WR)
 *   LCD_RST  = PE1            LCD_BK(背光) = PD12  (低电平亮!)
 * 已按野火官方例程核对: ILI9341_BackLed_Control(ENABLE) -> GPIO_ResetBits(BK),
 * 即 LCD_BK 低电平有效, 高电平反而关背光 (屏幕全黑)。
 * 若实际板不同, 只改本文件顶部的宏, 不动任何函数实现。
 * ===================================================================== */

#include "stm32f10x.h"
#include <stdint.h>

/* ---------- Display geometry ---------- */
#define ILI9341_XSIZE        (320U)
#define ILI9341_YSIZE        (240U)
#define ILI9341_LESS_PIXEL   (320U)   /* 横屏: x 方向像素 */
#define ILI9341_MORE_PIXEL   (240U)

/* ---------- FSMC bank1 sector1 (NE1), A16 as command/data select ----------
 * 16-bit FSMC: external A16 maps to HADDR[17] => offset 0x20000
 *   A16 = 0 -> write command      0x60000000
 *   A16 = 1 -> write/read data    0x60020000
 */
#define FSMC_Addr_ILI9341_CMD    ((uint32_t)0x60000000UL)
#define FSMC_Addr_ILI9341_DATA   ((uint32_t)0x60020000UL)
#define ILI9341_CMD              (*(volatile uint16_t *)FSMC_Addr_ILI9341_CMD)
#define ILI9341_DATA             (*(volatile uint16_t *)FSMC_Addr_ILI9341_DATA)

/* ---------- RST / backlight GPIO (verify against schematic) ---------- */
#define ILI9341_RST_PORT   GPIOE
#define ILI9341_RST_CLK    RCC_APB2Periph_GPIOE
#define ILI9341_RST_PIN    GPIO_Pin_1

#define ILI9341_BK_PORT    GPIOD
#define ILI9341_BK_CLK     RCC_APB2Periph_GPIOD
#define ILI9341_BK_PIN     GPIO_Pin_12

/* 背光点亮电平: 野火指南者 = 0 (低电平点亮, 官方例程 GPIO_ResetBits)。
   若你的板是高电平点亮, 把这里改成 1 即可, 函数实现无需改动。 */
#define ILI9341_BK_ON_LEVEL   (0U)

/* ---------- RGB565 colors ---------- */
#define ILI9341_WHITE   0xFFFFU
#define ILI9341_BLACK   0x0000U
#define ILI9341_BLUE    0x001FU
#define ILI9341_RED     0xF800U
#define ILI9341_GREEN   0x07E0U
#define ILI9341_YELLOW  0xFFE0U
#define ILI9341_CYAN    0x07FFU
#define ILI9341_GRAY    0x8410U

/* ---------- Public API ---------- */
void     ILI9341_Init(void);                 /* GPIO + FSMC + REG_Config */
void     ILI9341_Rst(void);
void     ILI9341_BackLed_Control(uint8_t on);
void     ILI9341_GramScan(uint8_t mode);     /* 0..7, 6 = 横屏 320x240 */

uint16_t ILI9341_ReadID(void);               /* 0xD3 -> expect 0x9341 */
void     ILI9341_Write_Cmd(uint16_t cmd);
void     ILI9341_Write_Data(uint16_t data);
uint16_t ILI9341_Read_Data(void);

void     ILI9341_OpenWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void     ILI9341_SetCursor(uint16_t x, uint16_t y);
void     ILI9341_SetPointPixel(uint16_t x, uint16_t y, uint16_t color);
uint16_t ILI9341_GetPointPixel(uint16_t x, uint16_t y);
void     ILI9341_FillColor(uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey,
                           uint16_t color);
void     ILI9341_Clear(uint16_t color);
void     ILI9341_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                          uint16_t color);
void     ILI9341_DrawRectangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                               uint16_t color);

/* ---------- Character / number display (6x8 built-in ASCII font) ---------- */
void     ILI9341_DispChar_EN(uint16_t x, uint16_t y, char c,
                             uint16_t color, uint16_t bg);
void     ILI9341_DispString_EN(uint16_t x, uint16_t y, const char *s,
                               uint16_t color, uint16_t bg);
void     ILI9341_DispNum(uint16_t x, uint16_t y, int32_t num,
                         uint16_t color, uint16_t bg);

#endif /* __BSP_ILI9341_LCD_H */
