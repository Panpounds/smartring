#ifndef __BSP_MPU6050_H
#define __BSP_MPU6050_H

/* =====================================================================
 * bsp_mpu6050.h - MPU6050 六轴 IMU (软件模拟 I2C)
 *
 * 按课堂要求: 板上硬件 I2C 引脚已被占用, 用 PB6/PB7 软件模拟 I2C。
 *   SCL = PB6, SDA = PB7, VCC = 3.3V, GND = GND (共 4 根线)
 * I2C 是同步通信: SCL 时钟线 + SDA 数据线, 与串口(异步)、
 * DHT11(单总线)、触摸屏(SPI) 并列为课程涉及的四种通信协议。
 * 若实际接线不同, 只改本文件顶部的引脚宏, 不动 .c 实现。
 * ===================================================================== */

#include "stm32f10x.h"
#include <stdint.h>

/* ---------- 软件 I2C 引脚 ---------- */
#define MPU6050_I2C_GPIO_CLK    RCC_APB2Periph_GPIOB
#define MPU6050_I2C_PORT        GPIOB
#define MPU6050_I2C_SCL_PIN     GPIO_Pin_6
#define MPU6050_I2C_SDA_PIN     GPIO_Pin_7
#define MPU6050_I2C_DELAY_US    (5U)   /* 半周期约 5us -> ~100kHz */

/* ---------- 器件地址 / 寄存器 ---------- */
#define MPU6050_ADDR_WRITE      0xD0U  /* 0x68 << 1 | 0 (AD0=0) */
#define MPU6050_ADDR_READ       0xD1U
#define MPU6050_REG_WHO_AM_I    0x75U
#define MPU6050_WHO_AM_I_VAL    0x68U
#define MPU6050_REG_ACCEL_XH    0x3BU
/* 从 0x3B 连读 14 字节: ACCEL_X/Y/Z(6) + TEMP(2) + GYRO_X/Y/Z(6) */

/* ---------- 计步算法参数 (课堂不要求复杂算法, 晃一下记一步即可) ---------- */
#define STEP_SAMPLE_MS          (20U)     /* 采样周期: 20ms, 不易漏掉短促晃动 */
#define STEP_BASE_1G            (16384UL) /* ±2g 量程: 16384 LSB/g, 静止基准 */
#define STEP_THRESHOLD          (1200UL)  /* 合加速度偏离基准 ≈0.07g, 轻晃即可计一步 */
#define STEP_RELEASE_DIV        (2U)      /* 回落到阈值 1/2 才允许下一步 */
#define STEP_MIN_INTERVAL_MS    (200U)    /* 两次计步最小间隔, 防连计 */

/* ---------- 六轴原始值 (一次连读 14 字节, 供 Motion 页 raw 显示) ---------- */
typedef struct {
    int16_t ax, ay, az;      /* 加速度计 ±2g, 16384 LSB/g */
    int16_t temp;            /* 片内温度原始值 */
    int16_t gx, gy, gz;      /* 陀螺仪 ±2000dps, 16.4 LSB/(dps) */
} MPU6050_Raw_t;

/* ---------- 对外 API ---------- */
void     MPU6050_Init(void);
uint8_t  MPU6050_WhoAmI(void);           /* 期望 0x68, 0 表示无应答 */
uint8_t  MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az);
uint8_t  MPU6050_ReadRaw(MPU6050_Raw_t *r);  /* 六轴 + 温度原始值 */

#endif /* __BSP_MPU6050_H */
