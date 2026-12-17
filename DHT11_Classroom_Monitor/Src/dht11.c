#include "dht11.h"
#include "delay.h"

/* DHT11 时序超时上限（us），比理论值略大以提高兼容性 */
#define DHT11_WAIT_TIMEOUT_US      120U
/* 手册表7：数据位低电平 50~58us；高电平 0=23~27us，1=68~74us。
 * 阈值取 45us，处在 27us 与 68us 中间，兼顾误差。 */
#define DHT11_BIT_THRESHOLD_US     45U

/* 把 DATA 配置为推挽输出，主机发起起始信号 */
static void DHT11_GPIO_Output(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = DHT11_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &gpio);
}

/* 把 DATA 配回输入，由 DHT11 驱动总线（依赖外部 4.7k 上拉） */
static void DHT11_GPIO_Input(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = DHT11_PIN;
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &gpio);
}

/*
 * 等待引脚电平从 level 变成相反电平。
 * 返回 1：在超时前翻转成功；返回 0：超时。
 */
static uint8_t DHT11_WaitLevel(GPIO_PinState level, uint32_t timeout_us)
{
    uint32_t t = 0U;

    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == level)
    {
        Delay_us(1U);
        if (++t > timeout_us)
        {
            return 0U;
        }
    }
    return 1U;
}

/* 读取 1 个字节，MSB 先发；成功返回 0，失败返回 1 */
static uint8_t DHT11_ReadByte(uint8_t *byte)
{
    uint8_t i;
    uint8_t value = 0U;
    uint32_t high_us;

    for (i = 0U; i < 8U; i++)
    {
        /* 每位以约 50us 低电平开始：先等上一位高电平结束 */
        if (!DHT11_WaitLevel(GPIO_PIN_SET, DHT11_WAIT_TIMEOUT_US))
        {
            return 1U;
        }
        /* 再等低电平结束，进入数据高电平 */
        if (!DHT11_WaitLevel(GPIO_PIN_RESET, DHT11_WAIT_TIMEOUT_US))
        {
            return 1U;
        }

        /* 测量高电平持续时间 */
        high_us = 0U;
        while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            Delay_us(1U);
            high_us++;
            if (high_us > DHT11_WAIT_TIMEOUT_US)
            {
                return 1U;
            }
        }

        value <<= 1;
        if (high_us >= DHT11_BIT_THRESHOLD_US)
        {
            value |= 1U;
        }
    }

    *byte = value;
    return 0U;
}

void DHT11_Init(void)
{
    DHT11_GPIO_CLK_ENABLE();
    DHT11_GPIO_Input();          /* 空闲时总线由外部上拉保持高电平 */
}

DHT11_Status_t DHT11_Read(DHT11_Data_t *data)
{
    uint8_t buf[5] = {0};
    uint8_t i;

    if (data == (DHT11_Data_t *)0)
    {
        return DHT11_ERR_TIMEOUT;
    }

    /* 1. 主机起始信号：按手册 Tbe=18~30ms 拉低 20ms，
     *    然后切换为输入（高阻，由 4.7k 上拉释放总线），释放时间 Tgo=10~35us */
    DHT11_GPIO_Output();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    Delay_ms(20U);
    DHT11_GPIO_Input();
    Delay_us(20U);

    /* 2. 等待 DHT11 响应：83us 低 + 87us 高 */
    if (!DHT11_WaitLevel(GPIO_PIN_SET, DHT11_WAIT_TIMEOUT_US))    /* 等低电平到来 */
    {
        return DHT11_ERR_TIMEOUT;
    }
    if (!DHT11_WaitLevel(GPIO_PIN_RESET, DHT11_WAIT_TIMEOUT_US))  /* 等低电平结束 */
    {
        return DHT11_ERR_TIMEOUT;
    }

    /* 3. 连续读取 5 字节，MSB 先发：湿度整数/小数、温度整数/符号小数、校验和 */
    for (i = 0U; i < 5U; i++)
    {
        if (DHT11_ReadByte(&buf[i]) != 0U)
        {
            return DHT11_ERR_TIMEOUT;
        }
    }

    /* 4. 校验：校验字节 = 湿度整数 + 湿度小数 + 温度整数 + 温度低字节 */
    if (((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3])) != buf[4])
    {
        return DHT11_ERR_CHECKSUM;
    }

    data->humidity_int = buf[0];
    data->humidity_dec = buf[1];

    /* 手册 5.2：温度低字节 buf[3] 的 bit7 是符号位，1 表示负温度；
     * 低 7 位才是小数部分。例：0x18,0x8C => -24.12℃ */
    if (buf[3] & 0x80U)
    {
        data->temp_int = (int8_t)(-(int16_t)buf[2]);
    }
    else
    {
        data->temp_int = (int8_t)buf[2];
    }
    data->temp_dec = (uint8_t)(buf[3] & 0x7FU);

    return DHT11_OK;
}
