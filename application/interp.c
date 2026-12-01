/**
 * @file    interp.c
 * @brief   多轴同步插补实现（归一化梯形速度规划）
 *
 * 算法说明（答辩要点）：
 *  1. 每个轴算出自身位移 d_i，再按"最大速度 v_max"和"最大加速度 a_max"
 *     反算出该轴单独运动所需的最短时间，四轴取最大值作为总时长 T。
 *  2. 定义一条归一的梯形速度曲线 s(t)，t∈[0,T]，s 从 0 单调增到 1，
 *     加速度时间为 0.25T，匀速段 0.5T，减速段 0.25T。
 *  3. 每个轴的位置为 start_i + d_i * s(t)，因此：
 *       - 四轴共用同一条 s(t)，必然同起同停（任务书 T2 要求 ≤20 ms）
 *       - s(t) 速度连续，故各轴角速度无跳变
 *       - 位移大的轴自动获得更大的角速度，按比例缩放
 */
#include "interp.h"
#include "servo.h"
#include "servo_config.h"
#include <math.h>
#include <stddef.h>

/* 加速段占总时长的比例，0.25 表示 加速25% / 匀速50% / 减速25% */
#define INTERP_ACCEL_RATIO   (0.25f)

static int16_t  s_start[INTERP_AXES];      /* 本次运动的起点角度 */
static float    s_delta[INTERP_AXES];      /* 本次运动的位移（度） */
static uint32_t s_duration_ms;             /* 本次运动总时长 */
static uint32_t s_elapsed_ms;              /* 已运行时间 */
static uint8_t  s_busy;                    /* 1 = 运动中 */

/**
 * @brief 归一化梯形速度曲线
 * @param t_ms     当前时刻（毫秒）
 * @param total_ms 总时长（毫秒）
 * @return 0~1 之间的归一化位移
 */
static float normalized_profile(uint32_t t_ms, uint32_t total_ms)
{
    const float total = (float)total_ms;
    const float ta    = INTERP_ACCEL_RATIO * total;      /* 加速段时长 */
    const float tc    = total - 2.0f * ta;               /* 匀速段时长 */
    const float vp    = 1.0f / (ta + tc);                /* 峰值速度 */
    const float acc   = vp / ta;                         /* 加速度 */
    const float t     = (float)t_ms;

    if (t < ta)
    {
        /* 加速段：s = 0.5 * a * t^2 */
        return 0.5f * acc * t * t;
    }

    if (t < (ta + tc))
    {
        /* 匀速段 */
        return 0.5f * acc * ta * ta + vp * (t - ta);
    }

    /* 减速段：关于终点对称 */
    const float remain = total - t;
    return 1.0f - 0.5f * acc * remain * remain;
}

void Interp_Init(void)
{
    for (int i = 0; i < INTERP_AXES; i++)
    {
        s_start[i] = Servo_GetAngle((servo_axis_t)i);
        s_delta[i] = 0.0f;
    }

    s_duration_ms = 0u;
    s_elapsed_ms  = 0u;
    s_busy        = 0u;
}

int Interp_MoveToEx(const int16_t target_deg[INTERP_AXES], uint16_t min_duration_ms)
{
    int16_t clamped[INTERP_AXES];
    float   need_ms = 0.0f;

    if (target_deg == NULL)
    {
        return -1;
    }

    /* 第一步：目标先按软限位钳位，再算出四轴中最长的运动时间 */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        clamped[i] = Servo_ClampAngle((servo_axis_t)i, target_deg[i]);

        const float d = fabsf((float)clamped[i] - (float)Servo_GetAngle((servo_axis_t)i));

        /* 速度约束：v_peak = d / (0.75T) 度/毫秒 */
        const float t_v = (d * 1000.0f) / (0.75f * SERVO_VMAX_DEG_PER_S);

        /* 加速度约束：a = d / (0.1875 T^2) 度/毫秒² */
        const float t_a = sqrtf((d * 1000000.0f) / (0.1875f * SERVO_AMAX_DEG_PER_S2));

        if (t_v > need_ms)
        {
            need_ms = t_v;
        }
        if (t_a > need_ms)
        {
            need_ms = t_a;
        }
    }

    if (need_ms < 2.0f)
    {
        need_ms = 2.0f;
    }

    /* 调用者指定的最小时长优先（回零等慢速场合） */
    if ((float)min_duration_ms > need_ms)
    {
        need_ms = (float)min_duration_ms;
    }

    /* 第二步：记录起点与位移，四轴共用同一时长 */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        s_start[i] = Servo_GetAngle((servo_axis_t)i);
        s_delta[i] = (float)clamped[i] - (float)s_start[i];
    }

    s_duration_ms = (uint32_t)(need_ms + 0.5f);
    s_elapsed_ms  = 0u;
    s_busy        = 1u;

    return 0;
}

int Interp_MoveTo(const int16_t target_deg[INTERP_AXES])
{
    return Interp_MoveToEx(target_deg, 0u);
}

int Interp_IsBusy(void)
{
    return (int)s_busy;
}

void Interp_Abort(void)
{
    s_busy        = 0u;
    s_elapsed_ms  = 0u;
    s_duration_ms = 0u;
}

void Interp_Tick1ms(void)
{
    if (s_busy == 0u)
    {
        return;
    }

    s_elapsed_ms++;

    if (s_elapsed_ms >= s_duration_ms)
    {
        /* 收尾：精确落到目标点，避免浮点累积误差 */
        for (int i = 0; i < INTERP_AXES; i++)
        {
            Servo_SetAngle((servo_axis_t)i, (int16_t)((float)s_start[i] + s_delta[i]));
        }
        s_busy = 0u;
        return;
    }

    const float s = normalized_profile(s_elapsed_ms, s_duration_ms);

    for (int i = 0; i < INTERP_AXES; i++)
    {
        const float pos = (float)s_start[i] + s_delta[i] * s;
        /* 四舍五入到整度 */
        const int16_t deg = (int16_t)((pos >= 0.0f) ? (pos + 0.5f) : (pos - 0.5f));
        Servo_SetAngle((servo_axis_t)i, deg);
    }
}
