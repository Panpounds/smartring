/* =====================================================================
 * bsp_ili9341_lcd.c - ILI9341 low level driver (8080 / FSMC)
 *
 * 野火指南者 3.2" 320x240 RGB565 屏的底层驱动移植实现, 兼容标准库工程。
 * 依赖: stm32f10x_gpio.c / rcc.c / fsmc.c (已在 FWLB 分组中)
 *
 * 提供 emWin 配置层需要的入口:
 *   ILI9341_Init()          <- LCD_X_DisplayDriver(LCD_X_INITCONTROLLER)
 *   ILI9341_SetPointPixel() <- GUIDRV_Template _SetPixelIndex()
 *   ILI9341_FillColor()     <- GUIDRV_Template _FillRect()
 *   ILI9341_GetPointPixel() <- GUIDRV_Template _GetPixelIndex()
 *   ILI9341_Clear()         <- 界面切换时清屏
 * ===================================================================== */
#include "bsp_ili9341_lcd.h"
#include "font_ascii_6x8.h"

/* ---------------------------------------------------------------------
 * 上电初始化时序用的短延时。仅在上电寄存器配置期间使用,
 * 任务运行期的延时一律走 FreeRTOS 的 vTaskDelay / vTaskDelayUntil。
 * ------------------------------------------------------------------- */
static void ILI9341_Delay(volatile uint32_t n)
{
    while (n--) { __nop(); }
}

/* ---------------------------------------------------------------------
 * FSMC 相关 GPIO (复用推挽 50MHz) + RST/BK (普通推挽)
 * ------------------------------------------------------------------- */
static void ILI9341_GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE |
                           RCC_APB2Periph_AFIO, ENABLE);

    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    /* GPIOD: D0=PD14 D1=PD15 D2=PD0 D3=PD1,
              NOE=PD4 NWE=PD5 NE1=PD7,
              D13=PD8 D14=PD9 D15=PD10 A16=PD11 */
    gpio.GPIO_Pin = GPIO_Pin_0  | GPIO_Pin_1  | GPIO_Pin_4  | GPIO_Pin_5  |
                    GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_Init(GPIOD, &gpio);

    /* GPIOE: D4..D12 = PE7..PE15 */
    gpio.GPIO_Pin = GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
                    GPIO_Pin_15;
    GPIO_Init(GPIOE, &gpio);

    /* RST / backlight */
    RCC_APB2PeriphClockCmd(ILI9341_RST_CLK | ILI9341_BK_CLK, ENABLE);
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Pin   = ILI9341_RST_PIN;
    GPIO_Init(ILI9341_RST_PORT, &gpio);
    gpio.GPIO_Pin   = ILI9341_BK_PIN;
    GPIO_Init(ILI9341_BK_PORT, &gpio);
}

/* ---------------------------------------------------------------------
 * FSMC Bank1 sector1 (NE1), 16-bit NOR/SRAM, asynchronous mode B
 * ------------------------------------------------------------------- */
static void ILI9341_FSMC_Config(void)
{
    FSMC_NORSRAMInitTypeDef       fsmc;
    FSMC_NORSRAMTimingInitTypeDef timing;

    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_FSMC, ENABLE);

    timing.FSMC_AddressSetupTime      = 0x01;
    timing.FSMC_AddressHoldTime       = 0x00;
    timing.FSMC_DataSetupTime         = 0x04;  /* DATAST=4, 按需求规格 */
    timing.FSMC_BusTurnAroundDuration = 0x00;
    timing.FSMC_CLKDivision           = 0x00;
    timing.FSMC_DataLatency           = 0x00;
    timing.FSMC_AccessMode            = FSMC_AccessMode_B;

    fsmc.FSMC_Bank                     = FSMC_Bank1_NORSRAM1;
    fsmc.FSMC_DataAddressMux           = FSMC_DataAddressMux_Disable;
    fsmc.FSMC_MemoryType               = FSMC_MemoryType_NOR;
    fsmc.FSMC_MemoryDataWidth          = FSMC_MemoryDataWidth_16b;
    fsmc.FSMC_BurstAccessMode          = FSMC_BurstAccessMode_Disable;
    fsmc.FSMC_AsynchronousWait         = FSMC_AsynchronousWait_Disable;
    fsmc.FSMC_WaitSignalPolarity       = FSMC_WaitSignalPolarity_Low;
    fsmc.FSMC_WrapMode                 = FSMC_WrapMode_Disable;
    fsmc.FSMC_WaitSignalActive         = FSMC_WaitSignalActive_BeforeWaitState;
    fsmc.FSMC_WriteOperation           = FSMC_WriteOperation_Enable;
    fsmc.FSMC_WaitSignal               = FSMC_WaitSignal_Disable;
    fsmc.FSMC_ExtendedMode             = FSMC_ExtendedMode_Disable;
    fsmc.FSMC_WriteBurst               = FSMC_WriteBurst_Disable;
    fsmc.FSMC_ReadWriteTimingStruct    = &timing;
    fsmc.FSMC_WriteTimingStruct        = &timing;

    FSMC_NORSRAMInit(&fsmc);
    FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

/* ---------------------------------------------------------------------
 * 基本读写
 * ------------------------------------------------------------------- */
void ILI9341_Write_Cmd(uint16_t cmd)   { ILI9341_CMD  = cmd;  }
void ILI9341_Write_Data(uint16_t data) { ILI9341_DATA = data; }
uint16_t ILI9341_Read_Data(void)       { return ILI9341_DATA; }

void ILI9341_Rst(void)
{
    GPIO_ResetBits(ILI9341_RST_PORT, ILI9341_RST_PIN);
    ILI9341_Delay(0xAFFFFu);
    GPIO_SetBits(ILI9341_RST_PORT, ILI9341_RST_PIN);
    ILI9341_Delay(0xAFFFFu);
}

void ILI9341_BackLed_Control(uint8_t on)
{
    /* 野火指南者 LCD_BK 低电平有效: 开 = 输出低, 关 = 输出高。
       ILI9341_BK_ON_LEVEL 在 bsp_ili9341_lcd.h 中可切换极性。 */
#if (ILI9341_BK_ON_LEVEL != 0U)
    if (on) GPIO_SetBits(ILI9341_BK_PORT, ILI9341_BK_PIN);
    else    GPIO_ResetBits(ILI9341_BK_PORT, ILI9341_BK_PIN);
#else
    if (on) GPIO_ResetBits(ILI9341_BK_PORT, ILI9341_BK_PIN);
    else    GPIO_SetBits(ILI9341_BK_PORT, ILI9341_BK_PIN);
#endif
}

/* ---------------------------------------------------------------------
 * 确认芯片型号: 发 0xD3 读 4 字节, ILI9341 应返回 0x00 0x93 0x41 0x00
 * 期望值 0x9341。若读回 0x0000 / 0xFFFF, 先查 FSMC 时序、复位、背光。
 * 若不是 ILI9341: 只需替换 ILI9341_REG_Config() 的寄存器表,
 * 画点/窗口/清屏/字符函数无需改动 (0x2A/0x2B/0x2C 兼容大多数 8080 屏)。
 * ------------------------------------------------------------------- */
uint16_t ILI9341_ReadID(void)
{
    uint16_t id;
    ILI9341_Write_Cmd(0xD3);
    (void)ILI9341_Read_Data();              /* dummy */
    (void)ILI9341_Read_Data();              /* 0x00 */
    id  = ILI9341_Read_Data() << 8;         /* 0x93 */
    id |= ILI9341_Read_Data();              /* 0x41 */
    return id;
}

/* ---------------------------------------------------------------------
 * ILI9341 上电寄存器表 (野火指南者 3.2" 标准配置)
 * ------------------------------------------------------------------- */
static void ILI9341_REG_Config(void)
{
    ILI9341_Write_Cmd(0xCF);
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data(0x81);
    ILI9341_Write_Data(0x30);

    ILI9341_Write_Cmd(0xED);
    ILI9341_Write_Data(0x64);
    ILI9341_Write_Data(0x03);
    ILI9341_Write_Data(0x12);
    ILI9341_Write_Data(0x81);

    ILI9341_Write_Cmd(0xE8);
    ILI9341_Write_Data(0x85);
    ILI9341_Write_Data(0x10);
    ILI9341_Write_Data(0x79);

    ILI9341_Write_Cmd(0xCB);
    ILI9341_Write_Data(0x39);
    ILI9341_Write_Data(0x2C);
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data(0x34);
    ILI9341_Write_Data(0x02);

    ILI9341_Write_Cmd(0xF7);
    ILI9341_Write_Data(0x20);

    ILI9341_Write_Cmd(0xEA);
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data(0x00);

    ILI9341_Write_Cmd(0xC0);   /* Power control */
    ILI9341_Write_Data(0x21);  /* VRH[5:0] */

    ILI9341_Write_Cmd(0xC1);   /* Power control */
    ILI9341_Write_Data(0x12);  /* SAP[2:0]; BT[3:0] */

    ILI9341_Write_Cmd(0xC5);   /* VCM control */
    ILI9341_Write_Data(0x38);
    ILI9341_Write_Data(0x3C);

    ILI9341_Write_Cmd(0xC7);   /* VCM control2 */
    ILI9341_Write_Data(0xAC);

    ILI9341_Write_Cmd(0x3A);   /* Pixel Format Set: 16 bits / pixel */
    ILI9341_Write_Data(0x55);

    ILI9341_Write_Cmd(0xB1);   /* Frame Rate Control */
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data(0x1B);

    ILI9341_Write_Cmd(0xB6);   /* Display Function Control */
    ILI9341_Write_Data(0x0A);
    ILI9341_Write_Data(0xA2);

    ILI9341_Write_Cmd(0xF2);   /* 3Gamma Function Disable */
    ILI9341_Write_Data(0x00);

    ILI9341_Write_Cmd(0x26);   /* Gamma curve selected */
    ILI9341_Write_Data(0x01);

    ILI9341_Write_Cmd(0xE0);   /* Set Gamma */
    ILI9341_Write_Data(0x0F); ILI9341_Write_Data(0x25);
    ILI9341_Write_Data(0x23); ILI9341_Write_Data(0x0B);
    ILI9341_Write_Data(0x0E); ILI9341_Write_Data(0x07);
    ILI9341_Write_Data(0x50); ILI9341_Write_Data(0x77);
    ILI9341_Write_Data(0x40); ILI9341_Write_Data(0x04);
    ILI9341_Write_Data(0x0F); ILI9341_Write_Data(0x0B);
    ILI9341_Write_Data(0x2D); ILI9341_Write_Data(0x35);
    ILI9341_Write_Data(0x0F);

    ILI9341_Write_Cmd(0xE1);   /* Set Gamma */
    ILI9341_Write_Data(0x00); ILI9341_Write_Data(0x1A);
    ILI9341_Write_Data(0x1D); ILI9341_Write_Data(0x04);
    ILI9341_Write_Data(0x09); ILI9341_Write_Data(0x04);
    ILI9341_Write_Data(0x2F); ILI9341_Write_Data(0x43);
    ILI9341_Write_Data(0x4A); ILI9341_Write_Data(0x03);
    ILI9341_Write_Data(0x0C); ILI9341_Write_Data(0x0A);
    ILI9341_Write_Data(0x2F); ILI9341_Write_Data(0x37);
    ILI9341_Write_Data(0x0F);

    ILI9341_Write_Cmd(0x11);   /* Sleep out */
    ILI9341_Delay(0xAFFFFu);
    ILI9341_Write_Cmd(0x29);   /* Display on */
}

/* ---------------------------------------------------------------------
 * 扫描方向。mode 6 = 横屏 320x240 (本项目默认)
 * 若颜色红蓝互换, 把 0x20 改成 0x28 (MADCTL 的 RGB/BGR 位)。
 * ------------------------------------------------------------------- */
static uint16_t s_xsize = ILI9341_XSIZE;
static uint16_t s_ysize = ILI9341_YSIZE;

void ILI9341_GramScan(uint8_t mode)
{
    uint16_t madctl;
    /* MADCTL: MY=0x80 MX=0x40 MV=0x20 BGR=0x08
     * MX=1 会让文字左右镜像; BGR=1 会让 RGB565 的红蓝互换(蓝变红/黄)。
     * 竖屏 240x320 正常显示应选 0x00 (MY=MX=MV=BGR=0)。 */
    switch (mode) {
        case 1: madctl = 0x48; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 水平镜像+BGR */
        case 2: madctl = 0x88; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 垂直镜像+BGR */
        case 3: madctl = 0x00; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 正常, RGB (默认) */
        case 4: madctl = 0xC8; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 本板实际正常方向(MY+MX+BGR) */
        case 5: madctl = 0x68; s_xsize = 320; s_ysize = 240; break; /* 横屏+BGR */
        case 6: madctl = 0x20; s_xsize = 320; s_ysize = 240; break; /* 横屏(驱动原默认) */
        case 7: madctl = 0xA0; s_xsize = 320; s_ysize = 240; break;
        case 8: madctl = 0x08; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 正常+BGR */
        case 9: madctl = 0x40; s_xsize = 240; s_ysize = 320; break; /* 竖屏: 水平镜像, RGB */
        default: madctl = 0x00; s_xsize = 240; s_ysize = 320; break;
    }
    ILI9341_Write_Cmd(0x36);
    ILI9341_Write_Data(madctl);
    ILI9341_Write_Cmd(0x2A);           /* 列地址 = x */
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data((s_xsize - 1) >> 8);
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data((s_xsize - 1) & 0xFF);
    ILI9341_Write_Cmd(0x2B);           /* 行地址 = y */
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data((s_ysize - 1) >> 8);
    ILI9341_Write_Data(0x00);
    ILI9341_Write_Data((s_ysize - 1) & 0xFF);
}

void ILI9341_Init(void)
{
    ILI9341_GPIO_Config();
    ILI9341_FSMC_Config();
    ILI9341_BackLed_Control(1);
    ILI9341_Rst();
    ILI9341_REG_Config();
    ILI9341_GramScan(6);
    ILI9341_Clear(ILI9341_BLACK);
}

/* ---------------------------------------------------------------------
 * 窗口 / 画点 / 填充 / 清屏
 * ------------------------------------------------------------------- */
void ILI9341_OpenWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    ILI9341_Write_Cmd(0x2A);
    ILI9341_Write_Data(x0 >> 8);
    ILI9341_Write_Data(x0 & 0xFF);
    ILI9341_Write_Data(x1 >> 8);
    ILI9341_Write_Data(x1 & 0xFF);

    ILI9341_Write_Cmd(0x2B);
    ILI9341_Write_Data(y0 >> 8);
    ILI9341_Write_Data(y0 & 0xFF);
    ILI9341_Write_Data(y1 >> 8);
    ILI9341_Write_Data(y1 & 0xFF);
}

void ILI9341_SetCursor(uint16_t x, uint16_t y)
{
    ILI9341_OpenWindow(x, y, x, y);
}

void ILI9341_SetPointPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= s_xsize || y >= s_ysize) return;
    ILI9341_SetCursor(x, y);
    ILI9341_Write_Cmd(0x2C);
    ILI9341_Write_Data(color);
}

uint16_t ILI9341_GetPointPixel(uint16_t x, uint16_t y)
{
    if (x >= s_xsize || y >= s_ysize) return 0;
    ILI9341_SetCursor(x, y);
    ILI9341_Write_Cmd(0x2E);
    (void)ILI9341_Read_Data();        /* dummy */
    return ILI9341_Read_Data();
}

/* 一次开窗 + 连续写 GRAM, 比逐点画快几个数量级;
   emWin 的 _FillRect() 直接调用它 */
void ILI9341_FillColor(uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey,
                       uint16_t color)
{
    uint32_t i, n;
    if (sx > ex) { uint16_t t = sx; sx = ex; ex = t; }
    if (sy > ey) { uint16_t t = sy; sy = ey; ey = t; }
    if (ex >= s_xsize) ex = s_xsize - 1;
    if (ey >= s_ysize) ey = s_ysize - 1;

    ILI9341_OpenWindow(sx, sy, ex, ey);
    ILI9341_Write_Cmd(0x2C);
    n = (uint32_t)(ex - sx + 1) * (uint32_t)(ey - sy + 1);
    for (i = 0; i < n; i++) ILI9341_Write_Data(color);
}

void ILI9341_Clear(uint16_t color)
{
    ILI9341_FillColor(0, 0, s_xsize - 1, s_ysize - 1, color);
}

/* ---------------------------------------------------------------------
 * 简单图形 (用于第二步的画点/清屏/字符验证)
 * ------------------------------------------------------------------- */
void ILI9341_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                      uint16_t color)
{
    int dx, dy, sx, sy, err, e2;
    dx = (x0 < x1) ? (int)(x1 - x0) : (int)(x0 - x1);
    dy = (y0 < y1) ? (int)(y1 - y0) : (int)(y0 - y1);
    sx = (x0 < x1) ? 1 : -1;
    sy = (y0 < y1) ? 1 : -1;
    err = dx - dy;
    for (;;) {
        ILI9341_SetPointPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 = (uint16_t)((int)x0 + sx); }
        if (e2 <  dx) { err += dx; y0 = (uint16_t)((int)y0 + sy); }
    }
}

void ILI9341_DrawRectangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                           uint16_t color)
{
    ILI9341_DrawLine(x0, y0, x1, y0, color);
    ILI9341_DrawLine(x0, y1, x1, y1, color);
    ILI9341_DrawLine(x0, y0, x0, y1, color);
    ILI9341_DrawLine(x1, y0, x1, y1, color);
}

/* ---------------------------------------------------------------------
 * 6x8 ASCII 字符 / 字符串 / 数字显示
 * ------------------------------------------------------------------- */
void ILI9341_DispChar_EN(uint16_t x, uint16_t y, char c,
                         uint16_t color, uint16_t bg)
{
    int col, row;
    unsigned char idx = (unsigned char)c;
    const unsigned char *p;

    if (idx < FONT_ASCII_FIRST || idx > FONT_ASCII_LAST) idx = '?';
    p = s_ascii5x7[idx - FONT_ASCII_FIRST];

    ILI9341_FillColor(x, y, x + FONT_ASCII_WIDTH - 1,
                      y + FONT_ASCII_HEIGHT - 1, bg);
    for (col = 0; col < 5; col++) {
        for (row = 0; row < FONT_ASCII_HEIGHT; row++) {
            if (p[col] & (1U << row)) {
                ILI9341_SetPointPixel((uint16_t)(x + col),
                                      (uint16_t)(y + row), color);
            }
        }
    }
}

void ILI9341_DispString_EN(uint16_t x, uint16_t y, const char *s,
                           uint16_t color, uint16_t bg)
{
    while (*s) {
        if (x > s_xsize - FONT_ASCII_WIDTH) { x = 0; y += FONT_ASCII_HEIGHT; }
        if (y > s_ysize - FONT_ASCII_HEIGHT) y = 0;
        ILI9341_DispChar_EN(x, y, *s++, color, bg);
        x += FONT_ASCII_WIDTH;
    }
}

void ILI9341_DispNum(uint16_t x, uint16_t y, int32_t num,
                     uint16_t color, uint16_t bg)
{
    char buf[12];
    int i = 0, j = 0;
    uint32_t v;

    if (num < 0) { buf[i++] = '-'; v = (uint32_t)(-num); }
    else          { v = (uint32_t)num; }

    if (v == 0) buf[i++] = '0';
    else {
        char tmp[11];
        int n = 0;
        while (v) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
        while (n) buf[i++] = tmp[--n];
    }
    buf[i] = '\0';
    (void)j;
    ILI9341_DispString_EN(x, y, buf, color, bg);
}
