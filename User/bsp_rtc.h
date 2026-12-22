#ifndef __BSP_RTC_H
#define __BSP_RTC_H

#include <stdint.h>

/* =====================================================================
 * bsp_rtc.h - STM32F10x 内部 RTC (LSE 32.768kHz, 失败回退 LSI)
 *
 * BKP_DR1 = 0x5A5A 表示时间已初始化; CR1220 后备电池维持掉电走时。
 * RTC 计数器里存的是 UTC 秒, 读取时 +8 小时换算成北京时间。
 * 首次上电用固件编译时刻 __DATE__/__TIME__ (本地时间) -8 小时存 UTC。
 * ===================================================================== */

typedef struct
{
    uint16_t year;   /* 例如 2026 */
    uint8_t  month;  /* 1..12 */
    uint8_t  day;    /* 1..31 */
    uint8_t  hour;   /* 0..23 */
    uint8_t  min;    /* 0..59 */
    uint8_t  sec;    /* 0..59 */
    uint8_t  week;   /* 0=周日, 1=周一 ... 6=周六 */
} RTC_Time_t;

void     RTC_Init(void);
void     RTC_GetTime(RTC_Time_t *t);   /* 返回北京时间 (UTC+8) */
uint32_t RTC_GetUtc(void);             /* 返回 UTC 秒计数 */
void     RTC_SetUtc(uint32_t utc);     /* 手动设置 UTC 秒 */

#endif /* __BSP_RTC_H */
