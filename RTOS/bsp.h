#ifndef __BSP_H
#define __BSP_H

#include "app_config.h"
#include <stdint.h>

/* =====================================================================
 * bsp.h - board support package (register level, no HAL dependency)
 * Each bsp_*.c owns one peripheral; BSP_Init() calls every *_Init().
 * ===================================================================== */

/* system / delay: bsp_delay.c */
void BSP_Init(void);
void BSP_DelayMs(uint32_t ms);        /* vTaskDelay based on RTOS tick, NOT busy loop */
uint32_t BSP_GetTickMs(void);         /* xTaskGetTickCount() in ms */
void DWT_DelayUs(uint32_t us);        /* DWT cycle counter, us timing for 1-wire bus */

/* per-peripheral init (called by BSP_Init) */
void BSP_LED_Init(void);              /* bsp_led.c   */
void BSP_BEEP_Init(void);             /* bsp_beep.c  */
void BSP_Key_Init(void);              /* bsp_extic.c */
void BSP_USART1_Init(void);           /* bsp_usart.c */
void BSP_DHT11_Init(void);            /* bsp_dht11.c */

/* LED / buzzer */
void LED_On(void);
void LED_Off(void);
void LED_Toggle(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Toggle(void);

/* key scan (polling, used by key_task as a complement to EXTI) */
uint8_t BSP_KeyScan(void);            /* 0=none, EVT_KEY1, EVT_KEY2 */
uint8_t BSP_Key1Pressed(void);        /* 1 = K1 仍被按住 (长按检测用) */

/* serial */
void USART1_Putc(int ch);
void USART1_Puts(const char *s);

/* RTC (bsp_rtc.c) */
#include "bsp_rtc.h"

/* DHT11 1-wire read */
typedef struct {
    uint8_t humi_int;
    uint8_t humi_dec;
    uint8_t temp_int;
    uint8_t temp_dec;
} DHT11_Data_t;

int DHT11_Read(DHT11_Data_t *out);    /* 0=ok, -1=no response, -2=checksum error */

/* Interrupt service routines (in bsp_extic.c / bsp_usart.c) */
void EXTI0_IRQHandler(void);
void EXTI1_IRQHandler(void);
void USART1_IRQHandler(void);

#endif /* __BSP_H */
