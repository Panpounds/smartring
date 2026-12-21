/* =====================================================================
 * lcd_ui.c - 三页卡片式 GUI (复刻 Smart Band 示例照片)
 *
 *   1/3 Smart Band : STEPS 大数字 + 进度条 + ENVIRONMENT(TEMP/HUMI/RUN)
 *                    + DHT11/MPU6050 状态行 + [Motion>] 按钮
 *   2/3 Motion     : ACCELEROMETER (raw) / GYROSCOPE (raw)
 *                    + TEMP / STEP / HUMI + [< Back] [About >] 按钮
 *   3/3 About      : 个人信息 + [< Back] 按钮
 *
 * 配色: 深蓝渐变背景 + 橙色标题栏 + 紫色卡片 + 米黄按钮。
 * 扫描方向 LCD_UI_SCAN_MODE=3 (竖屏 240x320, 标准 RGB565, 不镜像)。
 *
 * 不用 STemWin 的原因: 本机 Keil 是 MDK-Standard license
 * (TOOLS.INI: TOOL_VARIANT=mdk_std), 链接 GUI_CM3_L.lib 报
 * L9937E "MDK-Pro middleware is not allowed with this license",
 * 故用 User/bsp_ili9341_lcd.c 的填充/文字函数自绘。
 *
 * 切页时整屏重画(含渐变背景) -> 无旧文字残留; 周期刷新只重绘数值区,
 * 避免闪烁。所有 LCD 操作都在 vTaskLcd 任务上下文, 中断里只发任务通知。
 * ===================================================================== */
#include "lcd_ui.h"
#include "bsp_ili9341_lcd.h"
#include "font_ascii_6x8.h"
#include "font_cn16.h"      /* 16x16 中文点阵: 专业 "应用物理" */
#include "bsp.h"
#include "app_tasks.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

#define SCR_W    (240U)
#define SCR_H    (320U)

/* ---- 配色 (RGB565) ---- */
#define C_WHITE     0xFFFFU
#define C_YEL       0xE7E0U   /* STEPS 大数字 (黄绿) */
#define C_CYAN      0x07FFU
#define C_GREEN     0x07E0U
#define C_DEEPBLUE  0x0010U
#define C_CARD      0x9358U   /* 紫色卡片底 */
#define C_CARDEDGE  0xBDF7U   /* 卡片亮边框 */
#define C_HEAD1     0xFD60U   /* 标题栏橙 (左) */
#define C_HEAD2     0xFFC8U   /* 标题栏浅橙 (右) */
#define C_BTN       0xFFC8U   /* 米黄按钮 */
#define C_BTNEDGE   0xE71CU
#define C_BTNTXT    0x2945U   /* 按钮深蓝字 */
#define C_BAR_BG    0x3180U   /* 进度条底 */
#define C_BAR_FG    0x8EBEU   /* 进度条浅蓝 */
#define C_STAT_BG   0x2108U   /* 状态行底 */

/* ---- 版式坐标 (竖屏 240x320) ---- */
#define CARD_X0     20U
#define CARD_X1     220U
#define HEAD_Y0     8U
#define HEAD_Y1     40U
#define CARD1_Y0    46U
#define CARD1_Y1    140U
#define CARD2_Y0    146U
#define CARD2_Y1    226U
#define STAT_Y0     232U
#define STAT_Y1     256U
#define BTN_Y0      264U
#define BTN_Y1      300U
#define BTN_L_X0    14U
#define BTN_L_X1    112U
#define BTN_R_X0    128U
#define BTN_R_X1    226U

/* 按钮命中区 (与绘制坐标一致), HitTest 用 */
#define HIT_L_X0    14U
#define HIT_L_X1    112U
#define HIT_R_X0    128U
#define HIT_R_X1    226U
#define HIT_Y0      262U
#define HIT_Y1      302U

/* ---- 界面状态 (数据源由各任务写入, 只在这里绘制) ---- */
static int      s_temp   = 25;
static int      s_humi   = 60;
static uint32_t s_steps  = 0U;
static uint8_t  s_page   = LCD_UI_PAGE_BAND;
static uint8_t  s_dht_ok = 1U;
static uint8_t  s_mpu_ok = 1U;
static int16_t  s_ax = 0, s_ay = 0, s_az = 0;
static int16_t  s_gx = 0, s_gy = 0, s_gz = 0;

/* ---------------------------------------------------------------------
 * 深蓝渐变背景 (上深下略亮, 逐行填充, 只在切页时画一次)
 * ------------------------------------------------------------------- */
static uint16_t _BgAt(uint16_t y)
{
    uint16_t r = (uint16_t)(((uint32_t)y * 4U) / SCR_H);
    uint16_t g = (uint16_t)(((uint32_t)y * 3U) / SCR_H);
    uint16_t b = (uint16_t)(8U + ((uint32_t)y * 18U) / SCR_H);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void _Gradient(void)
{
    uint16_t y;
    for (y = 0; y < SCR_H; y++) {
        ILI9341_FillColor(0, y, SCR_W - 1, y, _BgAt(y));
    }
}

/* 橙色标题栏渐变 (逐列) */
static uint16_t _HeadAt(uint16_t x)
{
    uint16_t r = 31U;
    uint16_t g = (uint16_t)(42U + ((uint32_t)x * 15U) / SCR_W);
    uint16_t b = (uint16_t)(6U  + ((uint32_t)x * 10U) / SCR_W);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* ---------------------------------------------------------------------
 * 放大字符 (内置 5x7 字模): sc=1 -> 6x8, sc=2 -> 12x16, sc=4 -> 24x32
 * ------------------------------------------------------------------- */
static void _BigChar(uint16_t x, uint16_t y, char c, uint8_t sc,
                     uint16_t fg, uint16_t bg)
{
    const unsigned char *p;
    unsigned char idx = (unsigned char)c;
    int col, row;

    if (idx < FONT_ASCII_FIRST || idx > FONT_ASCII_LAST) idx = '?';
    p = s_ascii5x7[idx - FONT_ASCII_FIRST];
    ILI9341_FillColor(x, y, (uint16_t)(x + 6U * sc - 1),
                      (uint16_t)(y + 8U * sc - 1), bg);
    for (col = 0; col < 5; col++) {
        for (row = 0; row < FONT_ASCII_HEIGHT; row++) {
            if (p[col] & (1U << row)) {
                ILI9341_FillColor((uint16_t)(x + col * sc),
                                  (uint16_t)(y + row * sc),
                                  (uint16_t)(x + col * sc + sc - 1),
                                  (uint16_t)(y + row * sc + sc - 1), fg);
            }
        }
    }
}

static void _BigString(uint16_t x, uint16_t y, const char *s, uint8_t sc,
                       uint16_t fg, uint16_t bg)
{
    while (*s) {
        _BigChar(x, y, *s++, sc, fg, bg);
        x = (uint16_t)(x + 6U * sc);
    }
}

/* 小号标签 (6x8 内置字模, 底=紫卡片色) */
static void _Label(uint16_t x, uint16_t y, const char *s, uint16_t fg)
{
    ILI9341_DispString_EN(x, y, s, fg, C_CARD);
}

/* 清一块数值区再画放大字, 避免位数变化时残留旧数字 */
static void _Val(uint16_t x, uint16_t y, uint16_t w, const char *s,
                 uint8_t sc, uint16_t fg)
{
    ILI9341_FillColor(x, y, (uint16_t)(x + w - 1),
                      (uint16_t)(y + 8U * sc - 1), C_CARD);
    _BigString(x, y, s, sc, fg, C_CARD);
}

/* 16x16 中文点阵字符 (行优先, 每行 2 字节, 高位在左) */
static void _CN16Char(uint16_t x, uint16_t y, uint8_t idx,
                      uint16_t fg, uint16_t bg)
{
    const uint8_t *p = s_cn16[idx];
    uint8_t row, col;
    uint16_t bits;

    ILI9341_FillColor(x, y, (uint16_t)(x + FONT_CN16_W - 1),
                      (uint16_t)(y + FONT_CN16_H - 1), bg);
    for (row = 0; row < FONT_CN16_H; row++) {
        bits = (uint16_t)(((uint16_t)p[2U * row] << 8) | p[2U * row + 1U]);
        for (col = 0; col < FONT_CN16_W; col++) {
            if (bits & (uint16_t)(0x8000U >> col)) {
                ILI9341_FillColor((uint16_t)(x + col), (uint16_t)(y + row),
                                  (uint16_t)(x + col), (uint16_t)(y + row), fg);
            }
        }
    }
}

/* 3/3 页 MAJOR 行: 汉字 "应用物理" (点阵顺序即 应/用/物/理) */
static void _MajorCN(uint16_t x, uint16_t y)
{
    uint8_t i;
    ILI9341_FillColor(x, y, (uint16_t)(x + 4U * FONT_CN16_W),
                      (uint16_t)(y + FONT_CN16_H - 1), C_CARD);
    for (i = 0; i < FONT_CN16_COUNT; i++) {
        _CN16Char((uint16_t)(x + i * FONT_CN16_W), y, i, C_YEL, C_CARD);
    }
}

/* ---------------------------------------------------------------------
 * 通用控件: 标题栏 / 卡片框 / 按钮
 * ------------------------------------------------------------------- */
static void _Header(const char *title, uint8_t page)
{
    uint16_t x;
    char pg[4];

    for (x = CARD_X0; x <= CARD_X1; x++) {
        ILI9341_FillColor(x, HEAD_Y0, x, HEAD_Y1, _HeadAt(x));
    }
    /* 标题栏上下亮边 */
    ILI9341_FillColor(CARD_X0, HEAD_Y0, CARD_X1, HEAD_Y0, C_CARDEDGE);
    ILI9341_FillColor(CARD_X0, HEAD_Y1, CARD_X1, HEAD_Y1, C_DEEPBLUE);

    /* 标题文字逐字画, 背景取该列渐变色, 不出现矩形色块 */
    {
        const char *p = title;
        uint16_t cx = CARD_X0 + 8U;
        while (*p) {
            _BigChar(cx, 16U, *p++, 2U, C_WHITE, _HeadAt(cx));
            cx = (uint16_t)(cx + 12U);
        }
    }

    /* 页码黑底白字小框 "1/3" */
    snprintf(pg, sizeof(pg), "%u/3", (unsigned)page + 1U);
    ILI9341_FillColor(196U, 14U, 224U, 34U, C_DEEPBLUE);
    ILI9341_FillColor(196U, 14U, 224U, 14U, C_CARDEDGE);
    ILI9341_FillColor(196U, 34U, 224U, 34U, C_CARDEDGE);
    _BigString(199U, 20U, pg, 1U, C_WHITE, C_DEEPBLUE);
}

static void _Card(uint16_t y0, uint16_t y1)
{
    ILI9341_FillColor(CARD_X0, y0, CARD_X1, y1, C_CARD);
    ILI9341_FillColor(CARD_X0, y0, CARD_X1, y0, C_CARDEDGE);
    ILI9341_FillColor(CARD_X0, y1, CARD_X1, y1, C_CARDEDGE);
    ILI9341_FillColor(CARD_X0, y0, CARD_X0, y1, C_CARDEDGE);
    ILI9341_FillColor(CARD_X1, y0, CARD_X1, y1, C_CARDEDGE);
}

static void _Button(uint16_t x0, uint16_t x1, const char *label)
{
    ILI9341_FillColor(x0, BTN_Y0, x1, BTN_Y1, C_BTN);
    ILI9341_FillColor(x0, BTN_Y0, x1, BTN_Y0, C_BTNEDGE);
    ILI9341_FillColor(x0, BTN_Y1, x1, BTN_Y1, C_BTNEDGE);
    ILI9341_FillColor(x0, BTN_Y0, x0, BTN_Y1, C_BTNEDGE);
    ILI9341_FillColor(x1, BTN_Y0, x1, BTN_Y1, C_BTNEDGE);
    /* 文字居中 (sc=1 -> 每字符 6 宽) */
    {
        uint16_t n = 0U, w;
        const char *p = label;
        while (*p++) n++;
        w = (uint16_t)(n * 6U);
        _BigString((uint16_t)(x0 + ((x1 - x0 - w) / 2U)), 279U,
                   label, 1U, C_BTNTXT, C_BTN);
    }
}

static void _StatusLine(void)
{
    ILI9341_FillColor(CARD_X0, STAT_Y0, CARD_X1, STAT_Y1, C_STAT_BG);
    ILI9341_FillColor(CARD_X0, STAT_Y0, CARD_X1, STAT_Y0, C_CARDEDGE);
    ILI9341_FillColor(CARD_X0, STAT_Y1, CARD_X1, STAT_Y1, C_CARDEDGE);
    ILI9341_DispString_EN(28U, 238U, s_dht_ok ? "DHT11 OK"   : "DHT11 ERR",
                          s_dht_ok ? C_YEL : 0xF800U, C_STAT_BG);
    ILI9341_DispString_EN(132U, 238U, s_mpu_ok ? "MPU6050 OK" : "MPU6050 ERR",
                          s_mpu_ok ? C_CYAN : 0xF800U, C_STAT_BG);
}

/* ---------------------------------------------------------------------
 * 1/3 Smart Band 数值刷新 (STEPS 大数字 + 进度条 + 环境行)
 * ------------------------------------------------------------------- */
static void _BandValues(void)
{
    char b[20];

    /* STEPS 大数字: 5 位补零, 复刻照片 "00150" */
    snprintf(b, sizeof(b), "%05lu", (unsigned long)(s_steps % 100000UL));
    _Val(32U, 76U, 130U, b, 4U, C_YEL);

    /* 进度条: 底 + 按步数填充 + 中间小标记 */
    ILI9341_FillColor(30U, 124U, 210U, 136U, C_BAR_BG);
    {
        uint16_t w = (uint16_t)(((s_steps % 100UL) * 180UL) / 100UL);
        if (w > 0U) ILI9341_FillColor(30U, 124U, (uint16_t)(30U + w), 136U, C_BAR_FG);
        ILI9341_FillColor(114U, 122U, 126U, 138U, C_DEEPBLUE);
    }

    /* ENVIRONMENT 卡片 */
    snprintf(b, sizeof(b), "HUMI  %d", s_humi);
    _Val(30U, 162U, 170U, b, 2U, C_YEL);
    snprintf(b, sizeof(b), "TEMP  %d.0 C", s_temp);
    _Val(30U, 184U, 180U, b, 2U, C_WHITE);
    snprintf(b, sizeof(b), "RUN %06lu",
             (unsigned long)((BSP_GetTickMs() / 1000UL) % 1000000UL));
    _Val(30U, 208U, 150U, b, 1U, C_CYAN);

    _StatusLine();
}

/* ---------------------------------------------------------------------
 * 2/3 Motion 数值刷新 (六轴 raw + TEMP / STEP / HUMI)
 * ------------------------------------------------------------------- */
static void _MotionValues(void)
{
    char b[32];

    /* ACCELEROMETER: 分两行放大显示, 原始值动态刷新 */
    snprintf(b, sizeof(b), "X%d Y%d", (int)s_ax, (int)s_ay);
    _Val(28U, 68U, 186U, b, 1U, C_WHITE);
    snprintf(b, sizeof(b), "Z%d", (int)s_az);
    _Val(28U, 88U, 186U, b, 1U, C_WHITE);

    /* GYROSCOPE */
    snprintf(b, sizeof(b), "X%d Y%d Z%d", (int)s_gx, (int)s_gy, (int)s_gz);
    _Val(28U, 152U, 186U, b, 1U, C_WHITE);

    /* TEMP / STEP / HUMI */
    snprintf(b, sizeof(b), "TEMP  %d.0 C", s_temp);
    _Val(28U, 206U, 120U, b, 1U, C_YEL);
    snprintf(b, sizeof(b), "HUMI  %d", s_humi);
    _Val(150U, 206U, 66U, b, 1U, C_CYAN);
    snprintf(b, sizeof(b), "STEP  %05lu", (unsigned long)(s_steps % 100000UL));
    _Val(28U, 232U, 186U, b, 2U, C_CYAN);
}

/* ---------------------------------------------------------------------
 * 整页绘制 (切页时调用)
 * ------------------------------------------------------------------- */
static void _DrawBand(void)
{
    _Gradient();
    _Header("Smart Band", LCD_UI_PAGE_BAND);
    _Card(CARD1_Y0, CARD1_Y1);
    _Label(30U, 54U, "STEPS", C_WHITE);
    _Card(CARD2_Y0, CARD2_Y1);
    _Label(30U, 150U, "ENVIRONMENT", C_WHITE);
    _StatusLine();
    _Button(BTN_R_X0, BTN_R_X1, "Motion >");
    ILI9341_DispString_EN(20U, 308U, "K1 LONG/TOUCH:PAGE  K2:BEEP",
                          C_CARDEDGE, _BgAt(308U));
    _BandValues();
}

static void _DrawMotion(void)
{
    _Gradient();
    _Header("Motion", LCD_UI_PAGE_MOTION);
    _Card(CARD1_Y0, 116U);
    _Label(28U, 50U, "ACCELEROMETER (raw)", C_WHITE);
    _Card(122U, 178U);
    _Label(28U, 126U, "GYROSCOPE (raw)", C_WHITE);
    _Card(184U, 258U);
    _Button(BTN_L_X0, BTN_L_X1, "< Back");
    _Button(BTN_R_X0, BTN_R_X1, "About >");
    _MotionValues();
}

static void _DrawAbout(void)
{
    _Gradient();
    _Header("About", LCD_UI_PAGE_ABOUT);
    _Card(CARD1_Y0, 232U);

    _Label(28U, 54U, "PERSONAL INFO", C_WHITE);
    _Label(28U, 76U, "NAME  :", C_CYAN);
    _Val(28U, 92U, 186U, LCD_UI_NAME, 2U, C_YEL);
    _Label(28U, 122U, "ID    :", C_CYAN);
    _Val(28U, 138U, 186U, LCD_UI_STUID, 2U, C_WHITE);
    _Label(28U, 170U, "MAJOR :", C_CYAN);
    _MajorCN(28U, 188U);            /* 应用物理 (中文点阵) */
    _Label(28U, 212U, "SCHOOL:", C_CYAN);
    _Val(100U, 210U, 110U, LCD_UI_SCHOOL, 2U, C_CYAN);

    _Button(BTN_L_X0, BTN_L_X1, "< Back");
}

/* ---------------------------------------------------------------------
 * 对外 API
 * ------------------------------------------------------------------- */
void LCD_UI_Init(void)
{
    ILI9341_Init();                       /* FSMC + 背光(低电平亮) + 寄存器表 */
    ILI9341_GramScan(LCD_UI_SCAN_MODE);  /* 竖屏 240x320, 标准 RGB 顺序 */
}

void LCD_UI_ShowPage(uint8_t page)
{
    if (page >= LCD_UI_PAGE_CNT) page = LCD_UI_PAGE_BAND;
    s_page = page;
    if (s_page == LCD_UI_PAGE_BAND)        _DrawBand();
    else if (s_page == LCD_UI_PAGE_MOTION) _DrawMotion();
    else                                   _DrawAbout();
}

void LCD_UI_NextPage(void)
{
    LCD_UI_ShowPage((uint8_t)((s_page + 1U) % LCD_UI_PAGE_CNT));
}

void LCD_UI_TogglePage(void)
{
    LCD_UI_NextPage();      /* 兼容旧名: 现在按 1/3 -> 2/3 -> 3/3 循环 */
}

void LCD_UI_Refresh(void)
{
    /* 只局部重绘当前页的动态数值区, 不整屏刷, 避免闪烁且无旧数字残留 */
    if (s_page == LCD_UI_PAGE_BAND)        _BandValues();
    else if (s_page == LCD_UI_PAGE_MOTION) _MotionValues();
}

uint8_t LCD_UI_GetPage(void)
{
    return s_page;
}

/* 触摸命中: 按当前页的黄色按钮区域返回目标页; 未命中返回 LCD_UI_HIT_NONE。
   按钮都位于底部 HIT_Y0..HIT_Y1, 与 XPT2046 默认可点区域(y>=200)重叠。 */
uint8_t LCD_UI_HitTest(uint16_t x, uint16_t y)
{
    if (y < HIT_Y0 || y > HIT_Y1) return LCD_UI_HIT_NONE;

    if (s_page == LCD_UI_PAGE_BAND) {
        if (x >= HIT_R_X0 && x <= HIT_R_X1) return LCD_UI_PAGE_MOTION;
    } else if (s_page == LCD_UI_PAGE_MOTION) {
        if (x >= HIT_L_X0 && x <= HIT_L_X1) return LCD_UI_PAGE_BAND;
        if (x >= HIT_R_X0 && x <= HIT_R_X1) return LCD_UI_PAGE_ABOUT;
    } else {
        if (x >= HIT_L_X0 && x <= HIT_L_X1) return LCD_UI_PAGE_MOTION;
    }
    return LCD_UI_HIT_NONE;
}

void LCD_UI_SetTH(int temp, int humi)
{
    s_temp = temp;
    s_humi = humi;
}

void LCD_UI_SetSteps(uint32_t steps)
{
    s_steps = steps;
}

uint32_t LCD_UI_GetSteps(void)
{
    return s_steps;
}

void LCD_UI_SetMotion(int16_t ax, int16_t ay, int16_t az,
                      int16_t gx, int16_t gy, int16_t gz)
{
    s_ax = ax; s_ay = ay; s_az = az;
    s_gx = gx; s_gy = gy; s_gz = gz;
}

void LCD_UI_SetDhtOK(uint8_t ok)
{
    s_dht_ok = ok;
}

void LCD_UI_SetMpuOK(uint8_t ok)
{
    s_mpu_ok = ok;
}

void LCD_UI_RequestSwitch(void)
{
    /* 按键长按入口: 任务上下文只发通知, 真正切页/刷屏由 vTaskLcd 完成。
       触摸入口在 vTaskLcd 内直接处理, 两者并存。 */
    if (g_hTaskLcd) xTaskNotifyGive(g_hTaskLcd);
}

