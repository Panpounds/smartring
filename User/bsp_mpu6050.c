/* =====================================================================
 * bsp_mpu6050.c - MPU6050 驱动 (PB6/PB7 软件模拟 I2C)
 *
 * 实现标准 I2C 位时序: 起始/停止/应答/收发字节, 再封装成寄存器读写。
 * 不使用硬件 I2C 外设, 也不使用中断; 只在 vTaskMpu6050 任务上下文调用。
 * 上电配置: 唤醒、125Hz 采样、DLPF、陀螺 ±2000dps、加速度 ±2g。
 * ===================================================================== */
#include "bsp_mpu6050.h"

#define SCL_H()     GPIO_SetBits  (MPU6050_I2C_PORT, MPU6050_I2C_SCL_PIN)
#define SCL_L()     GPIO_ResetBits(MPU6050_I2C_PORT, MPU6050_I2C_SCL_PIN)
#define SDA_H()     GPIO_SetBits  (MPU6050_I2C_PORT, MPU6050_I2C_SDA_PIN)
#define SDA_L()     GPIO_ResetBits(MPU6050_I2C_PORT, MPU6050_I2C_SDA_PIN)
#define SDA_READ()  GPIO_ReadInputDataBit(MPU6050_I2C_PORT, MPU6050_I2C_SDA_PIN)

/* 约 1us @72MHz 的短延时, 仅用于 I2C 位时序;
   任务级延时一律走 FreeRTOS 的 vTaskDelay。 */
static void MPU6050_DelayUS(volatile uint32_t n)
{
    while (n--) {
        volatile uint8_t uc = 12U;
        while (uc--) { }
    }
}

/* SDA 需要在输出(推挽)与输入(上拉)之间切换: 输出发数据, 输入读 ACK/数据。
   只重配 PB7 一个引脚, 不影响同端口其它引脚。 */
static void MPU6050_SDA_Out(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin   = MPU6050_I2C_SDA_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(MPU6050_I2C_PORT, &gpio);
}

static void MPU6050_SDA_In(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin   = MPU6050_I2C_SDA_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(MPU6050_I2C_PORT, &gpio);
}

static void MPU6050_Start(void)
{
    MPU6050_SDA_Out();
    SDA_H();
    SCL_H();
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    SDA_L();                                  /* SCL 高时 SDA 下降沿 = START */
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    SCL_L();
}

static void MPU6050_Stop(void)
{
    MPU6050_SDA_Out();
    SCL_L();
    MPU6050_DelayUS(1);
    SDA_L();
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    SCL_H();
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    SDA_H();                                  /* SCL 高时 SDA 上升沿 = STOP */
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
}

/* 返回 0 = 收到 ACK, 1 = 无应答(NACK) */
static uint8_t MPU6050_WaitAck(void)
{
    uint8_t nack;

    MPU6050_SDA_In();
    SCL_H();
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    nack = SDA_READ() ? 1U : 0U;
    SCL_L();
    MPU6050_DelayUS(1);
    MPU6050_SDA_Out();
    return nack;
}

static void MPU6050_SendByte(uint8_t dat)
{
    uint8_t i;

    MPU6050_SDA_Out();
    SCL_L();
    for (i = 0; i < 8U; i++) {
        if (dat & 0x80U) SDA_H();
        else             SDA_L();
        dat <<= 1;
        MPU6050_DelayUS(1);
        SCL_H();
        MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
        SCL_L();
        MPU6050_DelayUS(1);
    }
}

/* send_ack = 1 表示继续读(发 ACK), 0 表示最后一字节(发 NACK) */
static uint8_t MPU6050_ReadByte(uint8_t send_ack)
{
    uint8_t i, dat = 0U;

    MPU6050_SDA_In();
    for (i = 0; i < 8U; i++) {
        SCL_L();
        MPU6050_DelayUS(1);
        SCL_H();
        MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
        dat = (uint8_t)((dat << 1) | (SDA_READ() ? 1U : 0U));
    }
    SCL_L();
    MPU6050_DelayUS(1);

    MPU6050_SDA_Out();
    if (send_ack) SDA_L();
    else          SDA_H();
    MPU6050_DelayUS(1);
    SCL_H();
    MPU6050_DelayUS(MPU6050_I2C_DELAY_US);
    SCL_L();
    MPU6050_DelayUS(1);
    return dat;
}

static uint8_t MPU6050_WriteReg(uint8_t reg, uint8_t val)
{
    MPU6050_Start();
    MPU6050_SendByte(MPU6050_ADDR_WRITE);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }
    MPU6050_SendByte(reg);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }
    MPU6050_SendByte(val);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }
    MPU6050_Stop();
    MPU6050_DelayUS(100);
    return 1U;
}

static uint8_t MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t n)
{
    uint8_t i;

    MPU6050_Start();
    MPU6050_SendByte(MPU6050_ADDR_WRITE);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }
    MPU6050_SendByte(reg);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }

    MPU6050_Start();                          /* 重复起始 */
    MPU6050_SendByte(MPU6050_ADDR_READ);
    if (MPU6050_WaitAck()) { MPU6050_Stop(); return 0U; }
    for (i = 0; i < n; i++) {
        buf[i] = MPU6050_ReadByte((uint8_t)(i + 1U < n));
    }
    MPU6050_Stop();
    return 1U;
}

void MPU6050_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(MPU6050_I2C_GPIO_CLK, ENABLE);

    gpio.GPIO_Pin   = MPU6050_I2C_SCL_PIN | MPU6050_I2C_SDA_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(MPU6050_I2C_PORT, &gpio);
    SCL_H();
    SDA_H();
    MPU6050_DelayUS(100);

    MPU6050_WriteReg(0x6BU, 0x00U);  /* PWR_MGMT_1: 唤醒, 内部 8M 时钟 */
    MPU6050_WriteReg(0x19U, 0x07U);  /* SMPLRT_DIV: 1k/(1+7) = 125Hz */
    MPU6050_WriteReg(0x1AU, 0x06U);  /* CONFIG: DLPF */
    MPU6050_WriteReg(0x1BU, 0x18U);  /* GYRO_CONFIG: ±2000 dps */
    MPU6050_WriteReg(0x1CU, 0x00U);  /* ACCEL_CONFIG: ±2g, 16384 LSB/g */
}

uint8_t MPU6050_WhoAmI(void)
{
    uint8_t v = 0U;
    if (!MPU6050_ReadRegs(MPU6050_REG_WHO_AM_I, &v, 1U)) return 0U;
    return v;
}

uint8_t MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az)
{
    uint8_t b[6];

    if (!MPU6050_ReadRegs(MPU6050_REG_ACCEL_XH, b, 6U)) return 0U;
    *ax = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
    *ay = (int16_t)(((uint16_t)b[2] << 8) | b[3]);
    *az = (int16_t)(((uint16_t)b[4] << 8) | b[5]);
    return 1U;
}

/* 一次连读 0x3B..0x48 共 14 字节, 供 Motion 页显示 ACCELEROMETER/GYROSCOPE (raw)。
   比分别读两组寄存器省一次 I2C 起始/寻址, 50ms 采样下开销更小。 */
uint8_t MPU6050_ReadRaw(MPU6050_Raw_t *r)
{
    uint8_t b[14];

    if (!MPU6050_ReadRegs(MPU6050_REG_ACCEL_XH, b, 14U)) return 0U;
    r->ax   = (int16_t)(((uint16_t)b[0]  << 8) | b[1]);
    r->ay   = (int16_t)(((uint16_t)b[2]  << 8) | b[3]);
    r->az   = (int16_t)(((uint16_t)b[4]  << 8) | b[5]);
    r->temp = (int16_t)(((uint16_t)b[6]  << 8) | b[7]);
    r->gx   = (int16_t)(((uint16_t)b[8]  << 8) | b[9]);
    r->gy   = (int16_t)(((uint16_t)b[10] << 8) | b[11]);
    r->gz   = (int16_t)(((uint16_t)b[12] << 8) | b[13]);
    return 1U;
}
