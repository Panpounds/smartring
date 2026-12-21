/* =====================================================================
 * lcd_task.c - 第 6 个任务: LCD 显示 + 按键/触摸双入口切页 (优先级 2, 最低)
 *
 * 由主任务 AppTaskCreate 创建, 与原有 5 个任务并存, 不改任何中断。
 *   - LCD_UI_Init() / 首屏已在 main() 中(调度器启动前)完成, 上电即可见
 *   - 三页卡片 GUI: 1/3 Smart Band, 2/3 Motion, 3/3 About
 *   - 界面切换有三种入口, 互不影响且都保留:
 *       1) K1 长按 -> 任务通知, 循环 1/3 -> 2/3 -> 3/3
 *       2) 触摸黄色按钮 -> LCD_UI_HitTest 命中后切到按钮对应页
 *          ([Motion >] / [< Back] / [About >])
 *       3) 触摸按钮以外的下半屏 -> 兜底循环切页 (容忍校准误差)
 *   - 步数一变化立即局部重绘, 不等刷新周期, "晃一步走一步" 马上见效
 *   - 数值每 300ms 周期刷新 (温湿度/运行秒数/六轴 raw)
 *   - 触摸轮询 50ms, 全在任务上下文, 中断里绝不刷 LCD / 读触摸
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_xpt2046_lcd.h"

#define LCD_POLL_MS     (50U)   /* 触摸轮询周期 */
#define LCD_REFRESH_MS  (300U)  /* 动态数值刷新周期 */

void vTaskLcd(void *arg)
{
    uint32_t lastRefresh = 0U;
    uint32_t lastSteps = 0U;
    uint16_t tx = 0U, ty = 0U;

    (void)arg;

    /* 触摸 GPIO + 模拟 SPI 初始化 (不使用中断), 与 LCD 同属这个任务的资源 */
    XPT2046_Init();

    for (;;) {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LCD_POLL_MS)) > 0) {
            LCD_UI_NextPage();           /* K1 长按一次, 循环下一页 */
            Log("LCD", "page -> %u/3 (K1 long)\r\n",
                (unsigned)LCD_UI_GetPage() + 1U);
        }

        /* 手指触摸: 一次按压只触发一次 (锁存在 XPT2046_HitPanel 内) */
        if (XPT2046_HitPanel(&tx, &ty)) {
            uint8_t target = LCD_UI_HitTest(tx, ty);
            if (target != LCD_UI_HIT_NONE) {
                LCD_UI_ShowPage(target);
                Log("TOUCH", "button x=%u y=%u -> %u/3\r\n",
                    (unsigned)tx, (unsigned)ty,
                    (unsigned)LCD_UI_GetPage() + 1U);
            } else {
                /* 未命中按钮(含 AD 映射不可信的兜底): 循环切页, 保证触屏能切 */
                LCD_UI_NextPage();
                Log("TOUCH", "hit x=%u y=%u -> next %u/3\r\n",
                    (unsigned)tx, (unsigned)ty,
                    (unsigned)LCD_UI_GetPage() + 1U);
            }
        }

        /* 步数一变化就局部重绘, 不等 300ms 周期, "晃一步走一步" 立即见效 */
        if (LCD_UI_GetSteps() != lastSteps) {
            lastSteps = LCD_UI_GetSteps();
            LCD_UI_Refresh();
        }

        if (BSP_GetTickMs() - lastRefresh >= LCD_REFRESH_MS) {
            lastRefresh = BSP_GetTickMs();
            LCD_UI_Refresh();            /* 周期刷新当前页的动态数值 */
        }
    }
}
