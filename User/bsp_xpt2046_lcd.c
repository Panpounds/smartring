/* =====================================================================
 * bsp_xpt2046_lcd.c - XPT2046 电阻触摸屏驱动 (软件模拟 SPI)
 *
 * 移植自野火指南者标准库例程 bsp_xpt2046_lcd.c 的时序与滤波思路,
 * 精简为本项目需要的能力: 检测按压、滤波采样、映射屏幕坐标、
 * 判定是否点在中间"黑条"区域。不使用中断, 只在 vTaskLcd 任务里轮询,
 * 中断里不做任何触摸/LCD 操作, 不改动原有 5 个实验任务的中断结构。
 * ===================================================================== */
#include "bsp_xpt2046_lcd.h"

/* 约 1us @72MHz 的短延时, 仅用于模拟 SPI 位时序。
   任务运行期的延时一律走 FreeRTOS 的 vTaskDelay / vTaskDelayUntil。 */
static void XPT2046_DelayUS(volatile uint32_t n)
{
    while (n--) {
        volatile uint8_t uc = 12U;
        while (uc--) { }
    }
}

/* 向 XPT2046 写 8 位控制字 (上升沿锁存) */
static void XPT2046_WriteCMD(uint8_t cmd)
{
    uint8_t i;

    XPT2046_MOSI_0();
    XPT2046_CLK_LOW();

    for (i = 0; i < 8U; i++) {
        if ((cmd >> (7U - i)) & 0x01U) XPT2046_MOSI_1();
        else                          XPT2046_MOSI_0();
        XPT2046_DelayUS(5);
        XPT2046_CLK_HIGH();
        XPT2046_DelayUS(5);
        XPT2046_CLK_LOW();
    }
}

/* 读 XPT2046 输出的 12 位 AD 值 (下降沿移出) */
static uint16_t XPT2046_ReadCMD(void)
{
    uint8_t i;
    uint16_t buf = 0U, tmp;

    XPT2046_MOSI_0();
    XPT2046_CLK_HIGH();

    for (i = 0; i < 12U; i++) {
        XPT2046_CLK_LOW();
        XPT2046_DelayUS(1);
        tmp = XPT2046_MISO();
        buf |= (uint16_t)(tmp << (11U - i));
        XPT2046_CLK_HIGH();
        XPT2046_DelayUS(1);
    }
    return buf;
}

/* 选择一个模拟通道并读回该通道的 12 位 AD 值 */
static uint16_t XPT2046_ReadAdc(uint8_t channel)
{
    uint16_t val;

    XPT2046_CS_SELECT();
    XPT2046_DelayUS(1);
    XPT2046_WriteCMD(channel);
    XPT2046_DelayUS(2);       /* 等待转换完成 / 过滤忙周期 */
    val = XPT2046_ReadCMD();
    XPT2046_CS_DESELECT();

    return val;
}

void XPT2046_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(XPT2046_SPI_GPIO_CLK | XPT2046_PENIRQ_GPIO_CLK, ENABLE);

    /* CLK / MOSI / CS: 普通推挽输出 */
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_10MHz;
    gpio.GPIO_Pin   = XPT2046_SPI_CLK_PIN;
    GPIO_Init(XPT2046_SPI_CLK_PORT, &gpio);
    gpio.GPIO_Pin   = XPT2046_SPI_MOSI_PIN;
    GPIO_Init(XPT2046_SPI_MOSI_PORT, &gpio);
    gpio.GPIO_Pin   = XPT2046_SPI_CS_PIN;
    GPIO_Init(XPT2046_SPI_CS_PORT, &gpio);

    /* MISO / PENIRQ: 上拉输入 */
    gpio.GPIO_Mode  = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_10MHz;
    gpio.GPIO_Pin   = XPT2046_SPI_MISO_PIN;
    GPIO_Init(XPT2046_SPI_MISO_PORT, &gpio);
    gpio.GPIO_Pin   = XPT2046_PENIRQ_GPIO_PIN;
    GPIO_Init(XPT2046_PENIRQ_GPIO_PORT, &gpio);

    XPT2046_CS_DESELECT();
    XPT2046_CLK_LOW();
    XPT2046_MOSI_0();
}

uint8_t XPT2046_IsPressed(void)
{
    static uint8_t s_state = 0U;      /* 0 = 松开, 1 = 按下 */
    static uint8_t s_cnt   = 0U;      /* 滞回计数器 */
    int16_t adx = 0, ady = 0;
    uint8_t pen, adOk, hit;

    /* 两个物理信号任一有效即认为"可能按压", 覆盖板子个体差异:
       1) PENIRQ(PE4) 低电平 —— 野火官方例程的主判据;
       2) 软件 SPI 读回的 12 位 AD 值 —— XPT2046 真正的按压数据,
          真按压时 X/Y 同时落在中间区间, 未按压时接近 0 或满量程。
       只认单一信号会被"PENIRQ 恒高/恒低"或"AD 读不出"架空,
       表现为"点屏完全没反应", 故取"或"。 */
    pen  = (uint8_t)(XPT2046_PENIRQ_READ() == XPT2046_PENIRQ_ACTIVE);
    adOk = (uint8_t)(XPT2046_ReadRaw(&adx, &ady) &&
                     (adx > 150) && (adx < 3950) &&
                     (ady > 150) && (ady < 3950));
    hit  = (uint8_t)(pen || adOk);

    /* 滞回: 连续 3 次(约 90ms)命中才判按下, 连续 3 次不命中才判松开。
       偶发总线噪声凑不满连续次数, 不会像早期"无滞回双判据"那样自己跳页;
       再配合 HitPanel 的按下沿锁存 + Lcd_TrySwitch 的 300ms 冷却,
       一次物理按压只翻一页。即使某信号恒有效, 也只锁存一次而绝不自跳。 */
    if (hit) {
        if (s_cnt < 3U) s_cnt++;
        if (s_cnt >= 3U) s_state = 1U;
    } else {
        if (s_cnt > 0U) s_cnt--;
        if (s_cnt == 0U) s_state = 0U;
    }
    return s_state;
}

/* 连续采样 5 组, 去掉最大最小值后求平均 (去毛刺) */
uint8_t XPT2046_ReadRaw(int16_t *adx, int16_t *ady)
{
    int16_t bx[5], by[5];
    int16_t xmin, xmax, ymin, ymax;
    int32_t sx = 0, sy = 0;
    uint8_t i;

    for (i = 0; i < 5U; i++) {
        bx[i] = (int16_t)XPT2046_ReadAdc(XPT2046_CHANNEL_X);
        XPT2046_DelayUS(1);
        by[i] = (int16_t)XPT2046_ReadAdc(XPT2046_CHANNEL_Y);
        XPT2046_DelayUS(1);
    }

    xmin = xmax = bx[0];
    ymin = ymax = by[0];
    for (i = 0; i < 5U; i++) {
        if (bx[i] < xmin) xmin = bx[i];
        if (bx[i] > xmax) xmax = bx[i];
        if (by[i] < ymin) ymin = by[i];
        if (by[i] > ymax) ymax = by[i];
        sx += bx[i];
        sy += by[i];
    }
    sx -= (xmin + xmax);
    sy -= (ymin + ymax);
    *adx = (int16_t)(sx / 3);
    *ady = (int16_t)(sy / 3);

    /* 明显不合理的 AD 值视为本次采样无效 */
    if (*adx < 20 || *adx > 4070 || *ady < 20 || *ady > 4070) return 0U;
    return 1U;
}

static uint16_t XPT2046_Clamp(int32_t v, uint16_t hi)
{
    if (v < 0)   return 0U;
    if (v > hi)  return hi;
    return (uint16_t)v;
}

uint8_t XPT2046_ReadScreen(uint16_t *x, uint16_t *y)
{
    int16_t adx, ady;
    int32_t px, py;

    if (!XPT2046_ReadRaw(&adx, &ady)) return 0U;

    px = ((int32_t)(adx - TOUCH_AD_X_MIN) * (int32_t)TOUCH_SCR_W) /
         (int32_t)(TOUCH_AD_X_MAX - TOUCH_AD_X_MIN);
    py = ((int32_t)(ady - TOUCH_AD_Y_MIN) * (int32_t)TOUCH_SCR_H) /
         (int32_t)(TOUCH_AD_Y_MAX - TOUCH_AD_Y_MIN);

#if TOUCH_X_INVERT
    px = (int32_t)TOUCH_SCR_W - 1 - px;
#endif
#if TOUCH_Y_INVERT
    py = (int32_t)TOUCH_SCR_H - 1 - py;
#endif

    *x = XPT2046_Clamp(px, TOUCH_SCR_W - 1U);
    *y = XPT2046_Clamp(py, TOUCH_SCR_H - 1U);
    return 1U;
}

/* 一次按压只触发一次: 按下沿做判定, 松开后复位。
   返回 1 表示 "点在可切换区域", 由调用方执行切页。 */
uint8_t XPT2046_HitPanel(uint16_t *x, uint16_t *y)
{
    static uint8_t s_latched = 0U;
    uint16_t px = 0U, py = 0U;

    if (!XPT2046_IsPressed()) {
        s_latched = 0U;       /* 必须松手才复位, 一次按压只切一页 */
        return 0U;
    }
    if (s_latched) return 0U;
    s_latched = 1U;

#if TOUCH_FULLSCREEN
    /* 整屏可切: 只读一次坐标供串口打印, 不做任何区域/AD 有效性判定 */
    (void)XPT2046_ReadScreen(&px, &py);
    if (x) *x = px;
    if (y) *y = py;
    return 1U;
#else
    {
        uint8_t ok = XPT2046_ReadScreen(&px, &py);
        if (x) *x = px;
        if (y) *y = py;

        /* 映射不可信时兜底: 只要确实按压, 仍允许切页 */
        if (!ok) return TOUCH_ANY_FALLBACK ? 1U : 0U;

        if ((int32_t)px >= (int32_t)TOUCH_HIT_X0 &&
            (int32_t)px <= (int32_t)TOUCH_HIT_X1 &&
            (int32_t)py >= (int32_t)TOUCH_HIT_Y0 &&
            (int32_t)py <= (int32_t)TOUCH_HIT_Y1) return 1U;
        return 0U;
    }
#endif
}
