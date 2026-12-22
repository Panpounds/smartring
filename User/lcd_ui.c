/* =====================================================================
 * lcd_ui.c - 四页面 GUI "STM32 MONITOR" (240x320 竖屏, ILI9341/FSMC)
 *
 *   PAGE 1 时间 + 环境 : 大号 HH:MM:SS, 日期星期, DHT11 温湿度大数字 + 状态
 *   PAGE 2 系统状态 + 板卡信息 : LED 开关+七色色块, BEEP SOS 状态,
 *                                最近 CMD / KEY, 板卡信息
 *   PAGE 3 操作指南 : 串口命令表 + 按键说明
 *   PAGE 4 MPU6050 运动 : 在线状态, 加速度/陀螺仪 raw, 步数/步频/走跑状态
 *
 * 公共: 标题栏 "STM32 MONITOR" + "PAGE x/4", 底部 "TPAD: NEXT PAGE"
 *       (第 4 页 "TPAD: BACK TO PAGE 1")
 * 配色: 深蓝渐变背景 + 青色标题栏 + 深色卡片 + 亮色按钮。
 * MADCTL=0x88 (BGR): 用 C() 宏把 RGB565 转成 BGR 顺序, 保证颜色不反。
 * 切页整屏重画; 周期刷新只重绘动态数值区, 不闪烁。
 * 所有绘制都在 vTaskLcd 任务上下文, 中断里只发任务通知。
 * ===================================================================== */
#include "lcd_ui.h"
#include "bsp_ili9341_lcd.h"
#include "font_ascii_6x8.h"
#include "font_cn16.h"
#include "bsp.h"
#include "app_tasks.h"
#include "app_config.h"
#include "pedometer.h"
#include <stdio.h>

#define SCR_W    (240U)
#define SCR_H    (320U)

/* MADCTL=0x88 含 BGR 位: 把 RGB565 的 R/B 互换, 使视觉颜色正确 */
#define SWRB(c)  ((uint16_t)((((c) & 0x001FU) << 11) | \
                             (((c) & 0x07E0U)       ) | \
                             (((c) & 0xF800U) >> 11)))
#define C(rgb)   SWRB(rgb)

/* ---- 配色 (RGB565, 经 C() 转 BGR) ---- */
#define CL_WHITE     C(0xFFFFU)
#define CL_YEL       C(0xE7E0U)
#define CL_CYAN      C(0x07FFU)
#define CL_GREEN     C(0x07E0U)
#define CL_RED       C(0xF800U)
#define CL_DEEPBLUE  C(0x0010U)
#define CL_CARD      C(0x10A2U)
#define CL_CARDEDGE  C(0x5CF7U)
#define CL_HEAD      C(0x055FU)
#define CL_BTN       C(0x07FFU)
#define CL_BTNEDGE   C(0x045FU)
#define CL_BTNTXT    C(0x000FU)
#define CL_GRAY      C(0x8410U)

/* ---- 版式坐标 (竖屏 240x320) ---- */
#define PAD        (8U)
#define HEAD_Y0    (6U)
#define HEAD_Y1    (34U)
#define BTN_Y0     (286U)
#define BTN_Y1     (314U)

/* ---- 界面状态 ---- */
static LCD_UI_State_t s_st;
static uint8_t  s_page  = LCD_UI_PAGE_TIME;
static uint8_t  s_bl_on = 1U;          /* 背光开关, 1=亮 */

/* ---- 深蓝渐变背景 (只在切页时画一次) ---- */
static uint16_t _BgAt(uint16_t y)
{
    uint16_t r = (uint16_t)(((uint32_t)y * 3U) / SCR_H);
    uint16_t g = (uint16_t)(((uint32_t)y * 5U) / SCR_H);
    uint16_t b = (uint16_t)(8U + ((uint32_t)y * 18U) / SCR_H);
    return C((uint16_t)((r << 11) | (g << 5) | b));
}

static void _Gradient(void)
{
    uint16_t y;
    for (y = 0U; y < SCR_H; y++)
    {
        ILI9341_FillColor(0U, y, SCR_W - 1U, y, _BgAt(y));
    }
}

/* ---- 放大字符 (5x7 字模, sc 为缩放倍数) ---- */
static void _BigChar(uint16_t x, uint16_t y, char c, uint8_t sc,
                     uint16_t fg, uint16_t bg)
{
    const unsigned char *p;
    unsigned char idx = (unsigned char)c;
    int col, row;

    if (idx < FONT_ASCII_FIRST || idx > FONT_ASCII_LAST) idx = '?';
    p = s_ascii5x7[idx - FONT_ASCII_FIRST];
    ILI9341_FillColor(x, y, (uint16_t)(x + 6U * sc - 1U),
                      (uint16_t)(y + 8U * sc - 1U), bg);
    for (col = 0; col < 5; col++)
    {
        for (row = 0; row < FONT_ASCII_HEIGHT; row++)
        {
            if (p[col] & (1U << row))
            {
                ILI9341_FillColor((uint16_t)(x + col * sc),
                                  (uint16_t)(y + row * sc),
                                  (uint16_t)(x + col * sc + sc - 1U),
                                  (uint16_t)(y + row * sc + sc - 1U), fg);
            }
        }
    }
}

static void _BigStr(uint16_t x, uint16_t y, const char *s, uint8_t sc,
                    uint16_t fg, uint16_t bg)
{
    while (*s)
    {
        _BigChar(x, y, *s++, sc, fg, bg);
        x = (uint16_t)(x + 6U * sc);
    }
}

/* 字符串像素宽度 */
static uint16_t _StrW(const char *s, uint8_t sc)
{
    uint16_t n = 0U;
    while (*s++) { n++; }
    return (uint16_t)(n * 6U * sc);
}

/* 小字 (6x8) */
static void _Small(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg)
{
    ILI9341_DispString_EN(x, y, s, fg, bg);
}

/* 单个 16x16 汉字: s_cn16 为行优先, 每行 2 字节, 高位在左, bit=1 前景 */
static void _CnChar(uint16_t x, uint16_t y, uint8_t idx,
                    uint16_t fg, uint16_t bg)
{
    uint8_t row, col;
    if (idx >= FONT_CN16_COUNT) { return; }

    ILI9341_FillColor(x, y, (uint16_t)(x + FONT_CN16_W - 1U),
                      (uint16_t)(y + FONT_CN16_H - 1U), bg);
    for (row = 0U; row < FONT_CN16_H; row++)
    {
        uint8_t hi = s_cn16[idx][(uint8_t)(row * 2U)];
        uint8_t lo = s_cn16[idx][(uint8_t)(row * 2U + 1U)];
        for (col = 0U; col < FONT_CN16_W; col++)
        {
            uint8_t on = (col < 8U) ? (uint8_t)((hi >> (7U - col)) & 1U)
                                    : (uint8_t)((lo >> (15U - col)) & 1U);
            if (on)
            {
                ILI9341_FillColor((uint16_t)(x + col), (uint16_t)(y + row),
                                  (uint16_t)(x + col), (uint16_t)(y + row), fg);
            }
        }
    }
}

/* 清一块区域再写放大字, 避免位数变化残留 */
static void _Val(uint16_t x, uint16_t y, uint16_t w, uint8_t h,
                 const char *s, uint8_t sc, uint16_t fg, uint16_t bg)
{
    ILI9341_FillColor(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U), bg);
    _BigStr(x, y, s, sc, fg, bg);
}

/* ---- 通用控件 ---- */
static void _Header(const char *title)
{
    char pg[10];

    ILI9341_FillColor(PAD, HEAD_Y0, SCR_W - 1U - PAD, HEAD_Y1, CL_HEAD);
    ILI9341_FillColor(PAD, HEAD_Y1, SCR_W - 1U - PAD, HEAD_Y1, CL_CARDEDGE);

    _BigStr(PAD + 4U, 15U, title, 2U, CL_WHITE, CL_HEAD);
    /* 标题显示 PAGE x/4, 跟四页循环对应 */
    snprintf(pg, sizeof(pg), "PAGE %u/%u",
             (unsigned)s_page + 1U, (unsigned)LCD_UI_PAGE_CNT);
    _BigStr((uint16_t)(SCR_W - PAD - _StrW(pg, 1U) - 2U), 18U,
            pg, 1U, CL_YEL, CL_HEAD);
}

static void _Card(uint16_t y0, uint16_t y1)
{
    ILI9341_FillColor(PAD, y0, SCR_W - 1U - PAD, y1, CL_CARD);
    ILI9341_FillColor(PAD, y0, SCR_W - 1U - PAD, y0, CL_CARDEDGE);
    ILI9341_FillColor(PAD, y1, SCR_W - 1U - PAD, y1, CL_CARDEDGE);
}

static void _Footer(const char *label)
{
    uint16_t w = _StrW(label, 1U);
    uint16_t x0 = (uint16_t)((SCR_W - w) / 2U);
    ILI9341_FillColor(x0 - 6U, BTN_Y0, (uint16_t)(x0 + w + 5U), BTN_Y1, CL_BTN);
    ILI9341_FillColor(x0 - 6U, BTN_Y0, (uint16_t)(x0 + w + 5U), BTN_Y0, CL_BTNEDGE);
    ILI9341_FillColor(x0 - 6U, BTN_Y1, (uint16_t)(x0 + w + 5U), BTN_Y1, CL_BTNEDGE);
    ILI9341_FillColor(x0 - 6U, BTN_Y0, x0 - 6U, BTN_Y1, CL_BTNEDGE);
    ILI9341_FillColor((uint16_t)(x0 + w + 5U), BTN_Y0,
                      (uint16_t)(x0 + w + 5U), BTN_Y1, CL_BTNEDGE);
    _BigStr(x0, 295U, label, 1U, CL_BTNTXT, CL_BTN);
}

/* 星期文本 */
static const char *_WeekName(uint8_t w)
{
    static const char *names[7] = {
        "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
    };
    if (w > 6U) { w = 0U; }
    return names[w];
}

/* 最近按键动作 -> 人能看懂的文字 (状态页 KEY 行) */
static const char *_KeyName(uint8_t k)
{
    switch (k)
    {
        case KEYACT_K1_SOS:       return "K1 SOS";
        case KEYACT_K1_BACKLIGHT: return "K1 BACKLIGHT";
        case KEYACT_K2_PAGE:      return "K2 PAGE";
        case KEYACT_K2_LED:       return "K2 LED";
        default:                  return "-";
    }
}

/* DHT11 状态行: 整页绘制和 100ms 局部刷新共用同一函数, 避免状态不更新 */
static void _DrawDhtStatus(void)
{
    const char *st;
    uint16_t col;

    /* 先清整行, 防止 "reading..." 变 "OK" 时残留旧字符 */
    ILI9341_FillColor(16U, 204U, 154U, 211U, CL_CARD);
    ILI9341_FillColor(158U, 204U, 224U, 211U, CL_CARD);

    if (s_st.dht_state == 0U)
    {
        st = "WAIT"; col = CL_YEL;
        _Small(16U, 204U, "sensor warming up", CL_YEL, CL_CARD);
    }
    else if (s_st.dht_state == 1U)
    {
        st = "OK"; col = CL_GREEN;
        _Small(16U, 204U, "reading every 1000ms", CL_GREEN, CL_CARD);
    }
    else
    {
        st = "ERR"; col = CL_RED;
        _Small(16U, 204U, "check PE6 wiring", CL_RED, CL_CARD);
    }
    _Small(160U, 204U, "DHT:", CL_WHITE, CL_CARD);
    _Small(196U, 204U, st, col, CL_CARD);
}

/* =====================================================================
 * PAGE 1 : 时间 + 环境
 * ==================================================================== */
static void _DrawTime(void)
{
    char b[32];
    _Gradient();
    _Header("STM32 MONITOR");

    /* 大号时间 HH:MM:SS (sc=4 -> 24x32) */
    snprintf(b, sizeof(b), "%02u:%02u:%02u",
             (unsigned)s_st.hour, (unsigned)s_st.min, (unsigned)s_st.sec);
    _Card(40U, 82U);
    _Val(20U, 48U, 200U, 32U, b, 4U, CL_YEL, CL_CARD);

    /* 日期 + 星期 */
    snprintf(b, sizeof(b), "%04u-%02u-%02u  %s",
             (unsigned)s_st.year, (unsigned)s_st.month, (unsigned)s_st.day,
             _WeekName(s_st.week));
    _Val(16U, 90U, 208U, 16U, b, 2U, CL_WHITE, _BgAt(90U));

    /* DHT11 卡片 */
    _Card(112U, 224U);
    _Small(16U, 116U, "ENVIRONMENT / DHT11", CL_CYAN, CL_CARD);

    snprintf(b, sizeof(b), "TEMP %d C", s_st.temp);
    _Val(16U, 132U, 208U, 24U, b, 3U, CL_YEL, CL_CARD);
    snprintf(b, sizeof(b), "HUMI %d %%", s_st.humi);
    _Val(16U, 166U, 208U, 24U, b, 3U, CL_CYAN, CL_CARD);

    /* 状态 WAIT / OK / ERR + 说明 */
    _DrawDhtStatus();

    _Footer("TPAD: NEXT PAGE");
}

/* =====================================================================
 * PAGE 2 : 系统状态 + 板卡信息
 * ==================================================================== */
/* 七色色块: 红 黄 绿 青 蓝 紫 白, 当前色白框高亮, 关灯全灰 */
static const uint16_t s_color565[7] = {
    0xF800U, /* 红 */
    0xFFE0U, /* 黄 */
    0x07E0U, /* 绿 */
    0x07FFU, /* 青 */
    0x001FU, /* 蓝 */
    0xF81FU, /* 紫 */
    0xFFFFU  /* 白 */
};

static void _DrawStatus(void)
{
    char b[32];
    uint8_t i;
    const uint16_t boxw = 28U;
    const uint16_t x0 = 14U;
    const uint16_t y0 = 78U;

    _Gradient();
    _Header("STM32 MONITOR");

    /* LED 状态行 */
    _Small(14U, 40U, "LED :", CL_WHITE, _BgAt(40U));
    _Small(52U, 40U, s_st.led_on ? "ON  / 7-COLOR LOOP" : "OFF",
           s_st.led_on ? CL_GREEN : CL_GRAY, _BgAt(40U));

    /* 七色色块 */
    _Card(70U, 116U);
    for (i = 0U; i < 7U; i++)
    {
        uint16_t bx = (uint16_t)(x0 + i * 30U);
        uint16_t fill = s_st.led_on ? C(s_color565[i]) : CL_GRAY;
        ILI9341_FillColor(bx, y0, (uint16_t)(bx + boxw - 1U),
                          (uint16_t)(y0 + 26U), fill);
        /* 当前颜色: 白框高亮 */
        if (s_st.led_on && i == s_st.led_color)
        {
            ILI9341_FillColor(bx, y0, (uint16_t)(bx + boxw - 1U), y0, CL_WHITE);
            ILI9341_FillColor(bx, (uint16_t)(y0 + 26U),
                              (uint16_t)(bx + boxw - 1U), (uint16_t)(y0 + 26U), CL_WHITE);
            ILI9341_FillColor(bx, y0, bx, (uint16_t)(y0 + 26U), CL_WHITE);
            ILI9341_FillColor((uint16_t)(bx + boxw - 1U), y0,
                              (uint16_t)(bx + boxw - 1U), (uint16_t)(y0 + 26U), CL_WHITE);
        }
    }

    /* BEEP 状态 */
    _Small(14U, 124U, "BEEP:", CL_WHITE, _BgAt(124U));
    _Small(52U, 124U, s_st.beep_sos ? "SOS PLAYING" : "IDLE",
           s_st.beep_sos ? CL_RED : CL_GRAY, _BgAt(124U));

    /* 最近 CMD / KEY */
    _Card(138U, 182U);
    snprintf(b, sizeof(b), "CMD : %c",
             (s_st.last_cmd >= 0x20U && s_st.last_cmd <= 0x7EU)
                 ? (char)s_st.last_cmd : '-');
    _Small(14U, 142U, b, CL_CYAN, CL_CARD);
    _Small(14U, 156U, "KEY :", CL_CYAN, CL_CARD);
    ILI9341_FillColor(56U, 156U, 224U, 163U, CL_CARD);
    _Small(56U, 156U, _KeyName(s_st.last_key), CL_CYAN, CL_CARD);

    /* 板卡信息 */
    _Small(10U, 190U, "MCU  : STM32F103VET6", CL_WHITE, _BgAt(190U));
    _Small(10U, 202U, "LCD  : ILI9341 240x320", CL_WHITE, _BgAt(202U));
    _Small(10U, 214U, "TOUCH: XPT2046", CL_WHITE, _BgAt(214U));
    _Small(10U, 226U, "RTOS : FreeRTOS V11", CL_WHITE, _BgAt(226U));

    /* 个人信息: 姓名用 16x16 中文字库, 专业 likewise; 学号/学校用 ASCII */
    _Card(234U, 280U);
    _Small(12U, 236U, "NAME:", CL_YEL, CL_CARD);
    _CnChar(52U, 234U, CN16_PAN,    CL_WHITE, CL_CARD);
    _CnChar(70U, 234U, CN16_ZHENG,  CL_WHITE, CL_CARD);
    _CnChar(88U, 234U, CN16_TONG,   CL_WHITE, CL_CARD);
    _Small(112U, 236U, "MAJ:", CL_YEL, CL_CARD);
    _CnChar(148U, 234U, CN16_YING,  CL_CYAN, CL_CARD);
    _CnChar(166U, 234U, CN16_YONG,  CL_CYAN, CL_CARD);
    _CnChar(184U, 234U, CN16_WU,    CL_CYAN, CL_CARD);
    _CnChar(202U, 234U, CN16_LI,    CL_CYAN, CL_CARD);

    _Small(12U, 252U, "ID   : 249051191040", CL_WHITE, CL_CARD);
    _Small(12U, 264U, "SCHOOL: imun", CL_WHITE, CL_CARD);

    _Footer("TPAD: NEXT PAGE");
}

/* =====================================================================
 * PAGE 3 : 操作指南
 * ==================================================================== */
static void _DrawGuide(void)
{
    _Gradient();
    _Header("STM32 MONITOR");

    _Small(12U, 40U, "UART CMD  115200 8N1", CL_YEL, _BgAt(40U));
    _Card(52U, 188U);
    _Small(14U, 56U, "1 LED ON (7 COLORS)", CL_WHITE, CL_CARD);
    _Small(14U, 70U, "2 LED OFF", CL_WHITE, CL_CARD);
    _Small(14U, 84U, "3 SOS BEEP ON", CL_WHITE, CL_CARD);
    _Small(14U, 98U, "4 BEEP OFF", CL_WHITE, CL_CARD);
    _Small(14U, 112U, "0 ALL OFF", CL_WHITE, CL_CARD);

    _Small(12U, 146U, "KEYS / TPAD", CL_YEL, CL_CARD);
    _Small(14U, 162U, "K1 SHORT : SOS ON/OFF", CL_CYAN, CL_CARD);
    _Small(14U, 176U, "K1 LONG1S: LCD BACKLIGHT", CL_CYAN, CL_CARD);

    _Small(12U, 194U, "K2 : PAGE + 7-COLOR", CL_WHITE, _BgAt(194U));
    _Small(12U, 208U, "TPAD/TOUCH: NEXT PAGE", CL_WHITE, _BgAt(208U));
    _Small(12U, 222U, "page switch needs backlight", CL_GRAY, _BgAt(222U));
    _Small(12U, 236U, "SERIAL 1/2 also set LED", CL_GRAY, _BgAt(236U));

    _Footer("TPAD: BACK TO PAGE 1");
}

/* =====================================================================
 * PAGE 4 : MPU6050 运动 / 计步
 * 布局参考老师演示: 加速度 raw / 陀螺仪 raw / 步数 / 步频 / 运动状态
 * ==================================================================== */
/* 只重画会变的数值区, 整页绘制和 100ms 刷新共用 */
static void _DrawMotionValues(void)
{
    char b[32];
    uint16_t col = s_st.mpu_online ? CL_GREEN : CL_RED;

    /* 在线状态 */
    ILI9341_FillColor(14U, 40U, 224U, 47U, _BgAt(40U));
    snprintf(b, sizeof(b), "MPU6050 : %s",
             s_st.mpu_online ? "ONLINE" : "OFFLINE");
    _Small(14U, 40U, b, col, _BgAt(40U));

    ILI9341_FillColor(14U, 54U, 224U, 61U, _BgAt(54U));
    snprintf(b, sizeof(b), "WHO_AM_I = %s",
             s_st.mpu_online ? "0x68" : "CHECK WIRING");
    _Small(14U, 54U, b, col, _BgAt(54U));

    /* 加速度 raw */
    ILI9341_FillColor(14U, 84U, 224U, 107U, CL_CARD);
    snprintf(b, sizeof(b), "X:%6d  Y:%6d", (int)s_st.ax, (int)s_st.ay);
    _Small(14U, 86U, b, CL_CYAN, CL_CARD);
    snprintf(b, sizeof(b), "Z:%6d", (int)s_st.az);
    _Small(14U, 102U, b, CL_CYAN, CL_CARD);

    /* 陀螺仪 raw */
    ILI9341_FillColor(14U, 154U, 224U, 177U, CL_CARD);
    snprintf(b, sizeof(b), "X:%6d  Y:%6d", (int)s_st.gx, (int)s_st.gy);
    _Small(14U, 156U, b, CL_CYAN, CL_CARD);
    snprintf(b, sizeof(b), "Z:%6d", (int)s_st.gz);
    _Small(14U, 172U, b, CL_CYAN, CL_CARD);

    /* 步数 / 步频 / 状态 */
    ILI9341_FillColor(14U, 210U, 224U, 226U, CL_CARD);
    snprintf(b, sizeof(b), "STEPS : %06lu", (unsigned long)s_st.steps);
    _BigStr(16U, 210U, b, 2U, CL_YEL, CL_CARD);

    ILI9341_FillColor(14U, 232U, 224U, 239U, CL_CARD);
    snprintf(b, sizeof(b), "SPM   : %03u", (unsigned)s_st.cadence);
    _Small(14U, 232U, b, CL_CYAN, CL_CARD);

    ILI9341_FillColor(14U, 246U, 224U, 253U, CL_CARD);
    snprintf(b, sizeof(b), "ACT   : %s",
             Pedometer_ActivityName(s_st.activity));
    _Small(14U, 246U, b, CL_WHITE, CL_CARD);
}

static void _DrawMotion(void)
{
    _Gradient();
    _Header("STM32 MONITOR");

    _Small(14U, 70U, "ACCELEROMETER (raw)", CL_YEL, CL_CARD);
    _Card(66U, 132U);

    _Small(14U, 140U, "GYROSCOPE (raw)", CL_YEL, CL_CARD);
    _Card(136U, 202U);

    _Small(14U, 206U, "STEP COUNTER", CL_YEL, CL_CARD);
    _Card(206U, 278U);

    _DrawMotionValues();
    _Footer("TPAD: BACK TO PAGE 1");
}

/* ---- 动态区局部刷新 (每 100ms) ---- */
static void _RefreshDynamic(void)
{
    char b[32];

    if (s_page == LCD_UI_PAGE_TIME)
    {
        snprintf(b, sizeof(b), "%02u:%02u:%02u",
                 (unsigned)s_st.hour, (unsigned)s_st.min, (unsigned)s_st.sec);
        _Val(20U, 48U, 200U, 32U, b, 4U, CL_YEL, CL_CARD);

        snprintf(b, sizeof(b), "%04u-%02u-%02u  %s",
                 (unsigned)s_st.year, (unsigned)s_st.month, (unsigned)s_st.day,
                 _WeekName(s_st.week));
        _Val(16U, 90U, 208U, 16U, b, 2U, CL_WHITE, _BgAt(90U));

        snprintf(b, sizeof(b), "TEMP %d C", s_st.temp);
        _Val(16U, 132U, 208U, 24U, b, 3U, CL_YEL, CL_CARD);
        snprintf(b, sizeof(b), "HUMI %d %%", s_st.humi);
        _Val(16U, 166U, 208U, 24U, b, 3U, CL_CYAN, CL_CARD);
        _DrawDhtStatus();   /* WAIT/OK/ERR 也要跟着刷新 */
    }
    else if (s_page == LCD_UI_PAGE_STATUS)
    {
        _Small(52U, 40U, s_st.led_on ? "ON  / 7-COLOR LOOP" : "OFF",
               s_st.led_on ? CL_GREEN : CL_GRAY, _BgAt(40U));
        {
            uint8_t i;
            for (i = 0U; i < 7U; i++)
            {
                uint16_t bx = (uint16_t)(14U + i * 30U);
                uint16_t fill = s_st.led_on ? C(s_color565[i]) : CL_GRAY;
                ILI9341_FillColor(bx, 78U, (uint16_t)(bx + 27U), 104U, fill);
                if (s_st.led_on && i == s_st.led_color)
                {
                    ILI9341_FillColor(bx, 78U, (uint16_t)(bx + 27U), 78U, CL_WHITE);
                    ILI9341_FillColor(bx, 104U, (uint16_t)(bx + 27U), 104U, CL_WHITE);
                    ILI9341_FillColor(bx, 78U, bx, 104U, CL_WHITE);
                    ILI9341_FillColor((uint16_t)(bx + 27U), 78U,
                                      (uint16_t)(bx + 27U), 104U, CL_WHITE);
                }
            }
        }
        _Small(52U, 124U, s_st.beep_sos ? "SOS PLAYING" : "IDLE",
               s_st.beep_sos ? CL_RED : CL_GRAY, _BgAt(124U));
        snprintf(b, sizeof(b), "CMD : %c",
                 (s_st.last_cmd >= 0x20U && s_st.last_cmd <= 0x7EU)
                     ? (char)s_st.last_cmd : '-');
        _Small(14U, 142U, b, CL_CYAN, CL_CARD);
        _Small(14U, 156U, "KEY :", CL_CYAN, CL_CARD);
        ILI9341_FillColor(56U, 156U, 224U, 163U, CL_CARD);
        _Small(56U, 156U, _KeyName(s_st.last_key), CL_CYAN, CL_CARD);
    }
    /* PAGE 3 是静态指南, 无需刷新 */
    else if (s_page == LCD_UI_PAGE_MOTION)
    {
        _DrawMotionValues();   /* raw 六轴 + 步数/步频/状态 */
    }
}

/* =====================================================================
 * 对外 API
 * ==================================================================== */
void LCD_UI_Init(void)
{
    ILI9341_Init();                       /* FSMC + 背光(低电平亮) + 寄存器表 */
    ILI9341_GramScan(LCD_UI_SCAN_MODE);   /* MADCTL = 0xC8, 实机文字正常 */
    s_page = LCD_UI_PAGE_TIME;
    s_bl_on = 1U;
    s_st.dht_state = 0U;                  /* WAIT */
}

void LCD_UI_ShowPage(uint8_t page)
{
    if (page >= LCD_UI_PAGE_CNT) { page = LCD_UI_PAGE_TIME; }
    s_page = page;
    if (s_page == LCD_UI_PAGE_TIME)        { _DrawTime(); }
    else if (s_page == LCD_UI_PAGE_STATUS) { _DrawStatus(); }
    else if (s_page == LCD_UI_PAGE_GUIDE)  { _DrawGuide(); }
    else                                   { _DrawMotion(); }
}

void LCD_UI_NextPage(void)
{
    LCD_UI_ShowPage((uint8_t)((s_page + 1U) % LCD_UI_PAGE_CNT));
}

void LCD_UI_TogglePage(void)
{
    LCD_UI_NextPage();
}

void LCD_UI_Refresh(void)
{
    _RefreshDynamic();
}

uint8_t LCD_UI_GetPage(void)
{
    return s_page;
}

/* ---- 状态写入 ---- */
void LCD_UI_SetState(const LCD_UI_State_t *s)
{
    /* 只同步"设备状态/事件"这几项。
       时间、温湿度、DHT 状态、步数都由各自任务直接写 s_st;
       如果这里整结构体覆盖, 会把它们清成 0 (时间显示 00:00:00、
       温度显示 0 的老 bug 就是这个原因)。 */
    if (s == (const LCD_UI_State_t *)0) { return; }
    s_st.led_on   = s->led_on;
    s_st.led_color = s->led_color;
    s_st.beep_sos = s->beep_sos;
    s_st.last_cmd = s->last_cmd;
    s_st.last_key = s->last_key;
}

void LCD_UI_SetTime(uint16_t y, uint8_t mo, uint8_t d, uint8_t w,
                    uint8_t h, uint8_t mi, uint8_t se)
{
    s_st.year = y; s_st.month = mo; s_st.day = d; s_st.week = w;
    s_st.hour = h; s_st.min = mi; s_st.sec = se;
}

void LCD_UI_SetTH(int temp, int humi)
{
    s_st.temp = temp; s_st.humi = humi;
}

void LCD_UI_SetDhtState(uint8_t st)
{
    s_st.dht_state = st;
}

void LCD_UI_SetDev(uint8_t led_on, uint8_t led_color, uint8_t beep_sos)
{
    s_st.led_on = led_on;
    s_st.led_color = led_color;
    s_st.beep_sos = beep_sos;
}

void LCD_UI_SetEvent(uint8_t last_cmd, uint8_t last_key)
{
    s_st.last_cmd = last_cmd;
    s_st.last_key = last_key;
}

/* ---- 兼容旧接口 ---- */
void LCD_UI_SetDhtOK(uint8_t ok)
{
    LCD_UI_SetDhtState(ok ? 1U : 2U);
}

void LCD_UI_SetMpuOK(uint8_t ok)
{
    s_st.mpu_online = ok ? 1U : 0U;   /* Motion 页显示 ONLINE / OFFLINE */
}

void LCD_UI_SetSteps(uint32_t steps)
{
    s_st.steps = steps;
}

uint32_t LCD_UI_GetSteps(void)
{
    return s_st.steps;
}

void LCD_UI_SetPedometer(uint32_t steps, uint16_t cadence,
                         uint8_t activity, uint8_t online)
{
    s_st.steps    = steps;
    s_st.cadence  = cadence;
    s_st.activity = activity;
    s_st.mpu_online = online ? 1U : 0U;
}

void LCD_UI_SetMotion(int16_t ax, int16_t ay, int16_t az,
                      int16_t gx, int16_t gy, int16_t gz)
{
    s_st.ax = ax; s_st.ay = ay; s_st.az = az;
    s_st.gx = gx; s_st.gy = gy; s_st.gz = gz;
}

uint8_t LCD_UI_HitTest(uint16_t x, uint16_t y)
{
    (void)x; (void)y;
    return LCD_UI_HIT_NONE;   /* 不再用触摸屏翻页 */
}

/* ---- 背光 ---- */
void LCD_UI_ToggleBacklight(void)
{
    s_bl_on = (uint8_t)(s_bl_on ? 0U : 1U);
    ILI9341_BackLed_Control(s_bl_on);
}

uint8_t LCD_UI_IsBacklightOn(void)
{
    return s_bl_on;
}

/* 兼容性入口 (保留, 但实际翻页由 lcd_task 调 LCD_UI_NextPage) */
void LCD_UI_RequestSwitch(void)
{
    if (g_hTaskLcd) { xTaskNotifyGive(g_hTaskLcd); }
}
