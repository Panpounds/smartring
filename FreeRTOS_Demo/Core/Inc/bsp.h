#ifndef __BSP_H
#define __BSP_H

#include "app_config.h"
#include <stdint.h>

/* =====================================================================
 * bsp.h  -  board support package (register level, no HAL / FWLIB)
 * Each bsp_*.c owns one peripheral; BSP_Init() calls every *_Init().
 * ===================================================================== */

/* system / delay: bsp_delay.c */
void BSP_Init(void);
void BSP_DelayMs(uint32_t ms);        /* vTaskDelay based on RTOS tick, NOT busy loop */
uint32_t BSP_GetTickMs(void);         /* xTaskGetTickCount() in ms */
void DWT_DelayUs(uint32_t us);        /* DWT cycle counter, us timing for 1-wire bus */

/* per-peripheral init (called by BSP_Init) */
void BSP_LED_Init(void);              /* bsp_led.c   */
void BSP_RGB_Init(void);              /* bsp_rgb.c   - 七色灯 */
void BSP_BEEP_Init(void);             /* bsp_beep.c  */
void BSP_Key_Init(void);              /* bsp_extic.c */
void BSP_USART1_Init(void);           /* bsp_usart.c */
void BSP_DHT11_Init(void);            /* bsp_dht11.c */

/* 板载 LED / 蜂鸣器 */
void LED_On(void);
void LED_Off(void);
void LED_Toggle(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Toggle(void);

/* 七色灯：1=该通道点亮，0=熄灭（硬件低电平有效） */
void RGB_Set(uint8_t r, uint8_t g, uint8_t b);
void RGB_ShowColor(uint8_t index);   /* 0..RGB_COLOR_COUNT-1 */
void RGB_Off(void);
uint8_t RGB_GetColorCount(void);

/* serial */
void USART1_Putc(int ch);
void USART1_Puts(const char *s);

/* DHT11 1-wire read */
typedef struct {
    uint8_t humi_int;
    uint8_t humi_dec;
    uint8_t temp_int;
    uint8_t temp_dec;
} DHT11_Data_t;

int DHT11_Read(DHT11_Data_t *out);    /* 0=ok, -1=no response, -2=checksum error */

/* 框架侧的 ISR 实现（已改名，避免与单文件版 main.c 的 CMSIS 向量名冲突；
 * 实际生效的中断入口在 main.c 中） */
void BSP_EXTI0_IRQHandler(void);
void BSP_EXTI1_IRQHandler(void);
void BSP_USART1_IRQHandler(void);

#endif /* __BSP_H */
