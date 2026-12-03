/**
 * @file    interp.c
 * @brief   多轴同步插补实现（归一化梯形速度规划，0.1 度精度）
 *
 * ======================= 算法总览（答辩重点） =======================
 * 问题：四个轴各走各的，走得快的先到，违背任务书 T2「同起同停」。
 *
 * 解决思路：
 *   1) 先算四轴各自所需最短时间，取最大值作为统一总时长 T；
 *   2) 定义一条归一化梯形速度曲线 s(t)：t∈[0,T]，s 从 0 单调增到 1；
 *   3) 每轴位置 = 起点 + 位移 × s(t)。
 *
 * 精度：内部以 0.1 度为单位计算，1 个 PWM 计数约 1.06 µs，
 *       与角度步进（0.1° ≈ 1 µs）匹配，运动更平滑。
 * ==================================================================
 */
#include "interp.h"
#include "servo.h"
#include "servo_config.h"
#include <math.h>
#include <stddef.h>

/* 加速段占总时长的比例：0.25 表示 加速25% / 匀速50% / 减速25% */
#define INTERP_ACCEL_RATIO   (0.25f)

/*
 * 插补分频：每多少个 1ms 节拍执行一次插补。
 *   1 = 1000 Hz（默认，运动最平滑）
 *   5 =  200 Hz（任务书最低要求，用于对比抖动来源）
 */
#define INTERP_DIV_MS        (20u)

static int16_t  s_start[INTERP_AXES];      /*!< 起点角度（0.1 度） */
static float    s_delta[INTERP_AXES];      /*!< 位移（0.1 度） */
static uint32_t s_duration_ms;             /*!< 总时长 */
static uint32_t s_elapsed_ms;              /*!< 已运行时间 */
static uint8_t  s_busy;                    /*!< 1 = 运动中 */

/**
 * @brief 归一化梯形速度曲线
 *
 * 设总位移 1、总时长 T、加速段 ta = 0.25T、匀速段 tc = 0.5T：
 *   峰值速度 vp  = 1 / (T - ta)
 *   加速度   acc = vp / ta
 */
static float normalized_profile(uint32_t t_ms, uint32_t total_ms)
{
    const float total = (float)total_ms;
    const float ta    = INTERP_ACCEL_RATIO * total;
    const float tc    = total - 2.0f * ta;
    const float vp    = 1.0f / (ta + tc);
    const float acc   = vp / ta;
    const float t     = (float)t_ms;

    if (t < ta)
    {
        return 0.5f * acc * t * t;                        /* 加速段 s = ½at² */
    }

    if (t < (ta + tc))
    {
        return 0.5f * acc * ta * ta + vp * (t - ta);      /* 匀速段 */
    }

    /* 减速段用倒推，保证 t=T 时 s 精确等于 1 */
    const float remain = total - t;
    return 1.0f - 0.5f * acc * remain * remain;
}

void Interp_Init(void)
{
    for (int i = 0; i < INTERP_AXES; i++)
    {
        s_start[i] = Servo_GetAngleDeci((servo_axis_t)i);
        s_delta[i] = 0.0f;
    }

    s_duration_ms = 0u;
    s_elapsed_ms  = 0u;
    s_busy        = 0u;
}

/**
 * @brief 四轴同步运动到目标角度（可指定最小时长）
 *
 * 时长反解：
 *   速度约束  vp  = d/(0.75T) ≤ vmax  =>  T ≥ d×1000/(0.75×vmax)
 *   加速度约束 acc = d/(0.1875T²) ≤ amax => T ≥ √(d×10⁶/(0.1875×amax))
 */
int Interp_MoveToEx(const int16_t target_deg[INTERP_AXES], uint16_t min_duration_ms)
{
    int16_t clamped[INTERP_AXES];
    float   need_ms = 0.0f;

    if (target_deg == NULL)
    {
        return -1;
    }

    for (int i = 0; i < INTERP_AXES; i++)
    {
        clamped[i] = Servo_ClampAngle((servo_axis_t)i, target_deg[i]);

        /* 位移（度） */
        const float d = fabsf((float)clamped[i] - (float)Servo_GetAngle((servo_axis_t)i));

        const float t_v = (d * 1000.0f) / (0.75f * SERVO_VMAX_DEG_PER_S);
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

    if ((float)min_duration_ms > need_ms)
    {
        need_ms = (float)min_duration_ms;
    }

    for (int i = 0; i < INTERP_AXES; i++)
    {
        s_start[i] = Servo_GetAngleDeci((servo_axis_t)i);
        s_delta[i] = ((float)clamped[i] - (float)Servo_GetAngle((servo_axis_t)i)) * 10.0f;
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

/**
 * @brief 插补节拍，1 ms 中断中调用
 */
void Interp_Tick1ms(void)
{
    /* 分频：每 INTERP_DIV_MS 个 1ms 节拍真正插补一次 */
    static uint8_t div_cnt = 0u;

    if (++div_cnt < INTERP_DIV_MS)
    {
        return;
    }
    div_cnt = 0u;

    if (s_busy == 0u)
    {
        return;
    }

    s_elapsed_ms += INTERP_DIV_MS;

    if (s_elapsed_ms >= s_duration_ms)
    {
        /* 收尾：精确落到目标（0.1 度） */
        for (int i = 0; i < INTERP_AXES; i++)
        {
            Servo_SetAngleDeci((servo_axis_t)i,
                               (int16_t)((float)s_start[i] + s_delta[i]));
        }
        s_busy = 0u;
        return;
    }

    const float s = normalized_profile(s_elapsed_ms, s_duration_ms);

    /*
     * pos = 起点 + 位移 × s（0.1 度单位）
     * 四轴共用同一个 s -> 同起同停；每拍算绝对位置 -> 不累积误差。
     */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        const float pos = (float)s_start[i] + s_delta[i] * s;
        const int16_t deci = (int16_t)((pos >= 0.0f) ? (pos + 0.5f) : (pos - 0.5f));
        Servo_SetAngleDeci((servo_axis_t)i, deci);
    }
}
