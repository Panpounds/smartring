/**
 * bsp_dht11.h —— 【DHT11 温湿度传感器驱动模块】对外接口
 * ---------------------------------------------------------------------------
 * 硬件：野火“指南者”开发板 DHT11/DS18B20 接口
 *       DATA -> PE6（原理图第3页 U16 的 2 脚 DATA 经网络标号接 PE6）
 *       VDD  -> 3V3，GND -> GND
 *       注意：指南者该接口默认不焊 DHT11，需外接 DHT11 模块；
 *             DATA 线必须有 4.7kΩ 上拉（DHT11 成品模块一般已自带）。
 *
 * 通信：单总线（Simplified One-Wire），一次读 40bit：
 *       湿度整数 | 湿度小数 | 温度整数 | 温度符号/小数 | 校验和
 *       校验和 = 前 4 字节之和（取低 8 位）。
 *
 * 依赖：bsp_delay.h（us 级精确延时），stm32f10x.h（GPIO/RCC）
 */
#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f10x.h"

/* DHT11 解析后的数据结构 */
typedef struct
{
    uint8_t humidity_int;   /* 湿度整数部分，单位 %RH */
    uint8_t humidity_dec;   /* 湿度小数部分（DHT11 一般为 0） */
    uint8_t temp_int;       /* 温度整数部分，单位 ℃ */
    uint8_t temp_dec;       /* 温度小数部分（DHT11 一般为 0） */
    uint8_t temp_negative;  /* 1=负温度，0=正温度（温度低字节 bit7） */
    float   temperature;    /* 带符号温度值，℃ */
    float   humidity;       /* 湿度值，%RH */
} DHT11_Data_TypeDef;

/* 返回值：0=成功；1=传感器无响应；2=校验失败 */
#define DHT11_OK          0u
#define DHT11_ERR_NOACK   1u
#define DHT11_ERR_CHECKSUM 2u

void    DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data_TypeDef *data);

#endif /* __BSP_DHT11_H */
