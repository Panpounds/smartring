#ifndef __PEDOMETER_H
#define __PEDOMETER_H

/* =====================================================================
 * pedometer.h - MPU6050 计步 / 步频 / 运动状态模块
 *
 * 本文件只放"算法参数"和接口, 不碰 bsp_mpu6050.c 的软件 I2C 位时序。
 * 调用方每 20ms 把三轴合加速度 dyn 传进来, 模块输出:
 *   - 总步数 steps
 *   - 步频 cadence (SPM, steps per minute)
 *   - 运动状态 ACT_IDLE / ACT_WALKING / ACT_RUNNING
 *
 * 调参位置就在下面这些宏, 不需要改 I2C 驱动:
 *   PEDO_THRESHOLD       步幅阈值。晃了不计数 -> 调小; 手抖乱计 -> 调大。
 *   PEDO_RELEASE_DIV     回滞系数。一次晃动计多步 -> 调大(如 3 或 4)。
 *   PEDO_MIN_INTERVAL_MS 两次计步最小间隔。偏高 -> 调大(如 250~300)。
 *   PEDO_REBASE_MS       锁存后这么久还没回落 -> 认定姿态变了, 只重新校准基准,
 *                        不计步。这样斜着放也不会自己一直加步。
 *   PEDO_WALK_MIN_SPM    走路步频下限。
 *   PEDO_RUN_MIN_SPM     跑步步频下限。
 * ===================================================================== */
#include <stdint.h>

/* ---------- 采样与计步核心参数 ---------- */
#define PEDO_SAMPLE_MS          (20U)     /* 采样周期, 与 mpu6050_task 一致 */
#define PEDO_BASE_1G            (16384UL) /* ±2g 量程: 16384 LSB/g */
#define PEDO_THRESHOLD          (700UL)   /* 偏离静止基准多少算"一步", 调小=晃一下就变 */
#define PEDO_RELEASE_DIV        (2U)      /* 回落到阈值的 1/2 才解锁 */
#define PEDO_MIN_INTERVAL_MS    (200U)    /* 两次计步最小间隔, 防连计 */
#define PEDO_REBASE_MS          (1000U)   /* 锁存超过 1s 还没回落 -> 认了新姿态, 校准基准但不计步 */
#define PEDO_STILL_SHIFT        (4U)      /* 静止时基准低通: base=(15*base+dyn)/16 */

/* ---------- 步频 / 状态识别参数 ---------- */
#define PEDO_SPM_IDLE_MS        (2000U)   /* 超过 2s 没新步 -> 步频 0 */
#define PEDO_SPM_MAX            (400U)    /* 步频上限, 防异常尖峰 */
#define PEDO_WALK_MIN_SPM       (60U)     /* >=60SPM 认为是 WALKING */
#define PEDO_RUN_MIN_SPM        (120U)    /* >=120SPM 认为是 RUNNING */
#define PEDO_HISTORY_LEN        (16U)     /* 最近 16 个步点时间戳 */

typedef enum
{
    PEDO_ACT_IDLE = 0U,
    PEDO_ACT_WALKING = 1U,
    PEDO_ACT_RUNNING = 2U
} PedoActivity_t;

typedef struct
{
    uint32_t steps;      /* 总步数 */
    uint16_t cadence;    /* 步频 SPM */
    uint8_t  activity;   /* PEDO_ACT_xxx */
    uint8_t  online;     /* 1=MPU6050 自检通过 */
} Pedometer_Info_t;

void  Pedometer_Init(void);
void  Pedometer_SetOnline(uint8_t online);
void  Pedometer_Update(uint32_t dyn);       /* dyn = |ax|+|ay|+|az| */
void  Pedometer_Get(Pedometer_Info_t *info);
const char *Pedometer_ActivityName(uint8_t activity);

#endif /* __PEDOMETER_H */
