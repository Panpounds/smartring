/* =====================================================================
 * main.c - standard RTOS entry form for the iSO-STM32 teaching project
 *
 *   BSP_Init() -> xTaskCreate(AppTaskCreate) -> vTaskStartScheduler()
 *
 * AppTaskCreate() is the MAIN TASK: it creates the 5 subtasks
 * (LED, BEEP, EXT-interrupt, K-key, DHT11) inside a critical section,
 * then deletes itself. FreeRTOS then manages all 5 experiment modules.
 * ===================================================================== */
#include "main.h"
#include "bsp.h"
#include "app_tasks.h"
#include "app_config.h"
#include "lcd_ui.h"
#include "bsp_ili9341_lcd.h"
#include "FreeRTOS.h"
#include "task.h"

/* Needed by the CMSIS startup file and by DWT_DelayUs() */
uint32_t SystemCoreClock = 72000000UL;

/* startup_stm32f10x_hd.s calls SystemInit(); clock is set in BSP_Init() */
__weak void SystemInit(void)
{
}

/* LCD 自检: 打印 16 位 ID (不引 stdio, 直接用轮询串口) */
static void USART1_PutsHex16(uint16_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    char s[9];
    s[0] = '0'; s[1] = 'x';
    s[2] = hex[(v >> 12) & 0x0F]; s[3] = hex[(v >> 8) & 0x0F];
    s[4] = hex[(v >> 4) & 0x0F]; s[5] = hex[v & 0x0F];
    s[6] = '\r'; s[7] = '\n'; s[8] = '\0';
    USART1_Puts(s);
}

int main(void)
{
    BaseType_t xReturn = pdPASS;

    BSP_Init();

    /* ---- LCD 开机初始化: 必须在调度器启动之前完成 ----
       之前只在最低优先级的 vTaskLcd 里初始化, 一旦任务创建/调度出意外,
       屏幕就完全没反应。现在上电即完成 FSMC + 背光 + 首屏,
       后续的数值刷新与按键/触摸切页仍由 RTOS 的 vTaskLcd 任务管理。 */
    LCD_UI_Init();
    USART1_Puts("LCD ID = ");
    USART1_PutsHex16(ILI9341_ReadID());      /* 期望 0x9341 */
    LCD_UI_ShowPage(LCD_UI_PAGE_TIME);       /* 立即显示 1/3 时间+环境界面 */

    USART1_Puts("\r\n==== FreeRTOS STM32 MONITOR (iSO-STM32) ====\r\n");
    USART1_Puts("LCD 4 pages: 1/4 Time+Env, 2/4 Status, 3/4 Guide, 4/4 MPU6050\r\n");
    USART1_Puts("Page switch: K2 short / TPAD1 (PA1) / touch LCD anywhere\r\n");
    USART1_Puts("MPU6050 soft I2C: SCL=PB6 SDA=PB7, pedometer+SPM+walk/run\r\n");
    USART1_Puts("UART 115200 8N1: 1 LED ON  2 LED OFF  3 SOS ON  4 SOS OFF  0 ALL OFF\r\n");
    USART1_Puts("K1 short: SOS ON/OFF; K1 long 1s: backlight; K2: 7-color LED\r\n");
    USART1_Puts("7-color: R-Y-G-C-B-P-W, 500ms each, OFF at power-up\r\n");

    xReturn = xTaskCreate((TaskFunction_t)AppTaskCreate,
                          "AppTaskCreate",
                          STK_TASK_CREATE,
                          NULL,
                          PRIO_TASK_CREATE,
                          &g_hTaskCreate);

    if (pdPASS == xReturn) {
        vTaskStartScheduler();      /* never returns normally */
    }

    for (;;);                       /* not enough heap -> scheduler failed */
}
