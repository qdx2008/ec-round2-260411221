/**
 * @file    servo.c
 * @brief   舵机角度控制实现（0.1 度精度）
 */
#include "servo.h"
#include "servo_config.h"
#include "bsp_pwm.h"
#include "sys_status.h"

/* 每个关节的标定参数：软限位上下界 + 方向 + 零位偏移 */
typedef struct
{
    int16_t limit_min;   /*!< 软限位下限（度） */
    int16_t limit_max;   /*!< 软限位上限（度） */
    int8_t  dir;         /*!< +1 正装，-1 反装 */
    int8_t  zero_offset; /*!< 零位偏移（度） */
} servo_cfg_t;

static const servo_cfg_t s_cfg[SERVO_AXIS_NUM] =
{
    { SERVO_LIMIT_BASE_MIN,     SERVO_LIMIT_BASE_MAX,     SERVO_DIR_BASE,
      SERVO_ZERO_OFFSET_BASE     },
    { SERVO_LIMIT_SHOULDER_MIN, SERVO_LIMIT_SHOULDER_MAX, SERVO_DIR_SHOULDER,
      SERVO_ZERO_OFFSET_SHOULDER },
    { SERVO_LIMIT_ELBOW_MIN,    SERVO_LIMIT_ELBOW_MAX,    SERVO_DIR_ELBOW,
      SERVO_ZERO_OFFSET_ELBOW    },
    { SERVO_LIMIT_GRIPPER_MIN,  SERVO_LIMIT_GRIPPER_MAX,  SERVO_DIR_GRIPPER,
      SERVO_ZERO_OFFSET_GRIPPER  }
};

/* 各关节当前角度，单位 0.1 度（提高插补平滑度） */
static int16_t s_angle10[SERVO_AXIS_NUM];

/* 1 = 标定模式：忽略软限位，只在 0~180 度内钳位 */
static uint8_t s_calib_mode;

static int16_t clamp_i16(int16_t v, int16_t lo, int16_t hi)
{
    if (v < lo)
    {
        return lo;
    }
    if (v > hi)
    {
        return hi;
    }
    return v;
}

/**
 * @brief 0.1 度 -> 脉宽（微秒）
 *
 * 公式：脉宽 = 500 + (角度 × 1900) / 180
 * 用 0.1 度为单位后分辨率为 1900/1800 ≈ 1.06 µs，正好接近 PWM 的 1 µs 最小步进。
 */
static uint16_t deci_to_pulse_us(servo_axis_t axis, int16_t deci_deg)
{
    int32_t ang = (int32_t)deci_deg;

    if (s_cfg[axis].dir < 0)
    {
        ang = (int32_t)(SERVO_ANGLE_MAX_DEG * 10) - ang;   /* 反装：镜像 */
    }

    const int32_t span_us = (int32_t)SERVO_PULSE_MAX_US - (int32_t)SERVO_PULSE_MIN_US;
    int32_t us = (int32_t)SERVO_PULSE_MIN_US +
                 (ang * span_us) / ((int32_t)SERVO_ANGLE_MAX_DEG * 10);

    /* 双保险：绝不输出超出舵机行程的脉宽 */
    if (us < (int32_t)SERVO_PULSE_MIN_US)
    {
        us = (int32_t)SERVO_PULSE_MIN_US;
    }
    if (us > (int32_t)SERVO_PULSE_MAX_US)
    {
        us = (int32_t)SERVO_PULSE_MAX_US;
    }

    return (uint16_t)us;
}

void Servo_Init(void)
{
    BSP_PWM_Init();

    /* 只记录角度，不立即输出（上电卸力，避免一上电就顶住结构） */
    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        s_angle10[i] = (int16_t)(Servo_GetZeroAngle((servo_axis_t)i) * 10);
    }
}

int16_t Servo_ClampAngle(servo_axis_t axis, int16_t deg)
{
    if (s_calib_mode != 0u)
    {
        return clamp_i16(deg, (int16_t)SERVO_ANGLE_MIN_DEG, (int16_t)SERVO_ANGLE_MAX_DEG);
    }
    if (axis >= SERVO_AXIS_NUM)
    {
        return deg;
    }

    int16_t a = clamp_i16(deg, (int16_t)SERVO_ANGLE_MIN_DEG, (int16_t)SERVO_ANGLE_MAX_DEG);
    return clamp_i16(a, s_cfg[axis].limit_min, s_cfg[axis].limit_max);
}

int16_t Servo_GetZeroAngle(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return (int16_t)SERVO_ZERO_DEG;
    }

    return Servo_ClampAngle(axis, (int16_t)((int16_t)SERVO_ZERO_DEG + s_cfg[axis].zero_offset));
}

/**
 * @brief 以 0.1 度精度设置角度（插补器专用，平滑度更好）
 */
void Servo_SetAngleDeci(servo_axis_t axis, int16_t deci_deg)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return;
    }

    /* 钳位到软限位（换算成 0.1 度）；标定模式下只在 0~180 度内钳位 */
    const int16_t lo = (s_calib_mode != 0u) ? (int16_t)(SERVO_ANGLE_MIN_DEG * 10)
                                            : (int16_t)(s_cfg[axis].limit_min * 10);
    const int16_t hi = (s_calib_mode != 0u) ? (int16_t)(SERVO_ANGLE_MAX_DEG * 10)
                                            : (int16_t)(s_cfg[axis].limit_max * 10);
    int16_t d = deci_deg;

    if (d < lo)
    {
        d = lo;
    }
    if (d > hi)
    {
        d = hi;
    }

    if (d != deci_deg)
    {
        SysStatus_NoteLimitClamp();
    }

    s_angle10[axis] = d;
    BSP_PWM_SetPulseUs((bsp_pwm_ch_t)axis, deci_to_pulse_us(axis, d));
}

void Servo_SetAngle(servo_axis_t axis, int16_t deg)
{
    Servo_SetAngleDeci(axis, (int16_t)(deg * 10));
}

int16_t Servo_GetAngle(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return 0;
    }

    return (int16_t)(s_angle10[axis] / 10);
}

int16_t Servo_GetAngleDeci(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return 0;
    }

    return s_angle10[axis];
}

void Servo_SetAllToZero(void)
{
    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        Servo_SetAngle((servo_axis_t)i, Servo_GetZeroAngle((servo_axis_t)i));
    }
}

void Servo_SetCalibMode(int on)
{
    s_calib_mode = (on != 0) ? 1u : 0u;
}