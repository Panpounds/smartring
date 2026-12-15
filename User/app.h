/**
 * app.h —— 【应用调度层】对外接口（由 main.c 实现）
 * ---------------------------------------------------------------------------
 * 为什么要这一层：按键模块(key.c)只负责"检测到按键"并上报，
 * 不该直接去改 RGB 循环开关、也不该直接翻转蜂鸣器（那会跨模块耦合）。
 * 具体做什么由 main.c 里的 App_Key1Handler / App_Key2Handler 决定。
 *
 * 引用关系：key.c -> app.h -> (无其它依赖)
 *          main.c -> app.h + 各 bsp_*.h
 */
#ifndef __APP_H
#define __APP_H

void App_Key1Handler(void);   /* K1(PA0) 按下：切换七色灯精准 500ms 循环 */
void App_Key2Handler(void);   /* K2(PC13) 按下：切换蜂鸣器精准 500ms 响/停 */

#endif /* __APP_H */
