#ifndef GUICONF_H
#define GUICONF_H

/* =====================================================================
 * GUIConf.h - STemWin (emWin V5.26) configuration, iSO-STM32 / FreeRTOS
 * 与 emWin 预编译库 GUI_CM3_L.lib 配套 (库编译时 GUI_OS = 1)。
 * ===================================================================== */

#define GUI_NUM_LAYERS        1    /* 单层显示 */
#define GUI_OS                1    /* 多任务支持, 需 GUI_X_* OS 接口 */
#define GUI_SUPPORT_TOUCH     0    /* 无触摸屏 */
#define GUI_DEFAULT_FONT      &GUI_Font8x16
#define GUI_SUPPORT_MOUSE     0
#define GUI_WINSUPPORT        1    /* 窗口管理器 (Windows 风格界面) */
#define GUI_SUPPORT_MEMDEV    0    /* 关闭内存设备, 省 RAM */
#define GUI_SUPPORT_DEVICES   0

#endif /* GUICONF_H */
