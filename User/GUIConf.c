/* =====================================================================
 * GUIConf.c - emWin memory pool / default font
 *
 * STM32F103VET6 有 64KB SRAM, 给 emWin 12KB 静态内存池。
 * 该数组位于 ZI-data(BSS), 不占用 FreeRTOS 的 heap_4 堆。
 * ===================================================================== */
#include "GUI.h"

#define GUI_NUMBYTES  0x3000U      /* 12 KB */

void GUI_X_Config(void)
{
    static U32 aMemory[GUI_NUMBYTES / 4];
    GUI_ALLOC_AssignMemory(aMemory, GUI_NUMBYTES);
    GUI_SetDefaultFont(GUI_FONT_8X16);
}
