/* =====================================================================
 * bsp_rtc.c - STM32F10x 内部 RTC, 寄存器直写 (不依赖标准库 RTC 文件)
 *
 * 时钟源: 优先 LSE 32.768kHz; 起振失败自动回退 LSI (~40kHz)。
 * 预分频: LSE -> 32767 (32768Hz 分频到 1Hz); LSI -> 40000-1 (近似)。
 * 掉电走时: BKP_DR1 = 0x5A5A 标志 + CR1220 电池。
 * 首次上电: 用 __DATE__/__TIME__ 换算出 "本地时间", 减 8 小时存 UTC 秒。
 * 显示: RTC_GetTime() 取 UTC 秒 +8 小时 -> 年月日星期时分秒 (北京时间)。
 *
 * 说明: 用寄存器直写而非 stm32f10x_rtc.c, 是为了不往工程里加新库文件,
 *       保持"不推翻现有架构"。所有写法 AC5/AC6 都兼容。
 * ===================================================================== */
#include "bsp_rtc.h"
#include "stm32f10x.h"

/* ---- 备份域magic ---- */
#define RTC_BKP_MAGIC        ((uint16_t)0x5A5AU)

/* ---- RCC / PWR / BKP / RTC 寄存器位 (CMSIS V1.30 头文件不全, 用位宏) ---- */
#define BIT_PWREN            ((uint32_t)(1UL << 28))   /* RCC_APB1ENR.BKPEN */
#define BIT_BKPEN            ((uint32_t)(1UL << 27))   /* RCC_APB1ENR.PWREN */
#define BIT_DBP              ((uint32_t)(1UL << 8))    /* PWR_CR.DBP */
#define BIT_LSEON            ((uint32_t)(1UL << 0))    /* RCC_BDCR.LSEON */
#define BIT_LSERDY           ((uint32_t)(1UL << 1))    /* RCC_BDCR.LSERDY */
#define BIT_LSION            ((uint32_t)(1UL << 0))    /* RCC_CSR.LSION */
#define BIT_LSIRDY           ((uint32_t)(1UL << 1))    /* RCC_CSR.LSIRDY */
#define RTCSEL_LSE           ((uint32_t)(1UL << 8))    /* RCC_BDCR.RTCSEL=01 */
#define RTCSEL_LSI           ((uint32_t)(2UL << 8))    /* RCC_BDCR.RTCSEL=10 */
#define BIT_RTCEN            ((uint32_t)(1UL << 15))   /* RCC_BDCR.RTCEN */
#define BIT_RTC_CNF          ((uint32_t)(1UL << 4))    /* RTC_CRL.CNF */
#define BIT_RTC_RSF          ((uint32_t)(1UL << 5))    /* RTC_CRL.RSF */

static volatile uint8_t s_use_lse = 1U;   /* 1=LSE, 0=LSI (回退时) */

/* ---- 小的忙等 (配置阶段, 调度器还没启动) ---- */
static void rtc_wait(volatile uint32_t n)
{
    while (n--)
    {
        __NOP();
    }
}

/* ---- 公历日期 <-> "从1970-01-01起的天数" (Howard Hinnant 算法, 纯整数) ---- */
static int32_t days_from_civil(int32_t y, uint8_t m, uint8_t d)
{
    int32_t era, yoe, doy, doe;
    y -= (m <= 2U) ? 1 : 0;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (int32_t)((153U * (uint32_t)(m + (m > 2U ? (uint8_t)-3 : (uint8_t)9)) + 2U) / 5U)
          + (int32_t)d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void civil_from_days(int32_t z, RTC_Time_t *t)
{
    int32_t era, doe, yoe, y, doy, mp, dd, mm;

    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    dd = doy - (153 * mp + 2) / 5 + 1;
    mm = mp + (mp < 10 ? 3 : -9);
    y += (mm <= 2) ? 1 : 0;

    t->year  = (uint16_t)y;
    t->month = (uint8_t)mm;
    t->day   = (uint8_t)dd;
    /* 1970-01-01 是周四: (days+4)%7, 0=周日 */
    t->week  = (uint8_t)((z - 719468 + 4) % 7);
}

/* ---- 解析 __DATE__ / __TIME__ 为 UTC 秒 (本地时间 -8h) ---- */
static uint32_t build_utc(void)
{
    static const char *mon = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *date = __DATE__;   /* "Dec 22 2026" */
    const char *time = __TIME__;   /* "14:20:24"   */
    int yy = 2026, mm = 1, dd = 1, hh = 0, mi = 0, ss = 0;
    int i;
    int32_t days;
    int32_t utc;

    /* 月份: 三个字母匹配 */
    for (i = 0; i < 12; i++)
    {
        if (date[0] == mon[i * 3] && date[1] == mon[i * 3 + 1] && date[2] == mon[i * 3 + 2])
        {
            mm = i + 1;
            break;
        }
    }
    /* 日: __DATE__[4..5], 年: [7..10] */
    dd = (date[4] - '0') * 10 + (date[5] - '0');
    yy = (date[7] - '0') * 1000 + (date[8] - '0') * 100 +
         (date[9] - '0') * 10 + (date[10] - '0');
    /* 时: __TIME__[0..1], 分: [3..4], 秒: [6..7] */
    hh = (time[0] - '0') * 10 + (time[1] - '0');
    mi = (time[3] - '0') * 10 + (time[4] - '0');
    ss = (time[6] - '0') * 10 + (time[7] - '0');

    days = days_from_civil(yy, (uint8_t)mm, (uint8_t)dd);
    utc = days * 86400 + hh * 3600 + mi * 60 + ss - 8 * 3600;  /* 本地->UTC */
    if (utc < 0) utc = 0;
    return (uint32_t)utc;
}

/* ---- 写 RTC 计数器 (须在 CNF=1 配置模式下调用) ---- */
static void rtc_set_cnt(uint32_t utc)
{
    RTC->CNTH = (uint16_t)(utc >> 16);
    RTC->CNTL = (uint16_t)(utc & 0xFFFFUL);
}

void RTC_SetUtc(uint32_t utc)
{
    /* 等待上一次写完成 */
    RTC->CRL &= ~BIT_RTC_RSF;
    while ((RTC->CRL & BIT_RTC_RSF) == 0UL) { }

    RTC->CRL |= BIT_RTC_CNF;              /* 进入配置模式 */
    rtc_set_cnt(utc);
    RTC->CRL &= ~BIT_RTC_CNF;             /* 退出配置模式 */
}

uint32_t RTC_GetUtc(void)
{
    uint32_t hi, lo;
    /* 读秒计数器: 先读高, 再读低, 再读高确认 (避免跨秒不一致) */
    do
    {
        hi = (uint32_t)RTC->CNTH;
        lo = (uint32_t)RTC->CNTL;
    } while (hi != (uint32_t)RTC->CNTH);
    return (hi << 16) | lo;
}

void RTC_GetTime(RTC_Time_t *t)
{
    uint32_t local;
    int32_t days, secOfDay;
    uint32_t utc = RTC_GetUtc();

    local = utc + 8UL * 3600UL;            /* UTC -> 北京时间 */
    days = (int32_t)(local / 86400UL);
    secOfDay = (int32_t)(local % 86400UL);

    civil_from_days(days, t);
    t->hour = (uint8_t)(secOfDay / 3600);
    t->min  = (uint8_t)((secOfDay % 3600) / 60);
    t->sec  = (uint8_t)(secOfDay % 60);
}

void RTC_Init(void)
{
    volatile uint32_t timeout;

    /* 1) 使能 PWR / BKP 时钟, 允许写备份域 */
    RCC->APB1ENR |= BIT_BKPEN | BIT_PWREN;
    PWR->CR |= BIT_DBP;

    /* 2) 尝试 LSE 起振 */
    RCC->BDCR |= BIT_LSEON;
    timeout = 0UL;
    while ((RCC->BDCR & BIT_LSERDY) == 0UL)
    {
        timeout++;
        if (timeout > 2000000UL) { break; }
    }

    if ((RCC->BDCR & BIT_LSERDY) != 0UL)
    {
        s_use_lse = 1U;
        RCC->BDCR &= ~((uint32_t)(3UL << 8));   /* RTCSEL 清零 */
        RCC->BDCR |= RTCSEL_LSE;                /* 选 LSE */
    }
    else
    {
        /* LSE 失败 -> 回退 LSI */
        s_use_lse = 0U;
        RCC->BDCR &= ~BIT_LSEON;
        RCC->CSR |= BIT_LSION;
        timeout = 0UL;
        while ((RCC->CSR & BIT_LSIRDY) == 0UL)
        {
            timeout++;
            if (timeout > 2000000UL) { break; }
        }
        RCC->BDCR &= ~((uint32_t)(3UL << 8));
        RCC->BDCR |= RTCSEL_LSI;                /* 选 LSI */
    }

    RCC->BDCR |= BIT_RTCEN;                     /* 使能 RTC */

    /* 3) 等待寄存器同步 */
    RTC->CRL &= ~BIT_RTC_RSF;
    while ((RTC->CRL & BIT_RTC_RSF) == 0UL) { }

    /* 4) 进入配置模式, 设预分频 */
    RTC->CRL |= BIT_RTC_CNF;
    RTC->PRLH = 0x0000U;
    RTC->PRLL = (s_use_lse != 0U) ? (uint16_t)0x7FFFU : (uint16_t)39999U;

    /* 5) 首次上电 (BKP_DR1 非 magic) -> 用编译时刻设 UTC */
    if (BKP->DR1 != RTC_BKP_MAGIC)
    {
        rtc_set_cnt(build_utc());
        BKP->DR1 = RTC_BKP_MAGIC;
    }

    /* 6) 退出配置模式 */
    RTC->CRL &= ~BIT_RTC_CNF;
    rtc_wait(1000UL);
}
