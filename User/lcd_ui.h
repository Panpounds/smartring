#ifndef __LCD_UI_H
#define __LCD_UI_H

#include <stdint.h>   /* uint8_t / uint16_t / int16_t / uint32_t */

/* =====================================================================
 * lcd_ui.h - LCD 界面状态管理 (三页卡片式 GUI, 复刻 Smart Band 示例图)
 *
 *   1/3  Smart Band : STEPS 大数字 + 进度条 + ENVIRONMENT(TEMP/HUMI/RUN)
 *                     + DHT11/MPU6050 状态行 + [Motion >] 按钮
 *   2/3  Motion     : ACCELEROMETER (raw) / GYROSCOPE (raw)
 *                     + TEMP / STEP + [< Back] [About >] 按钮
 *   3/3  About      : 个人信息 (姓名/学号/专业/学校) + [< Back] 按钮
 *
 * 切页双入口: K1 长按发任务通知 + vTaskLcd 内触摸命中;
 * 中断里不做任何 LCD 刷新。
 * ===================================================================== */

/* ---- 个人信息: 请核对! 与实际不一致时改这里即可, 不用改绘制代码 ---- */
#define LCD_UI_SCHOOL   "IMUN"
#define LCD_UI_NAME     "Pan Zhengtong"
#define LCD_UI_STUID    "249051191040"
/* 专业 = 应用物理 (Applied Physics)。
   屏幕 3/3 页 MAJOR 行用 User/font_cn16.h 的 16x16 中文点阵显示汉字
   "应用物理"; 本宏是 ASCII 后备值, 便于检索与降级。 */
#define LCD_UI_MAJOR    "Applied Physics"

/* ---- 页号 (0..2), 显示时 +1 即为照片里的 1/3 2/3 3/3 ---- */
#define LCD_UI_PAGE_BAND     (0U)   /* 1/3 Smart Band */
#define LCD_UI_PAGE_MOTION   (1U)   /* 2/3 Motion */
#define LCD_UI_PAGE_ABOUT    (2U)   /* 3/3 About */
#define LCD_UI_PAGE_CNT      (3U)
/* 兼容旧调用 (main.c / lcd_task.c 曾用 P1/P2) */
#define LCD_UI_PAGE_P1       LCD_UI_PAGE_BAND
#define LCD_UI_PAGE_P2       LCD_UI_PAGE_MOTION
/* HitTest 未命中任何按钮 */
#define LCD_UI_HIT_NONE      (0xFFU)

/* 扫描方向: 3 = 竖屏 240x320 正常方向 + RGB 顺序 (与示例图一致)。
   之前用 1(0x48) 会 MX 水平镜像 + BGR 红蓝互换, 出现反字和彩条。
   画面异常时备选: 8=正常方向但BGR, 9=水平镜像但RGB, 4=180度+BGR, 6=横屏。 */
#define LCD_UI_SCAN_MODE  (3U)

void    LCD_UI_Init(void);                    /* ILI9341_Init + GramScan */
void    LCD_UI_ShowPage(uint8_t page);        /* 先清屏再整页重绘 */
void    LCD_UI_TogglePage(void);              /* 循环下一页 (兼容旧名) */
void    LCD_UI_NextPage(void);
void    LCD_UI_Refresh(void);                 /* 局部重绘当前页的动态数值 */
uint8_t LCD_UI_GetPage(void);

/* 触摸命中测试: 传入屏幕坐标, 返回应切换到的页号或 LCD_UI_HIT_NONE。
   各页的黄色按钮区域在本文件 .c 里集中定义。 */
uint8_t LCD_UI_HitTest(uint16_t x, uint16_t y);

/* ---- 数据源接口 (任务上下文调用, 只更新状态, 不刷屏) ---- */
void     LCD_UI_SetTH(int temp, int humi);    /* DHT11 温湿度 */
void     LCD_UI_SetSteps(uint32_t steps);     /* MPU6050 计步数 */
uint32_t LCD_UI_GetSteps(void);
void     LCD_UI_SetMotion(int16_t ax, int16_t ay, int16_t az,
                          int16_t gx, int16_t gy, int16_t gz); /* 六轴 raw */
void     LCD_UI_SetDhtOK(uint8_t ok);         /* 状态行 DHT11  OK/ERR */
void     LCD_UI_SetMpuOK(uint8_t ok);         /* 状态行 MPU6050 OK/ERR */

/* 按键长按触发一次界面切换 (任务上下文调用, 发任务通知给 LCD 任务) */
void    LCD_UI_RequestSwitch(void);

#endif /* __LCD_UI_H */
