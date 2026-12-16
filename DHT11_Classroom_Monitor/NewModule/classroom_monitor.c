/*
 * classroom_monitor.c - 教室温湿度监测「合成模块」
 *
 * 由原来的 delay.c / dht11.c / usart.c / main.c 合并而来，逻辑完全一致：
 *   - DWT 精确 us 延时（不占用 SysTick）
 *   - DHT11 单总线驱动（按奥松 DHT11 说明书时序）
 *   - USART1 115200 8N1 输出
 *   - 每 2s 上报一次教室温度/湿度
 *
 * 原文件保持不动；本文件是唯一需要加入 Keil 的新源文件。
 */
#include "classroom_monitor.h"
#include <stdio.h>
#include <stdarg.h>

/* ---------- 内部时序参数 ---------- */
#define CM_WAIT_TIMEOUT_US      120U
/* 数据位低 50~58us；高电平 0=23~27us，1=68~74us */
#define CM_BIT_THRESHOLD_US     45U

/* ---------- 模块内部状态 ---------- */
static UART_HandleTypeDef cm_huart;

/* ========== 1. 延时（原 delay.c） ========== */
static void CM_DelayInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}

static void CM_Delay_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000U);
    uint32_t start = DWT->CYCCNT;

    while ((DWT->CYCCNT - start) < ticks)
    {
    }
}

static void CM_Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        CM_Delay_us(1000U);
    }
}

/* ========== 2. DHT11 单总线（原 dht11.c） ========== */
static void CM_GPIO_Output(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = CM_DHT11_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(CM_DHT11_PORT, &gpio);
}

static void CM_GPIO_Input(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = CM_DHT11_PIN;
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_NOPULL;   /* 外部 4.7k 上拉 */
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(CM_DHT11_PORT, &gpio);
}

/* 等待引脚从 level 翻转为相反电平，超时返回 0 */
static uint8_t CM_WaitLevel(GPIO_PinState level, uint32_t timeout_us)
{
    uint32_t t = 0U;

    while (HAL_GPIO_ReadPin(CM_DHT11_PORT, CM_DHT11_PIN) == level)
    {
        CM_Delay_us(1U);
        if (++t > timeout_us)
        {
            return 0U;
        }
    }
    return 1U;
}

/* 读 1 字节，MSB 先发；成功返回 0 */
static uint8_t CM_ReadByte(uint8_t *byte)
{
    uint8_t i;
    uint8_t value = 0U;
    uint32_t high_us;

    for (i = 0U; i < 8U; i++)
    {
        if (!CM_WaitLevel(GPIO_PIN_SET, CM_WAIT_TIMEOUT_US))
        {
            return 1U;
        }
        if (!CM_WaitLevel(GPIO_PIN_RESET, CM_WAIT_TIMEOUT_US))
        {
            return 1U;
        }

        high_us = 0U;
        while (HAL_GPIO_ReadPin(CM_DHT11_PORT, CM_DHT11_PIN) == GPIO_PIN_SET)
        {
            CM_Delay_us(1U);
            high_us++;
            if (high_us > CM_WAIT_TIMEOUT_US)
            {
                return 1U;
            }
        }

        value <<= 1;
        if (high_us >= CM_BIT_THRESHOLD_US)
        {
            value |= 1U;
        }
    }

    *byte = value;
    return 0U;
}

static void CM_DHT11_Init(void)
{
    CM_DHT11_GPIO_CLK_ENABLE();
    CM_GPIO_Input();
}

CM_Status_t CM_DHT11_Read(CM_Data_t *data)
{
    uint8_t buf[5] = {0};
    uint8_t i;

    if (data == (CM_Data_t *)0)
    {
        return CM_ERR_TIMEOUT;
    }

    /* 起始信号：拉低 20ms，然后切输入释放总线 20us */
    CM_GPIO_Output();
    HAL_GPIO_WritePin(CM_DHT11_PORT, CM_DHT11_PIN, GPIO_PIN_RESET);
    CM_Delay_ms(20U);
    CM_GPIO_Input();
    CM_Delay_us(20U);

    /* 等待 83us 低 + 87us 高响应 */
    if (!CM_WaitLevel(GPIO_PIN_SET, CM_WAIT_TIMEOUT_US))
    {
        return CM_ERR_TIMEOUT;
    }
    if (!CM_WaitLevel(GPIO_PIN_RESET, CM_WAIT_TIMEOUT_US))
    {
        return CM_ERR_TIMEOUT;
    }

    /* 40bit = 5 字节 */
    for (i = 0U; i < 5U; i++)
    {
        if (CM_ReadByte(&buf[i]) != 0U)
        {
            return CM_ERR_TIMEOUT;
        }
    }

    /* 校验和 = 前四字节之和 */
    if (((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3])) != buf[4])
    {
        return CM_ERR_CHECKSUM;
    }

    data->humidity_int = buf[0];
    data->humidity_dec = buf[1];

    /* 温度低字节 bit7 为符号位，1 表示负温度 */
    if (buf[3] & 0x80U)
    {
        data->temp_int = (int8_t)(-(int16_t)buf[2]);
    }
    else
    {
        data->temp_int = (int8_t)buf[2];
    }
    data->temp_dec = (uint8_t)(buf[3] & 0x7FU);

    return CM_OK;
}

/* ========== 3. 串口（原 usart.c） ========== */
static void CM_USART1_Init(void)
{
    cm_huart.Instance          = USART1;
    cm_huart.Init.BaudRate     = CM_USART_BAUDRATE;
    cm_huart.Init.WordLength   = UART_WORDLENGTH_8B;
    cm_huart.Init.StopBits     = UART_STOPBITS_1;
    cm_huart.Init.Parity       = UART_PARITY_NONE;
    cm_huart.Init.Mode         = UART_MODE_TX_RX;
    cm_huart.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    cm_huart.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&cm_huart) != HAL_OK)
    {
        while (1) { }
    }
}

void CM_Printf(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (len > 0)
    {
        if (len > (int)sizeof(buf) - 1)
        {
            len = (int)sizeof(buf) - 1;
        }
        HAL_UART_Transmit(&cm_huart, (uint8_t *)buf, (uint16_t)len, HAL_MAX_DELAY);
    }
}

/* ========== 4. 时钟与主流程（原 main.c） ========== */
static void CM_Error_Handler(void)
{
    while (1)
    {
    }
}

static void CM_SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    osc.OscillatorType      = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState            = RCC_HSE_ON;
    osc.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
    osc.PLL.PLLState        = RCC_PLL_ON;
    osc.PLL.PLLSource       = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL          = RCC_PLL_MUL9;

    if (HAL_RCC_OscConfig(&osc) != HAL_OK)
    {
        CM_Error_Handler();
    }

    clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK)
    {
        CM_Error_Handler();
    }
}

void CM_Init(void)
{
    HAL_Init();
    CM_SystemClock_Config();   /* HSE 8MHz -> 72MHz */
    CM_DelayInit();
    CM_USART1_Init();
    CM_DHT11_Init();
}

void CM_MainLoop(void)
{
    CM_Data_t dht;

    CM_Printf("\r\n========================================\r\n");
    CM_Printf(" STM32F103 DHT11 - Classroom Monitor\r\n");
    CM_Printf(" UART1: %lu 8N1 | DHT11 SDA: PA1\r\n",
              (unsigned long)CM_USART_BAUDRATE);
    CM_Printf("========================================\r\n");

    /* 上电后至少等待 2s 完成传感器初始化 */
    CM_Delay_ms(2000U);

    while (1)
    {
        CM_Status_t st = CM_DHT11_Read(&dht);

        if (st == CM_OK)
        {
            CM_Printf("Classroom: TEMP = %d.%u C, HUMI = %u.%u %%RH\r\n",
                      dht.temp_int, dht.temp_dec,
                      dht.humidity_int, dht.humidity_dec);
        }
        else
        {
            CM_Printf("DHT11 read failed: %s\r\n",
                      (st == CM_ERR_CHECKSUM) ? "checksum error" : "timeout");
        }

        /* 手册规定通信最小间隔 2s */
        CM_Delay_ms(CM_REPORT_INTERVAL_MS);
    }
}

/* ========== 5. 独立工程入口（CM_STANDALONE=0 时不编译） ========== */
#if CM_STANDALONE

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        GPIO_InitTypeDef gpio = {0};

        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_USART1_CLK_ENABLE();

        gpio.Pin   = GPIO_PIN_9 | GPIO_PIN_10;
        gpio.Mode  = GPIO_MODE_AF_PP;
        gpio.Pull  = GPIO_NOPULL;
        gpio.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

int main(void)
{
    CM_Init();
    CM_MainLoop();
    return 0;
}

#endif /* CM_STANDALONE */
