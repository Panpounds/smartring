#ifndef __DHT11_H
#define __DHT11_H

#include "bsp.h"

/*
 * 接线（以蓝 pill / STM32F103C8T6 为例）：
 *   DHT11 VCC  -> 3.3V
 *   DHT11 GND  -> GND
 *   DHT11 DATA -> PA1
 *   DATA 与 3.3V 之间接一个 4.7k 上拉电阻（模块自带上拉可省略）
 *
 * 若换引脚，只需修改下面 3 个宏。
 */
#define DHT11_PORT              GPIOA
#define DHT11_PIN               GPIO_PIN_1
#define DHT11_GPIO_CLK_ENABLE() __HAL_RCC_GPIOA_CLK_ENABLE()

typedef struct
{
    uint8_t humidity_int;   /* 湿度整数部分，单位 %RH */
    uint8_t humidity_dec;   /* 湿度小数部分 */
    int8_t  temp_int;       /* 温度整数部分（带符号），单位 ℃ */
    uint8_t temp_dec;       /* 温度小数部分（0~99，已去掉符号位） */
} DHT11_Data_t;

typedef enum
{
    DHT11_OK          = 0,
    DHT11_ERR_TIMEOUT = 1,  /* 响应或位读取超时 */
    DHT11_ERR_CHECKSUM= 2   /* 校验和错误 */
} DHT11_Status_t;

void            DHT11_Init(void);
DHT11_Status_t  DHT11_Read(DHT11_Data_t *data);

#endif /* __DHT11_H */
