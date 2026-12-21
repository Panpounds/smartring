/* =====================================================================
 * mpu6050_task.c - 第 7 个任务: MPU6050 六轴 IMU 计步 (优先级 3)
 *
 * 课堂最后一个任务: 把 DHT11 的温湿度和 6050 的计步数据都送到屏幕上。
 * 不要求复杂算法, 达到 "晃一下 MPU6050, 屏幕走一步" 即可。
 *
 * 每次 50ms 用软件 I2C 连读 14 字节拿到六轴原始值:
 *   - ax/ay/az 用于计步, 同时送给 2/3 Motion 页显示 ACCELEROMETER (raw)
 *   - gx/gy/gz 送给 2/3 Motion 页显示 GYROSCOPE (raw)
 *   - WHO_AM_I 自检结果决定 1/3 页状态行 MPU6050 OK / ERR
 *
 * 简单计步算法 (三轴合加速度 + 动态阈值 + 峰值状态机 + 不应期):
 *   1) dyn = |ax|+|ay|+|az|, 与静止基准 base 比较得到动态分量 diff
 *   2) diff 超过阈值且距上一步 >=250ms -> 计一步 (peak=1 锁存)
 *   3) diff 回落到阈值一半才解除锁存, 保证一次晃动只算一步
 *   4) 静止时缓慢更新 base, 适应平放/竖放/不同安装姿态
 * 步数通过 LCD_UI_SetSteps() 交给界面, 不直接刷屏 (刷屏只在 LCD 任务)。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include "bsp_mpu6050.h"

static uint32_t _Abs16(int16_t v)
{
    return (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
}

void vTaskMpu6050(void *arg)
{
    MPU6050_Raw_t raw;
    uint32_t dyn, diff, now;
    uint32_t base = STEP_BASE_1G;
    uint32_t lastMs = 0U;
    uint32_t steps = 0U;
    uint8_t peak = 0U, id;

    (void)arg;

    MPU6050_Init();                 /* PB6/PB7 软件 I2C + 6050 上电配置 */
    id = MPU6050_WhoAmI();
    LCD_UI_SetMpuOK(id == MPU6050_WHO_AM_I_VAL);
    if (id == MPU6050_WHO_AM_I_VAL) {
        Log("MPU6050", "ID = 0x68 OK (soft I2C PB6/PB7)\r\n");
    } else {
        Log("MPU6050", "ID = 0x%02X (expect 0x68, check wiring)\r\n", (unsigned)id);
    }

    for (;;) {
        if (MPU6050_ReadRaw(&raw)) {
            dyn  = _Abs16(raw.ax) + _Abs16(raw.ay) + _Abs16(raw.az);
            diff = (dyn > base) ? (dyn - base) : (base - dyn);
            now  = BSP_GetTickMs();

            /* 六轴原始值交给界面, 由 2/3 Motion 页刷新时显示 */
            LCD_UI_SetMotion(raw.ax, raw.ay, raw.az,
                             raw.gx, raw.gy, raw.gz);

            if (!peak && diff > STEP_THRESHOLD &&
                (now - lastMs) >= STEP_MIN_INTERVAL_MS) {
                peak   = 1U;
                lastMs = now;
                steps++;
                LCD_UI_SetSteps(steps);
                Log("STEP", "count=%lu\r\n", (unsigned long)steps);
            } else if (peak && diff < STEP_THRESHOLD / STEP_RELEASE_DIV) {
                peak = 0U;          /* 松开/静止后才允许下一步 */
            }

            /* 静止时自适应基准 (一阶低通), 适应不同摆放姿态 */
            if (diff < STEP_THRESHOLD / 4U) {
                base = (base * 15U + dyn) / 16U;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(STEP_SAMPLE_MS));
    }
}
