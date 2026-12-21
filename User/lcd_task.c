/* =====================================================================
 * lcd_task.c - 第 6 个任务: LCD 显示 + 触摸屏切页 (优先级 2, 最低)
 *
 * 由主任务 AppTaskCreate 创建, 与原有 5 个任务并存, 不改任何中断。
 *   - LCD_UI_Init() / 首屏已在 main() 中(调度器启动前)完成, 上电即可见
 *   - 界面切换有两种入口, 互不影响且都保留:
 *       1) K1 长按 -> 任务通知 (key_task.c 发通知)
 *       2) 手指按屏幕中间"黑条" -> XPT2046 轮询命中 (本文件)
 *   - P1 数值(温度/湿度/运行秒数)每 300ms 周期重绘
 *   - 触摸轮询 50ms 一次, 在任务上下文进行, 中断里绝不刷 LCD / 读触摸
 * 刷新属于耗时操作, 放在最低优先级任务里, 不阻塞按键/LED/蜂鸣器。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_xpt2046_lcd.h"

#define LCD_POLL_MS     (50U)   /* 触摸轮询周期 */
#define LCD_REFRESH_MS  (300U)  /* P1 数值刷新周期 */

void vTaskLcd(void *arg)
{
    uint32_t lastRefresh = 0U;
    uint16_t tx = 0U, ty = 0U;

    (void)arg;

    /* 触摸 GPIO + 模拟 SPI 初始化 (不使用中断), 与 LCD 同属这个任务的资源 */
    XPT2046_Init();

    for (;;) {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LCD_POLL_MS)) > 0) {
            LCD_UI_TogglePage();         /* K1 长按一次, 切换一次 */
            Log("LCD", "page -> P%d (K1 long)\r\n", (int)LCD_UI_GetPage() + 1);
        }

        /* 手指触摸: 命中中间黑条(默认放宽到下半屏)则切一次, 一次按压只触发一次 */
        if (XPT2046_HitPanel(&tx, &ty)) {
            LCD_UI_TogglePage();
            Log("TOUCH", "hit x=%u y=%u -> P%d\r\n",
                (unsigned)tx, (unsigned)ty, (int)LCD_UI_GetPage() + 1);
        }

        if (BSP_GetTickMs() - lastRefresh >= LCD_REFRESH_MS) {
            lastRefresh = BSP_GetTickMs();
            LCD_UI_Refresh();            /* 周期刷新运行秒数/温湿度 */
        }
    }
}
