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
#include "FreeRTOS.h"
#include "task.h"

/* Needed by the CMSIS startup file and by DWT_DelayUs() */
uint32_t SystemCoreClock = 72000000UL;

/* startup_stm32f10x_hd.s calls SystemInit(); clock is set in BSP_Init() */
__weak void SystemInit(void)
{
}

int main(void)
{
    BaseType_t xReturn = pdPASS;

    BSP_Init();

    USART1_Puts("\r\n==== FreeRTOS 5-Task Demo (iSO-STM32) ====\r\n");
    USART1_Puts("Main task AppTaskCreate -> 5 subtasks: LED BEEP EXTI KEY DHT11\r\n");
    USART1_Puts("K1 toggles LED, K2 beeps, L/l/B/T over UART\r\n");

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
