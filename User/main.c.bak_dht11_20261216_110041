/**
 * main.c —— 【应用调度层】只负责"初始化 + 取命令 + 精准节拍调度"
 * ===========================================================================
 * 为什么重写：原来这个文件是 "usart_cmd_all_in_one.c" 单文件模板，
 * 自带寄存器定义、SysTick_Handler、USART1_IRQHandler 和 main，
 * 与工程里 bsp_tick.c / bsp_usart.c 的中断服务函数重复定义，
 * 也把 GPIO/USART 底层又实现了一遍，和现有 bsp_* 板块完全重复。
 * 现在改成薄调度层：底层全部交给对应模块，本文件一行寄存器都不碰。
 *
 * 【蜂鸣器与七色灯改用 SysTick 精准控制】
 *   - 时基由 bsp_tick.c 的 SysTick 1ms 中断提供，Tick_Get() 取毫秒数；
 *   - 主循环非阻塞判断 (Tick_Get() - last >= APP_PERIOD_MS)，
 *     并用 last += APP_PERIOD_MS 推进时间戳 —— 零累积漂移的精准 500ms；
 *   - 彻底不用 delay / 空循环 / 软件消抖凑时间。
 *
 * 【串口命令（115200-8-N-1，敲单个数字，无需回车）】
 *   '0' 全部关掉        '1' 红灯亮      '2' 绿灯亮     '3' 蓝灯亮
 *   '4' 黄灯亮          '5' 蜂鸣器响    '6' 蜂鸣器停
 *   '7' 七色灯精准 500ms 循环   '8' 蜂鸣器精准 500ms 响/停交替
 *   K1(PA0)  = 开/关七色循环（同 '7'）   K2(PC13) = 开/关蜂鸣器交替（同 '8'）
 *
 * 【模块分工与引用关系】
 *   bsp_tick.c/.h   SysTick 1ms 时基        -> stm32f10x.h
 *   bsp_rgb.c/.h    七色灯 GPIO/颜色表      -> stm32f10x.h
 *   bsp_beep.c/.h   蜂鸣器 PA8 电平         -> stm32f10x.h
 *   bsp_usart.c/.h  USART1 收命令(中断)     -> stm32f10x.h
 *   key.c/key.h     EXTI 按键(只上报)       -> app.h, bsp_tick.h, stm32f10x.h
 *   bsp_led.c/.h    第二路普通 LED          -> stm32f10x.h
 *   app.h           按键事件接口(main 实现) -> 无依赖
 *   main.c          本文件：调度            -> 上面全部头文件
 * 参与编译的库文件：startup_stm32f10x_hd.s、core_cm3.c、system_stm32f10x.c、
 *                   misc.c、stm32f10x_gpio.c、stm32f10x_rcc.c、stm32f10x_exti.c
 * 注意：stm32f10x_it.c 未挂进工程，中断函数才不会重复定义；
 *       若以后挂进去，要删掉里面空的 SysTick_Handler / USART1_IRQHandler。
 * ===========================================================================
 */
#include "stm32f10x.h"
#include "bsp_tick.h"
#include "bsp_rgb.h"
#include "bsp_beep.h"
#include "bsp_usart.h"
#include "bsp_led.h"
#include "key.h"
#include "app.h"

#define APP_PERIOD_MS   500u     /* 精准 500ms：七色循环与蜂鸣器交替共用节拍 */

/* 应用层状态（只在 main.c 内可见，别的模块不许直接改） */
static uint8_t  s_rgb_loop   = 0u;   /* 1=七色灯按节拍循环 */
static uint8_t  s_beep_pulse = 0u;   /* 1=蜂鸣器按节拍响/停交替 */
static uint32_t s_rgb_tick   = 0u;   /* 上次换色的 SysTick 时刻 */
static uint32_t s_beep_tick  = 0u;   /* 上次翻转的 SysTick 时刻 */

/* ---------------------------- 内部函数 ------------------------------------ */

static void App_RgbLoopStart(void)
{
    s_rgb_loop = 1u;
    s_rgb_tick = Tick_Get();      /* 从这里开始计时，避免第一次就立刻换色 */
}

static void App_RgbLoopStop(void)
{
    s_rgb_loop = 0u;
    RGB_Set(0, 0, 0);            /* 三通道全灭 */
}

static void App_BeepPulseStart(void)
{
    s_beep_pulse = 1u;
    s_beep_tick  = Tick_Get();
    BEEP_Set(1);                 /* 立即响，节奏由 App_Process 按 SysTick 维持 */
}

static void App_BeepPulseStop(void)
{
    s_beep_pulse = 0u;
    BEEP_Set(0);
}

/* 执行一条串口命令：本层只做"决定做什么"，具体动作调各模块 API */
static void App_HandleCmd(char c)
{
    switch (c)
    {
    case '0':                                    /* 全部关掉 */
        App_RgbLoopStop();
        App_BeepPulseStop();
        break;
    case '1': App_RgbLoopStop(); RGB_Set(1, 0, 0); break;  /* 红 */
    case '2': App_RgbLoopStop(); RGB_Set(0, 1, 0); break;  /* 绿 */
    case '3': App_RgbLoopStop(); RGB_Set(0, 0, 1); break;  /* 蓝 */
    case '4': App_RgbLoopStop(); RGB_Set(1, 1, 0); break;  /* 黄 = 红+绿 */
    case '5': App_BeepPulseStop(); BEEP_Set(1);   break;  /* 蜂鸣器响 */
    case '6': App_BeepPulseStop(); BEEP_Set(0);   break;  /* 蜂鸣器灭 */
    case '7': App_RgbLoopStart();                 break;  /* 七色精准 500ms 循环 */
    case '8': App_BeepPulseStart();               break;  /* 蜂鸣器精准 500ms 交替 */
    default: break;                                       /* 其它字符忽略 */
    }
}

/* 主循环调度：取命令 + 用 SysTick 时基维持精准 500ms 节拍（非阻塞） */
static void App_Process(void)
{
    char     c;
    uint32_t now;

    c = USART1_GetCmd();
    if (c != 0)
    {
        App_HandleCmd(c);
    }

    now = Tick_Get();

    if (s_rgb_loop && ((uint32_t)(now - s_rgb_tick) >= APP_PERIOD_MS))
    {
        s_rgb_tick += APP_PERIOD_MS;   /* += 而非 =now，长期零漂移 */
        RGB_NextColor();               /* 换色动作交给 bsp_rgb 模块 */
    }

    if (s_beep_pulse && ((uint32_t)(now - s_beep_tick) >= APP_PERIOD_MS))
    {
        s_beep_tick += APP_PERIOD_MS;
        BEEP_Toggle();                 /* 响/停翻转交给 bsp_beep 模块 */
    }
}

/* ---------------------- app.h 接口：按键事件在这里决策 -------------------- */

void App_Key1Handler(void)
{
    if (s_rgb_loop) { App_RgbLoopStop(); } else { App_RgbLoopStart(); }
}

void App_Key2Handler(void)
{
    if (s_beep_pulse) { App_BeepPulseStop(); } else { App_BeepPulseStart(); }
}

/* ------------------------------ 程序入口 ---------------------------------- */

int main(void)
{
    Tick_Init();       /* 1) 先起 SysTick 时基，后面所有精准定时都靠它 */
    RGB_GPIO_Init();   /* 2) 七色灯 GPIO */
    BEEP_Init();       /* 3) 蜂鸣器 GPIO */
    LED2_Init();       /* 4) 第二路普通 LED */
    USART1_Init();     /* 5) 串口命令接收（含 USART1_IRQHandler） */
    KEY_Init();        /* 6) 按键外部中断（含 EXTI0/EXTI15_10_IRQHandler） */

    while (1)
    {
        App_Process(); /* 非阻塞：命令 + 精准 500ms 节拍，全部由 SysTick 驱动 */
    }
}
