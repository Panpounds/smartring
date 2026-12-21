#ifndef __LCD_UI_H
#define __LCD_UI_H

#include <stdint.h>   /* uint8_t */

/* =====================================================================
 * lcd_ui.h - LCD 界面状态管理 (P1 温湿度 / P2 个人信息)
 *
 * 只被第 6 个任务 vTaskLcd 和按键事件调用; 中断里不做任何 LCD 刷新。
 * ===================================================================== */

/* ---- 个人信息: 请核对! 与实际不一致时改这里即可, 不用改绘制代码 ---- */
#define LCD_UI_SCHOOL   "IMUN"
#define LCD_UI_NAME     "Pan Zhengtong"
#define LCD_UI_STUID    "249051191040"
/* 专业 = 应用物理 (Applied Physics)。
   屏幕 P2 的 MAJOR 行用 User/font_cn16.h 的 16x16 中文点阵显示汉字
   "应用物理"; 本宏是 ASCII 后备值, 便于检索与在禁用中文绘制时降级。 */
#define LCD_UI_MAJOR    "Applied Physics"

#define LCD_UI_PAGE_P1   0U
#define LCD_UI_PAGE_P2   1U

/* 扫描方向: 3 = 竖屏 240x320 正常方向 + RGB 顺序 (与示例图一致)。
   之前用 1(0x48) 会 MX 水平镜像 + BGR 红蓝互换, 出现反字和彩条。
   画面异常时备选: 8=正常方向但BGR, 9=水平镜像但RGB, 4=180度+BGR, 6=横屏。
   绘制坐标不用改, 只改这里一个数字即可。 */
#define LCD_UI_SCAN_MODE  (3U)

void    LCD_UI_Init(void);          /* GUI_Init() -> 内部调 ILI9341_Init() */
void    LCD_UI_ShowPage(uint8_t page);   /* 先清屏再重绘, 无旧文字残留 */
void    LCD_UI_TogglePage(void);
void    LCD_UI_Refresh(void);       /* P1 数值(温度/湿度/运行秒数)周期刷新 */
uint8_t LCD_UI_GetPage(void);

/* 温湿度数据源: 无真实传感器时用可替换的模拟变量;
   dht11_task.c 读到真实数据后调用此函数即可切换为真实值 */
void    LCD_UI_SetTH(int temp, int humi);

/* 按键长按触发一次界面切换 (任务上下文调用, 发任务通知给 LCD 任务) */
void    LCD_UI_RequestSwitch(void);

#endif /* __LCD_UI_H */
