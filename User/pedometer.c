/* =====================================================================
 * pedometer.c - 计步 / 步频 / 运动状态实现
 *
 * 输入: 每 20ms 一次的 |ax|+|ay|+|az| (三轴合加速度的近似值)
 * 输出: 总步数、SPM 步频、WALKING/RUNNING/IDLE
 *
 * 算法分四步:
 *   1) 静止基准 base 用一阶低通缓慢跟随, 适应不同摆放姿态
 *   2) diff = |dyn - base|, 超过 PEDO_THRESHOLD 记一步并锁存 peak
 *   3) diff 回落到阈值一半才解锁, 一次晃动只算一步
 *   4) 用最近 16 个步点的时间戳算 SPM, 再用 SPM 判断走/跑
 *
 * 注意: 本文件不碰 I2C, 也不直接刷屏, 只做纯算法。
 * ===================================================================== */
#include "pedometer.h"
#include "bsp.h"

static uint32_t s_steps;
static uint32_t s_base;
static uint32_t s_lastStepMs;
static uint32_t s_lastStepAt;
static uint8_t  s_peak;
static uint8_t  s_online;
static uint16_t s_cadence;
static uint8_t  s_activity;

/* 最近若干次计步的时间戳, 用环形缓冲算步频 */
static uint32_t s_hist[PEDO_HISTORY_LEN];
static uint8_t  s_histIdx;
static uint8_t  s_histCount;

static void HistPush(uint32_t t)
{
    s_hist[s_histIdx] = t;
    s_histIdx = (uint8_t)((s_histIdx + 1U) % PEDO_HISTORY_LEN);
    if (s_histCount < PEDO_HISTORY_LEN) {
        s_histCount++;
    }
}

void Pedometer_Init(void)
{
    s_steps = 0UL;
    s_base = PEDO_BASE_1G;
    s_lastStepMs = 0UL;
    s_lastStepAt = 0UL;
    s_peak = 0U;
    s_online = 0U;
    s_cadence = 0U;
    s_activity = PEDO_ACT_IDLE;
    s_histIdx = 0U;
    s_histCount = 0U;
    for (uint8_t i = 0U; i < PEDO_HISTORY_LEN; i++) {
        s_hist[i] = 0UL;
    }
}

void Pedometer_SetOnline(uint8_t online)
{
    s_online = online ? 1U : 0U;
}

void Pedometer_Update(uint32_t dyn)
{
    uint32_t diff;
    uint32_t now;

    diff = (dyn > s_base) ? (dyn - s_base) : (s_base - dyn);
    now  = BSP_GetTickMs();

    /* ---- 峰值检测: 一次晃动只记一步 ---- */
    if ((s_peak == 0U) &&
        (diff > PEDO_THRESHOLD) &&
        ((now - s_lastStepMs) >= PEDO_MIN_INTERVAL_MS))
    {
        s_peak = 1U;
        s_lastStepMs = now;
        s_lastStepAt = now;
        s_steps++;
        HistPush(now);
    }
    else if (s_peak != 0U)
    {
        /* 先是正常回落: 晃完松手, diff 掉到低门限 -> 解锁, 等下一次晃动 */
        if (diff < (PEDO_THRESHOLD / PEDO_RELEASE_DIV))
        {
            s_peak = 0U;
        }
        /* 板子斜着放 / 一直有偏移, diff 迟迟回不来:
           旧做法是"超时直接解锁", 结果 diff 还超阈值, 下一轮立刻又计一步,
           表现为不晃也一直跳。现在改成把当前姿态认作新基准(diff 归零),
           这一步不算新步 —— 只有之后真的又晃过阈值才会再计。 */
        else if ((now - s_lastStepMs) >= PEDO_REBASE_MS)
        {
            s_base = dyn;
            s_lastStepMs = now;
            s_peak = 0U;
        }
    }

    /* ---- 静止时缓慢更新基准, 适应水平/竖直等不同安装姿态 ---- */
    if (diff < (PEDO_THRESHOLD / 4U)) {
        s_base = ((s_base << PEDO_STILL_SHIFT) - s_base + dyn) >> PEDO_STILL_SHIFT;
    }

    /* ---- 步频 SPM: 用最近 N 个步点的时间跨度算平均每分钟步数 ---- */
    if ((s_histCount >= 2U) &&
        ((now - s_lastStepAt) < PEDO_SPM_IDLE_MS))
    {
        uint8_t newest = (uint8_t)((s_histIdx + PEDO_HISTORY_LEN - 1U) % PEDO_HISTORY_LEN);
        uint8_t oldest = (uint8_t)((s_histIdx + PEDO_HISTORY_LEN - s_histCount) % PEDO_HISTORY_LEN);
        uint32_t span = s_hist[newest] - s_hist[oldest];

        if (span > 0UL) {
            uint32_t cad = ((uint32_t)(s_histCount - 1U) * 60000UL) / span;
            if (cad > PEDO_SPM_MAX) cad = PEDO_SPM_MAX;
            s_cadence = (uint16_t)cad;
        }
    }
    else
    {
        s_cadence = 0U;       /* 停下来 2 秒后步频归零 */
    }

    /* ---- 走路 / 跑步识别 ---- */
    if (s_cadence >= PEDO_RUN_MIN_SPM) {
        s_activity = PEDO_ACT_RUNNING;
    }
    else if (s_cadence >= PEDO_WALK_MIN_SPM) {
        s_activity = PEDO_ACT_WALKING;
    }
    else {
        s_activity = PEDO_ACT_IDLE;
    }
}

void Pedometer_Get(Pedometer_Info_t *info)
{
    if (info == (Pedometer_Info_t *)0) { return; }
    info->steps    = s_steps;
    info->cadence  = s_cadence;
    info->activity = s_activity;
    info->online   = s_online;
}

const char *Pedometer_ActivityName(uint8_t activity)
{
    switch (activity)
    {
        case PEDO_ACT_WALKING: return "WALKING";
        case PEDO_ACT_RUNNING: return "RUNNING";
        default:               return "IDLE";
    }
}
