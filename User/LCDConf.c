/* =====================================================================
 * LCDConf.c - STemWin LCD config layer (single layer, 320x240 RGB565)
 *
 *  >>> 这里就是 emWin 调用本工程 ILI9341 驱动的地方 <<<
 *   LCD_X_DisplayDriver(..., LCD_X_INITCONTROLLER, ...) -> ILI9341_Init()
 *   显示驱动用 GUIDRV_Template (User/GUIDRV_Template.c), 其
 *   _SetPixelIndex/_GetPixelIndex/_FillRect 分别调用
 *   ILI9341_SetPointPixel()/ILI9341_GetPointPixel()/ILI9341_FillColor()
 * ===================================================================== */
#include "GUI.h"
#include "LCD_X.h"
#include "GUIDRV_Template.h"
#include "bsp_ili9341_lcd.h"

/* ---------- 物理显示尺寸 / 颜色 / 驱动 ---------- */
#define XSIZE_PHYS        320
#define YSIZE_PHYS        240
#define COLOR_CONVERSION  GUICC_M565      /* RGB565, MSB first */
#define DISPLAY_DRIVER    GUIDRV_TEMPLATE
#define NUM_BUFFERS       1
#define NUM_VSCREENS      1

void LCD_X_Config(void)
{
    GUI_DEVICE_CreateAndLink(DISPLAY_DRIVER, COLOR_CONVERSION, 0, 0);
    if (LCD_GetSwapXY()) {
        LCD_SetSizeEx (0, YSIZE_PHYS, XSIZE_PHYS);
        LCD_SetVSizeEx(0, YSIZE_PHYS, XSIZE_PHYS);
    } else {
        LCD_SetSizeEx (0, XSIZE_PHYS, YSIZE_PHYS);
        LCD_SetVSizeEx(0, XSIZE_PHYS, YSIZE_PHYS);
    }
}

int LCD_X_DisplayDriver(unsigned LayerIndex, unsigned Cmd, void * pData)
{
    GUI_USE_PARA(LayerIndex);
    GUI_USE_PARA(pData);

    switch (Cmd) {
    case LCD_X_INITCONTROLLER:
        /* GUI_Init() 会走到这里: FSMC + ILI9341 上电初始化 */
        ILI9341_Init();
        return 0;
    case LCD_X_ON:
        ILI9341_BackLed_Control(1);
        return 0;
    case LCD_X_OFF:
        ILI9341_BackLed_Control(0);
        return 0;
    default:
        return -1;      /* command not handled: emWin 允许 */
    }
}
