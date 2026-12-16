#ifndef __CLASSROOM_MONITOR_H
#define __CLASSROOM_MONITOR_H

/*
 * classroom_monitor.h - 教室温湿度监测「合成模块」对外接口
 *
 * 本模块把 delay / dht11 / usart / main 四个模块的实现合并到一个 .c 文件，
 * 原 Inc/ 与 Src/ 下的文件完全不改动、不依赖。
 *
 * 工程编译选项与原来一致：
 *   定义宏 STM32F103xB、USE_HAL_DRIVER（可再加 SYSCLK_FREQ_72MHz）
 *   Include Path 需包含本目录和 STM32F1 HAL / CMSIS 头文件目录
 */
#include "stm32f1xx_hal.h"
#include <stdint.h>

/*
 * CM_STANDALONE = 1：模块自带 main() 与 HAL_UART_MspInit()，可单独建工程。
 *                    若这样做，请不要把原来 Src 目录下的 .c 文件加入同一个 target。
 * CM_STANDALONE = 0：模块只提供 CM_Init() / CM_MainLoop()，
 *                    由已有工程调用，不定义 main 和 MSP 初始化。
 */
#ifndef CM_STANDALONE
#define CM_STANDALONE 1
#endif

/* ---------- 可配置硬件参数 ---------- */
#define CM_DHT11_PORT              GPIOA
#define CM_DHT11_PIN               GPIO_PIN_1
#define CM_DHT11_GPIO_CLK_ENABLE() __HAL_RCC_GPIOA_CLK_ENABLE()

#define CM_USART_BAUDRATE          115200U
#define CM_REPORT_INTERVAL_MS      2000U

/* ---------- 数据类型 ---------- */
typedef struct
{
    uint8_t humidity_int;   /* 湿度整数部分，%RH */
    uint8_t humidity_dec;   /* 湿度小数部分 */
    int8_t  temp_int;       /* 温度整数部分（带符号），℃ */
    uint8_t temp_dec;       /* 温度小数部分 */
} CM_Data_t;

typedef enum
{
    CM_OK           = 0,
    CM_ERR_TIMEOUT  = 1,
    CM_ERR_CHECKSUM = 2
} CM_Status_t;

/* ---------- 对外接口 ---------- */
void        CM_Init(void);                          /* 时钟/串口/DHT11 初始化 */
void        CM_MainLoop(void);                      /* 周期采集上报，内含 while(1)，不返回 */
CM_Status_t CM_DHT11_Read(CM_Data_t *data);         /* 单次读取（也可单独调用） */
void        CM_Printf(const char *fmt, ...);        /* 串口格式化输出 */

#endif /* __CLASSROOM_MONITOR_H */
