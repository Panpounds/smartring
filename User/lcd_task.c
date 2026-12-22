/* =====================================================================
 * lcd_task.c - LCD 显示任务 (优先级 2, 最低)
 *
 * 翻页入口: TPAD1 电容键 (PA1) 或 XPT2046 电阻触摸屏整屏点按,
 *           按一次切一页 1->2->3->4->1。
 *   - 不定时翻页, 不自动循环; 用户不动就停在当页
 *   - 背光关闭时不响应触摸 (避免黑屏时误翻页)
 *   - 二次确认/按住不连发由 TPAD_Scan() / XPT2046_HitPanel() 保证
 *   - 翻页后整屏重画; 平时每 100ms 只刷新动态区, 避免闪烁
 * 时间: 每秒读一次 RTC (北京时间) 送给 UI。
 * 状态: LED/BEEP/按键/串口命令由其它任务写入 g_ui, 这里统一刷新显示。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include "bsp_tpad.h"
#include "bsp_xpt2046_lcd.h"
#include "bsp_rgb.h"
#include <stdio.h>

#define LCD_REFRESH_MS   (100U)   /* 动态区刷新周期: 100ms */
#define LCD_TIME_MS      (1000U)  /* 时间读取周期: 1000ms */
#define TPAD_POLL_MS     (20U)    /* 电容键轮询周期: 20ms */
#define PAGE_COOLDOWN_MS (250U)   /* 翻页冷却, 一次物理动作只切一页 */

/* 全局显示状态 (由其它任务更新, 见 app_config.c) */
extern volatile LCD_UI_State_t g_ui;
extern volatile uint8_t g_last_key;
extern volatile uint8_t g_last_cmd;
extern volatile uint8_t g_sos_on;

void vTaskLcd(void *arg)
{
    TickType_t lastRefresh = 0U;
    TickType_t lastTime = 0U;
    TickType_t lastPage = 0U;
    RTC_Time_t t;

    (void)arg;

    /* 电容键初始化 (5 次中位数校准基准), 调度器已启动, 可在任务里做 */
    TPAD_Init();

    /* 电阻触摸屏初始化: PE4=PENIRQ, PD13=CS, PE0=CLK, PE2=MOSI, PE3=MISO。
       之前驱动文件在工程里但没有被调用, 所以摸屏幕没有任何反应。 */
    XPT2046_Init();
    Log("TOUCH", "XPT2046 ready, PENIRQ=%u, TPAD base=%u val=%u\r\n",
        (unsigned)XPT2046_PENIRQ_READ(),
        (unsigned)TPAD_GetBase(), (unsigned)TPAD_GetVal());

    /* 上电首屏: 调一次状态, 显示 PAGE 1 */
    g_ui.led_on = (uint8_t)RGB_IsOn();
    g_ui.led_color = RGB_GetColorIndex();
    g_ui.beep_sos = g_sos_on;
    LCD_UI_SetState((const LCD_UI_State_t *)&g_ui);
    LCD_UI_ShowPage(LCD_UI_PAGE_TIME);

    for (;;)
    {
        TickType_t now = xTaskGetTickCount();

        /* ---- 翻页: TPAD 电容键 或 电阻触摸屏整屏点按 ---- */
        {
            uint8_t page_evt = TPAD_Scan();
            uint16_t tx = 0U, ty = 0U;

            if (XPT2046_HitPanel(&tx, &ty) != 0U)
            {
                page_evt = 1U;
                Log("TOUCH", "tap x=%u y=%u\r\n", (unsigned)tx, (unsigned)ty);
            }

            /* K2 短按翻页请求 (key_task 置位) */
            if (g_page_sw_req != 0U)
            {
                g_page_sw_req = 0U;           /* 取走即清零, 一次按只翻一页 */
                page_evt = 1U;
            }

            if (page_evt != 0U)
            {
                /* 背光关闭时不翻页 */
                if (LCD_UI_IsBacklightOn() != 0U)
                {
                    if ((now - lastPage) >= pdMS_TO_TICKS(PAGE_COOLDOWN_MS))
                    {
                        lastPage = now;
                        LCD_UI_NextPage();      /* 整屏重画 */
                    }
                }
            }
        }

        /* ---- 每秒读 RTC 时间 ---- */
        if ((now - lastTime) >= pdMS_TO_TICKS(LCD_TIME_MS))
        {
            lastTime = now;
            RTC_GetTime(&t);
            LCD_UI_SetTime(t.year, t.month, t.day, t.week,
                           t.hour, t.min, t.sec);
        }

        /* ---- 汇总各任务状态, 送 UI ---- */
        g_ui.led_on = (uint8_t)RGB_IsOn();
        g_ui.led_color = RGB_GetColorIndex();   /* 当前颜色, 状态页白框高亮 */
        g_ui.beep_sos = g_sos_on;
        g_ui.last_cmd = g_last_cmd;
        g_ui.last_key = g_last_key;
        LCD_UI_SetState((const LCD_UI_State_t *)&g_ui);

        /* ---- 每 100ms 局部刷新动态区 ---- */
        if ((now - lastRefresh) >= pdMS_TO_TICKS(LCD_REFRESH_MS))
        {
            lastRefresh = now;
            LCD_UI_Refresh();
        }

        /* ---- 兼容旧的任务通知入口 (K1 长按等) ---- */
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TPAD_POLL_MS)) > 0U)
        {
            /* 保留: 目前仅背光切换不在此处理, 此处仅消费通知避免堆积 */
        }
    }
}
