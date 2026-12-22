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
 * 计步算法已独立到 pedometer.c/h:
 *   - 三轴合加速度 + 动态基准 + 峰值锁存 + 不应期
 *   - 输出总步数、SPM 步频、WALKING/RUNNING/IDLE
 *   - 阈值参数集中在 pedometer.h, 调参不用动 I2C 驱动
 * 步数/步频/状态通过 LCD_UI_SetPedometer() 交给界面, 不直接刷屏。
 * ===================================================================== */
#include "app_tasks.h"
#include "app_config.h"
#include "bsp.h"
#include "lcd_ui.h"
#include "bsp_mpu6050.h"
#include "pedometer.h"

static uint32_t _Abs16(int16_t v)
{
    return (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
}

void vTaskMpu6050(void *arg)
{
    MPU6050_Raw_t raw;
    Pedometer_Info_t info;
    uint32_t dyn;
    uint32_t prevSteps;
    uint8_t id;

    (void)arg;

    /* 软件 I2C 底层完全沿用原驱动, 这里只加计步模块 */
    MPU6050_Init();                 /* PB6/PB7 软件 I2C + 6050 上电配置 */
    Pedometer_Init();
    id = MPU6050_WhoAmI();
    Pedometer_SetOnline(id == MPU6050_WHO_AM_I_VAL ? 1U : 0U);
    LCD_UI_SetMpuOK(id == MPU6050_WHO_AM_I_VAL);
    if (id == MPU6050_WHO_AM_I_VAL) {
        Log("MPU6050", "ID = 0x68 OK (soft I2C PB6/PB7)\r\n");
    } else {
        Log("MPU6050", "ID = 0x%02X (expect 0x68, check wiring)\r\n", (unsigned)id);
    }

    for (;;) {
        if (MPU6050_ReadRaw(&raw)) {
            dyn = _Abs16(raw.ax) + _Abs16(raw.ay) + _Abs16(raw.az);

            /* 六轴原始值交给界面, 由 Motion 页刷新时显示 */
            LCD_UI_SetMotion(raw.ax, raw.ay, raw.az,
                             raw.gx, raw.gy, raw.gz);

            /* 计步算法独立模块: 内部完成阈值、回滞、步频、走/跑判断 */
            Pedometer_Get(&info);
            prevSteps = info.steps;
            Pedometer_Update(dyn);
            Pedometer_Get(&info);

            LCD_UI_SetSteps(info.steps);
            LCD_UI_SetPedometer(info.steps, info.cadence,
                                info.activity, info.online);

            if (info.steps != prevSteps) {
                Log("STEP", "count=%lu\r\n", (unsigned long)info.steps);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(PEDO_SAMPLE_MS));
    }
}
