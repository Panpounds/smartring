/**
 * bsp_dht11.c —— 【DHT11 温湿度传感器驱动模块】
 * ---------------------------------------------------------------------------
 * 严格按奥松 DHT11 说明书 5.3 节时序实现：
 *   起始信号：主机拉低 18~30ms（取 20ms），再释放 20~40us（取 30us）
 *   响应信号：传感器拉低 83us + 拉高 87us
 *   数据位  ：每位先 50us 低电平，随后 26us(0) / 70us(1) 高电平
 *   结束    ：40bit（高位先传）后传感器拉低 50us 释放总线
 *   间隔    ：两次通信间隔 >= 2s（主程序保证）
 *
 * 总线方向：PE6 配置为开漏输出（OD）。输出 0 = 主机拉低；
 *   释放总线时输出 1（开漏靠外部 4.7k 上拉为高），再读输入寄存器电平。
 */
#include "bsp_dht11.h"
#include "bsp_delay.h"

/*---------------- 底层引脚操作（开漏单总线） ----------------*/
#define DHT11_PORT        GPIOE
#define DHT11_PIN         GPIO_Pin_6
#define DHT11_RCC         RCC_APB2Periph_GPIOE

/* 主机拉低总线 */
#define DHT11_LOW()       GPIO_ResetBits(DHT11_PORT, DHT11_PIN)
/* 释放总线（开漏输出高电平 = 高阻，靠上拉电阻拉高） */
#define DHT11_RELEASE()   GPIO_SetBits(DHT11_PORT, DHT11_PIN)
/* 读取总线电平 */
#define DHT11_READ()      GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN)

/* 等待总线变为指定电平，返回 1=成功，0=超时 */
static uint8_t DHT11_WaitLevel(uint8_t level, uint32_t timeout_us)
{
    while (DHT11_READ() != level)
    {
        if (timeout_us-- == 0u)
        {
            return 0u;
        }
        Delay_us(1u);
    }
    return 1u;
}

void DHT11_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(DHT11_RCC, ENABLE);

    gpio.GPIO_Pin   = DHT11_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;   /* 开漏：既能拉低，也能释放后读 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &gpio);

    DHT11_RELEASE();                       /* 空闲时释放总线为高 */
}

/**
 * 读取一次温湿度
 * 返回：DHT11_OK / DHT11_ERR_NOACK / DHT11_ERR_CHECKSUM
 */
uint8_t DHT11_Read(DHT11_Data_TypeDef *data)
{
    uint8_t bytes[5] = {0u};
    uint8_t i, bit, sum;
    uint32_t timeout;

    if (data == (DHT11_Data_TypeDef *)0)
    {
        return DHT11_ERR_NOACK;
    }

    /* 1) 主机发送起始信号：拉低 20ms */
    DHT11_LOW();
    Delay_ms(20u);

    /* 2) 释放总线，等待 30us 后传感器应答 */
    DHT11_RELEASE();
    Delay_us(30u);

    /* 3) 等待传感器响应：先低 83us，再高 87us（各留足超时余量） */
    timeout = 200u;
    if (DHT11_WaitLevel(0u, timeout) == 0u)
    {
        return DHT11_ERR_NOACK;   /* 等不到低电平应答 */
    }
    timeout = 200u;
    if (DHT11_WaitLevel(1u, timeout) == 0u)
    {
        return DHT11_ERR_NOACK;   /* 等不到拉高应答 */
    }

    /* 4) 读取 40bit 数据：高位先传，5 字节 */
    for (i = 0u; i < 5u; i++)
    {
        uint8_t value = 0u;
        for (bit = 0u; bit < 8u; bit++)
        {
            /* 每个数据位以 50us 低电平开始，等待其结束（变高） */
            timeout = 150u;
            if (DHT11_WaitLevel(1u, timeout) == 0u)
            {
                return DHT11_ERR_NOACK;
            }

            /* 高电平保持 26us=0 / 70us=1：延时 40us 后采样判断 */
            Delay_us(40u);
            value <<= 1;
            if (DHT11_READ() != 0u)
            {
                value |= 0x01u;
            }

            /* 若高电平还没结束（数据 1 的情况），等到它变低再进入下一位 */
            timeout = 100u;
            (void)DHT11_WaitLevel(0u, timeout);
        }
        bytes[i] = value;
    }

    /* 5) 校验和：前 4 字节之和等于第 5 字节 */
    sum = (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]);
    if (sum != bytes[4])
    {
        return DHT11_ERR_CHECKSUM;
    }

    /* 6) 解析数据（温度低字节 bit7 为符号位，低 7 位为小数） */
    data->humidity_int  = bytes[0];
    data->humidity_dec  = bytes[1];
    data->temp_int      = bytes[2];
    data->temp_dec      = (uint8_t)(bytes[3] & 0x7Fu);
    data->temp_negative = (bytes[3] & 0x80u) ? 1u : 0u;

    data->humidity = (float)bytes[0] + (float)bytes[1] / 10.0f;
    data->temperature = (float)bytes[2] + (float)data->temp_dec / 10.0f;
    if (data->temp_negative)
    {
        data->temperature = -data->temperature;
    }

    return DHT11_OK;
}
