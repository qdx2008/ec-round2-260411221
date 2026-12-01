/**
 * @file    interp.c
 * @brief   多轴同步插补实现（归一化梯形速度规划）
 *
 * ======================= 算法总览（答辩重点） =======================
 * 问题：四个轴各自走各自的，走得快的先到，违背任务书 T2「同起同停」。
 *
 * 解决思路：不直接给每个轴规划轨迹，而是
 *   1) 先算出四轴所需的"最短时间"，取最大值作为统一总时长 T；
 *   2) 定义一条归一化的梯形速度曲线 s(t)：t∈[0,T]，s 从 0 单调增到 1；
 *   3) 每轴位置 = 起点 + 位移 × s(t)。
 *
 * 好处：
 *   - 四轴共用同一个 s(t) -> 必然同起同停（判据 ≤20 ms）
 *   - s(t) 速度连续 -> 各轴角速度无跳变
 *   - 位移大的轴自动获得更大角速度，按比例缩放
 * ==================================================================
 */
#include "interp.h"
#include "servo.h"
#include "servo_config.h"
#include <math.h>
#include <stddef.h>

/* 加速段占总时长的比例：0.25 表示 加速25% / 匀速50% / 减速25% */
#define INTERP_ACCEL_RATIO   (0.25f)

static int16_t  s_start[INTERP_AXES];      /*!< 本次运动的起点角度（度） */
static float    s_delta[INTERP_AXES];      /*!< 本次运动的位移（度），可正可负 */
static uint32_t s_duration_ms;             /*!< 本次运动总时长（毫秒） */
static uint32_t s_elapsed_ms;              /*!< 已运行时间（毫秒） */
static uint8_t  s_busy;                    /*!< 1 = 正在运动 */

/**
 * @brief 归一化梯形速度曲线 s(t)
 *
 * 设总位移为 1、总时长 T、加速段 ta = 0.25T、匀速段 tc = 0.5T、减速段 0.25T。
 *
 * 由"位移 = 速度 × 时间"可推得：
 *     峰值速度 vp  = 1 / (T - ta)        （只有匀速段 + 半个加速段在"满速"）
 *     加速度   acc = vp / ta             （从 0 加到 vp 用 ta 时间）
 *
 * 代入 ta = 0.25T：
 *     vp  = 1 / (0.75T)
 *     acc = 1 / (0.1875 T²)
 *
 * @param t_ms     当前时刻（毫秒）
 * @param total_ms 总时长（毫秒）
 * @return 0~1 之间的归一化位移
 */
static float normalized_profile(uint32_t t_ms, uint32_t total_ms)
{
    const float total = (float)total_ms;
    const float ta    = INTERP_ACCEL_RATIO * total;      /* 加速段时长 = 0.25T */
    const float tc    = total - 2.0f * ta;               /* 匀速段时长 = 0.5T  */
    const float vp    = 1.0f / (ta + tc);                /* 峰值速度（归一化） */
    const float acc   = vp / ta;                         /* 加速度             */
    const float t     = (float)t_ms;

    if (t < ta)
    {
        /* 加速段：匀加速位移公式 s = ½at² */
        return 0.5f * acc * t * t;
    }

    if (t < (ta + tc))
    {
        /* 匀速段：加速段已走的距离 + 匀速增量 */
        return 0.5f * acc * ta * ta + vp * (t - ta);
    }

    /*
     * 减速段：用"离终点还剩多少时间"倒推。
     * 正向累加会有浮点误差，导致 t=T 时 s 不等于 1；
     * 倒推形式保证 remain=0 时 s 精确等于 1，稳稳落到终点。
     */
    const float remain = total - t;
    return 1.0f - 0.5f * acc * remain * remain;
}

/**
 * @brief 初始化插补器（上电调用一次，必须在 Servo_Init 之后）
 */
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

/**
 * @brief 四轴同步运动到目标角度（可指定最小时长）
 *
 * 时长推导（从 normalized_profile 的公式反解）：
 *   速度约束：vp = d/(0.75T) ≤ vmax  =>  T ≥ d×1000 / (0.75×vmax)   [毫秒]
 *   加速度约束：acc = d/(0.1875T²) ≤ amax => T ≥ √(d×10⁶ / (0.1875×amax))
 *
 * 两个约束都要满足，取较大者；四轴再取最大，即"最慢的轴决定总时长"。
 */
int Interp_MoveToEx(const int16_t target_deg[INTERP_AXES], uint16_t min_duration_ms)
{
    int16_t clamped[INTERP_AXES];
    float   need_ms = 0.0f;

    if (target_deg == NULL)
    {
        return -1;
    }

    /* ---------- 第一步：目标钳位，并算出四轴所需的最短时间 ---------- */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        /* 目标先按软限位钳位，保证越界角度不会进入插补器 */
        clamped[i] = Servo_ClampAngle((servo_axis_t)i, target_deg[i]);

        /* 本轴要走的距离（度） */
        const float d = fabsf((float)clamped[i] - (float)Servo_GetAngle((servo_axis_t)i));

        /* 速度约束下的最短时间（毫秒） */
        const float t_v = (d * 1000.0f) / (0.75f * SERVO_VMAX_DEG_PER_S);

        /* 加速度约束下的最短时间（毫秒） */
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

    /* 下限 2 ms：防止位移极小时 T 趋近 0，导致除零或速度爆炸 */
    if (need_ms < 2.0f)
    {
        need_ms = 2.0f;
    }

    /* 调用者指定的最小时长优先（回零等慢速场合，故意拉长到 1500 ms） */
    if ((float)min_duration_ms > need_ms)
    {
        need_ms = (float)min_duration_ms;
    }

    /* ---------- 第二步：记录起点、位移，四轴共用同一总时长 ---------- */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        /*
         * 起点取"当前实际角度"而不是上次的目标角度：
         * 这样运动中途改目标也能从当前位置平滑接续，不会跳变。
         */
        s_start[i] = Servo_GetAngle((servo_axis_t)i);
        s_delta[i] = (float)clamped[i] - (float)s_start[i];
    }

    s_duration_ms = (uint32_t)(need_ms + 0.5f);   /* +0.5 是四舍五入 */
    s_elapsed_ms  = 0u;
    s_busy        = 1u;

    return 0;
}

/**
 * @brief 等价接口：不指定最小时长
 */
int Interp_MoveTo(const int16_t target_deg[INTERP_AXES])
{
    return Interp_MoveToEx(target_deg, 0u);
}

/**
 * @brief 是否仍在运动
 */
int Interp_IsBusy(void)
{
    return (int)s_busy;
}

/**
 * @brief 中止当前运动（保持当前姿态）
 *
 * 用于 T4 的 I2C 故障安全态：传感器失效时立即停止输出运动指令，
 * 舵机保持在上一次的角度不动，等待故障恢复。
 */
void Interp_Abort(void)
{
    s_busy        = 0u;
    s_elapsed_ms  = 0u;
    s_duration_ms = 0u;
}

/**
 * @brief 插补节拍，必须在 1 ms 中断中调用
 *
 * 挂在 SysTick 中断里（见 Core/Src/stm32f1xx_it.c），1000 Hz。
 * 放中断而不放主循环的原因：主循环里有 BSP_LOG() 这类阻塞的串口发送，
 * 如果插补也在主循环，日志一多发动作就会卡顿；中断则不受影响。
 */
void Interp_Tick1ms(void)
{
    if (s_busy == 0u)
    {
        return;
    }

    s_elapsed_ms++;

    if (s_elapsed_ms >= s_duration_ms)
    {
        /*
         * 收尾：精确赋目标值。
         * 浮点 s(t) 在 t=T 理论上等于 1.0，但可能算成 0.99998，
         * 直接赋 start+delta 可以避免每段运动积累 1° 的误差。
         */
        for (int i = 0; i < INTERP_AXES; i++)
        {
            Servo_SetAngle((servo_axis_t)i, (int16_t)((float)s_start[i] + s_delta[i]));
        }
        s_busy = 0u;
        return;
    }

    const float s = normalized_profile(s_elapsed_ms, s_duration_ms);

    /*
     * 核心一行：pos = 起点 + 位移 × s
     *   - 四轴用同一个 s -> 时间轴一致 -> 同起同停
     *   - delta 不同     -> 位移大的轴转得快，但同一时刻到达
     *   - 每拍算绝对位置（不是累加增量）-> 某一拍被延迟也不会累积误差
     */
    for (int i = 0; i < INTERP_AXES; i++)
    {
        const float pos = (float)s_start[i] + s_delta[i] * s;
        /* 四舍五入到整度（正负分别处理，避免 -0.4 舍成 0 的偏差） */
        const int16_t deg = (int16_t)((pos >= 0.0f) ? (pos + 0.5f) : (pos - 0.5f));
        Servo_SetAngle((servo_axis_t)i, deg);
    }
}
