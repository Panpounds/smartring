#ifndef __LCD_UI_H
#define __LCD_UI_H

#include <stdint.h>   /* uint8_t / uint16_t / int16_t / uint32_t */

/* =====================================================================
 * lcd_ui.h - 四页面 GUI (STM32 MONITOR, 240x320 竖屏)
 *
 *   PAGE 1 时间 + 环境 : 大号 HH:MM:SS, 日期星期, DHT11 温湿度大数字 + 状态
 *   PAGE 2 系统状态 + 板卡信息 : LED 开关+七色色块, BEEP SOS 状态,
 *                                最近 CMD / KEY, 板卡信息
 *   PAGE 3 操作指南 : 串口命令表 + 按键说明
 *   PAGE 4 MPU6050 运动 : 在线状态, 加速度/陀螺仪 raw, 步数/步频/走跑状态
 *
 * 公共: 标题栏 "STM32 MONITOR" + "PAGE x/4", 底部 "TPAD: NEXT PAGE"
 *       (第 4 页为 "TPAD: BACK TO PAGE 1")
 * 翻页: 只用 TPAD1 电容键 (PA1), 按一次切一页, 不定时翻页, 不用 XPT2046。
 * 刷新: 切页整屏重画, 平时每 100ms 只重绘动态数值区, 避免闪烁。
 * ===================================================================== */

/* ---- 页号 (0..3), 显示时 +1 -> PAGE 1/4 .. 4/4 ---- */
#define LCD_UI_PAGE_TIME     (0U)   /* 1/4 时间 + 环境 */
#define LCD_UI_PAGE_STATUS   (1U)   /* 2/4 系统状态 + 板卡信息 */
#define LCD_UI_PAGE_GUIDE    (2U)   /* 3/4 操作指南 */
#define LCD_UI_PAGE_MOTION   (3U)   /* 4/4 MPU6050 运动/计步 */
#define LCD_UI_PAGE_CNT      (4U)
/* 兼容旧名 */
#define LCD_UI_PAGE_P1       LCD_UI_PAGE_TIME
#define LCD_UI_PAGE_P2       LCD_UI_PAGE_STATUS
#define LCD_UI_PAGE_BAND     LCD_UI_PAGE_TIME
#define LCD_UI_PAGE_ABOUT    LCD_UI_PAGE_GUIDE
#define LCD_UI_PAGE_CENTER   LCD_UI_PAGE_TIME
#define LCD_UI_HIT_NONE      (0xFFU)

/* 扫描方向: 4 = MADCTL 0xC8 (MY=1,MX=1,BGR=1), 竖屏 240x320。
   这块板的液晶是倒着装的: 0x88 在实机上表现为左右镜像(反字),
   0xC8 才得到正常文字。BGR 位保持 1, 颜色不变。 */
#define LCD_UI_SCAN_MODE  (4U)   /* MADCTL = 0xC8 */

/* ---- 数据源结构: 各任务写入, UI 读取显示 ---- */
typedef struct
{
    /* 时间与日期 (北京时间) */
    uint16_t year;
    uint8_t  month, day, week, hour, min, sec;

    /* DHT11 */
    int      temp;        /* 整数部分 */
    int      humi;
    uint8_t  dht_state;   /* 0=WAIT 1=OK 2=ERR */

    /* 设备状态 */
    uint8_t  led_on;      /* 七色灯开关 */
    uint8_t  led_color;   /* 当前颜色索引 0..6 */
    uint8_t  beep_sos;    /* 0=IDLE 1=SOS PLAYING */

    /* 最近事件 */
    uint8_t  last_cmd;    /* 最近串口命令字符, 0=无 */
    uint8_t  last_key;    /* 最近按键动作码, 见 app_config.h 的 KEYACT_xxx */

    /* MPU6050 计步 / 运动状态 (Motion 页显示) */
    uint32_t steps;
    uint16_t cadence;      /* 步频 SPM */
    uint8_t  activity;     /* 0=IDLE 1=WALKING 2=RUNNING */
    uint8_t  mpu_online;   /* 1=WHO_AM_I 自检通过 */
    int16_t  ax, ay, az;   /* 加速度原始值 */
    int16_t  gx, gy, gz;   /* 陀螺仪原始值 */
} LCD_UI_State_t;

/* ---- 生命周期 / 页面 ---- */
void    LCD_UI_Init(void);
void    LCD_UI_ShowPage(uint8_t page);     /* 整屏重画 */
void    LCD_UI_NextPage(void);
void    LCD_UI_TogglePage(void);           /* 兼容旧名 */
void    LCD_UI_Refresh(void);              /* 局部刷新动态区 */
uint8_t LCD_UI_GetPage(void);

/* ---- 统一状态写入口 (任务上下文调用) ---- */
void LCD_UI_SetState(const LCD_UI_State_t *s);
void LCD_UI_SetTime(uint16_t y, uint8_t mo, uint8_t d, uint8_t w,
                    uint8_t h, uint8_t mi, uint8_t se);
void LCD_UI_SetTH(int temp, int humi);
void LCD_UI_SetDhtState(uint8_t st);
void LCD_UI_SetDev(uint8_t led_on, uint8_t led_color, uint8_t beep_sos);
void LCD_UI_SetEvent(uint8_t last_cmd, uint8_t last_key);

/* ---- 兼容旧接口 (保留声明, 内部映射到新状态) ---- */
void     LCD_UI_SetDhtOK(uint8_t ok);
void     LCD_UI_SetMpuOK(uint8_t ok);   /* 保留接口 (新状态页不显示 MPU) */
void     LCD_UI_SetSteps(uint32_t steps);
uint32_t LCD_UI_GetSteps(void);
void     LCD_UI_SetPedometer(uint32_t steps, uint16_t cadence,
                             uint8_t activity, uint8_t online);
void     LCD_UI_SetMotion(int16_t ax, int16_t ay, int16_t az,
                          int16_t gx, int16_t gy, int16_t gz);
uint8_t  LCD_UI_HitTest(uint16_t x, uint16_t y);   /* 保留但不用于翻页 */

/* ---- 背光 (K1 长按切换) ---- */
void LCD_UI_ToggleBacklight(void);
uint8_t LCD_UI_IsBacklightOn(void);

/* ---- 翻页入口: TPAD 有效按下时由 lcd_task 调用 ---- */
void LCD_UI_RequestSwitch(void);

#endif /* __LCD_UI_H */
