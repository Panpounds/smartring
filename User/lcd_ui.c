/* =====================================================================
 * lcd_ui.c - P1 温湿度监控界面 / P2 个人信息界面
 *
 * 版式按示例照片复刻: 竖屏 240x320、蓝色渐变底、深蓝标题栏、
 * DHT11 ONLINE 状态条、左侧白色竖条 + TEMPERATURE / HUMIDITY / RUN TIME
 * 三个数据区、下方浅蓝圆角条(内部深蓝"黑条")、底部 K1:PAGE K2:BEEP。
 *
 * 切页时中间那块"黑条"区域会变成个人信息 (姓名 / 学号),
 * 上方三个数据区也换成 NAME / ID / MAJOR 明细。
 *
 * 为什么不用 STemWin: 本机 Keil 是 MDK-Standard license
 * (TOOLS.INI: TOOL_VARIANT=mdk_std), 链接 GUI_CM3_L.lib 报
 * L9937E "MDK-Pro middleware is not allowed with this license"。
 * 故直接用 User/bsp_ili9341_lcd.c 的窗口/文字/数字绘制函数自绘。
 *
 * 每次切页先重画渐变背景 -> 全屏无旧文字残留;
 * LCD 刷新只在 vTaskLcd 任务上下文进行, 中断里只发任务通知。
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
#define C_TITLE   0x0010U   /* 深蓝标题栏 */
#define C_BAR     0x021FU   /* DHT11 状态条 (蓝) */
#define C_NUMBG   0x011FU   /* 数值/文字区局部底色 (蓝) */
#define C_PANEL   0x7DFFU   /* 浅蓝圆角条 */
#define C_STRIPE  0x0018U   /* 圆角条内的深蓝"黑条" */

/* ---- 版式坐标 (竖屏 240x320, 与示例图一致) ---- */
#define TITLE_H    28U
#define BAR_Y0     30U
#define BAR_Y1     52U
#define LBL_X      22U
#define TEMP_LBL   62U
#define TEMP_NUM   82U
#define HUMI_LBL   132U
#define HUMI_NUM   152U
#define RUN_LBL    198U
#define RUN_NUM_X  118U
#define RUN_NUM_Y  194U
#define PANEL_X0   20U
#define PANEL_Y0   232U
#define PANEL_X1   219U
#define PANEL_Y1   282U

/* 可替换的模拟温湿度变量 (无真实 DHT11 时用于验证界面) */
static int      s_temp = 25;
static int      s_humi = 60;
static uint8_t  s_page = LCD_UI_PAGE_P1;

/* ---------------------------------------------------------------------
 * 蓝色渐变背景: 上深下亮, 逐行填充 (只在切页时画一次)
 * ------------------------------------------------------------------- */
static uint16_t _BgAt(uint16_t y)
{
    /* 纯蓝渐变: R 恒为 0, G 只做很小的提亮, B 从深到亮, 不会出现红/黄彩条 */
    uint16_t g = (uint16_t)(((uint32_t)y * 8U) / SCR_H);
    uint16_t b = (uint16_t)(10U + ((uint32_t)y * 21U) / SCR_H);
    return (uint16_t)((g << 5) | b);
}

static void _Gradient(void)
{
    uint16_t y;
    for (y = 0; y < SCR_H; y++) {
        ILI9341_FillColor(0, y, SCR_W - 1, y, _BgAt(y));
    }
}

/* ---------------------------------------------------------------------
 * 任意倍数放大字符 (内置 5x7 字模), 用于大号数值与个人信息
 * sc=2 -> 12x16, sc=3 -> 18x24, sc=4 -> 24x32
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

/* 小号标签 (6x8 内置字模) */
static void _Label(uint16_t x, uint16_t y, const char *s, uint16_t fg)
{
    ILI9341_DispString_EN(x, y, s, fg, C_NUMBG);
}

/* 写数值前先清掉整行数值区, 避免位数变化时残留旧数字 */
static void _Num(uint16_t x, uint16_t y, const char *s, uint8_t sc,
                 uint16_t fg)
{
    ILI9341_FillColor(x, y, SCR_W - 4U, (uint16_t)(y + 8U * sc - 1), C_NUMBG);
    _BigString(x, y, s, sc, fg, C_NUMBG);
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

/* P2 的 MAJOR 行: 显示汉字 "应用物理" (点阵顺序即 应/用/物/理),
   高度 16 与 NAME/ID 行的 12x16 放大字符齐平, 底色仍为蓝色 C_NUMBG。 */
static void _MajorCN(uint16_t x, uint16_t y)
{
    uint8_t i;
    ILI9341_FillColor(x, y, SCR_W - 4U, (uint16_t)(y + FONT_CN16_H - 1), C_NUMBG);
    for (i = 0; i < FONT_CN16_COUNT; i++) {
        _CN16Char((uint16_t)(x + i * FONT_CN16_W), y, i,
                  ILI9341_YELLOW, C_NUMBG);
    }
}

/* 左侧白色装饰竖条 */
static void _Stripe(uint16_t y0, uint16_t y1)
{
    ILI9341_FillColor(10, y0, 13, y1, ILI9341_WHITE);
}

/* 标题栏 + 状态条 (P1 / P2 共用骨架) */
static void _Header(const char *title, const char *page,
                    const char *st1, const char *st2)
{
    ILI9341_FillColor(0, 0, SCR_W - 1, TITLE_H, C_TITLE);
    ILI9341_DispString_EN(8, 10, title, ILI9341_WHITE, C_TITLE);
    ILI9341_DispString_EN(212, 10, page, ILI9341_YELLOW, C_TITLE);

    ILI9341_FillColor(0, BAR_Y0, SCR_W - 1, BAR_Y1, C_BAR);
    ILI9341_DispString_EN(10, 37, st1, ILI9341_WHITE, C_BAR);
    ILI9341_DispString_EN(64, 37, st2, ILI9341_GREEN, C_BAR);
}

/* ---------------------------------------------------------------------
 * P1: 温湿度监控 (示例图版式)
 * ------------------------------------------------------------------- */
static void _P1Values(void)
{
    char b[16];

    _Stripe(62, 118);
    _Label(LBL_X, TEMP_LBL, "TEMPERATURE", ILI9341_WHITE);
    snprintf(b, sizeof(b), "%d.0 C", s_temp);
    _Num(LBL_X, TEMP_NUM, b, 4, ILI9341_YELLOW);

    _Stripe(132, 182);
    _Label(LBL_X, HUMI_LBL, "HUMIDITY", ILI9341_WHITE);
    snprintf(b, sizeof(b), "%d.0 %%RH", s_humi);
    _Num(LBL_X, HUMI_NUM, b, 3, ILI9341_WHITE);

    _Stripe(196, 224);
    _Label(LBL_X, RUN_LBL, "RUN TIME (s)", ILI9341_WHITE);
    snprintf(b, sizeof(b), "%lu s",
             (unsigned long)(BSP_GetTickMs() / 1000UL));
    _Num(RUN_NUM_X, RUN_NUM_Y, b, 3, ILI9341_WHITE);
}

/* 浅蓝圆角条 + 内部深蓝"黑条" (P1) */
static void _PanelBlackBar(void)
{
    ILI9341_FillColor(PANEL_X0, PANEL_Y0, PANEL_X1, PANEL_Y1, C_PANEL);
    ILI9341_FillColor(60, 250, 179, 266, C_STRIPE);
}

static void _DrawP1(void)
{
    _Gradient();
    _Header("TEMP & HUMIDITY", "P1", "DHT11", "ONLINE");
    _P1Values();
    _PanelBlackBar();
    ILI9341_DispString_EN(36, 296, "K1:PAGE   K2:BEEP",
                          ILI9341_WHITE, _BgAt(296));
}

/* ---------------------------------------------------------------------
 * P2: 个人信息 —— 中间"黑条"区域变为姓名/学号, 上方为明细
 * ------------------------------------------------------------------- */
static void _DrawP2(void)
{
    char b[32];

    _Gradient();
    _Header("PERSONAL INFO", "P2", "IMUN", "STUDENT");

    _Stripe(62, 108);
    _Label(LBL_X, 62, "NAME :", ILI9341_WHITE);
    _Num(LBL_X, 78, LCD_UI_NAME, 2, ILI9341_YELLOW);

    _Stripe(126, 172);
    _Label(LBL_X, 126, "ID   :", ILI9341_WHITE);
    _Num(LBL_X, 142, LCD_UI_STUID, 2, ILI9341_WHITE);

    _Stripe(190, 224);
    _Label(LBL_X, 190, "MAJOR:", ILI9341_WHITE);
    _MajorCN(LBL_X, 206);        /* 应用物理 (中文点阵) */

    /* 原来的黑条区域 -> 个人信息条 */
    ILI9341_FillColor(PANEL_X0, PANEL_Y0, PANEL_X1, PANEL_Y1, C_PANEL);
    snprintf(b, sizeof(b), "%s", LCD_UI_NAME);
    _BigString(30, 240, b, 2, ILI9341_YELLOW, C_PANEL);
    snprintf(b, sizeof(b), "%s", LCD_UI_STUID);
    _BigString(30, 260, b, 2, ILI9341_WHITE, C_PANEL);

    ILI9341_DispString_EN(30, 296, "K1 LONG:PAGE  K2:BEEP",
                          ILI9341_WHITE, _BgAt(296));
}

/* ---------------------------------------------------------------------
 * 对外 API (签名保持不变, lcd_task.c / key_task.c / dht11_task.c 不用改)
 * ------------------------------------------------------------------- */
void LCD_UI_Init(void)
{
    ILI9341_Init();                       /* FSMC + 背光(低电平亮) + 寄存器表 */
    ILI9341_GramScan(LCD_UI_SCAN_MODE);  /* 竖屏 240x320, 与示例图一致 */
}

void LCD_UI_ShowPage(uint8_t page)
{
    s_page = (page == LCD_UI_PAGE_P2) ? LCD_UI_PAGE_P2 : LCD_UI_PAGE_P1;
    if (s_page == LCD_UI_PAGE_P1) _DrawP1();
    else                          _DrawP2();
}

void LCD_UI_TogglePage(void)
{
    LCD_UI_ShowPage(s_page == LCD_UI_PAGE_P1 ? LCD_UI_PAGE_P2 : LCD_UI_PAGE_P1);
}

void LCD_UI_Refresh(void)
{
    /* P1 只局部重绘三个数值区, 不整屏刷, 避免闪烁且不会残留旧数字 */
    if (s_page == LCD_UI_PAGE_P1) _P1Values();
}

uint8_t LCD_UI_GetPage(void)
{
    return s_page;
}

void LCD_UI_SetTH(int temp, int humi)
{
    s_temp = temp;
    s_humi = humi;
}

void LCD_UI_RequestSwitch(void)
{
    /* 任务上下文: 只发通知, 真正切页/刷屏由 vTaskLcd 完成 */
    if (g_hTaskLcd) xTaskNotifyGive(g_hTaskLcd);
}
