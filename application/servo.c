/**
 * @file    servo.c
 * @brief   舵机角度控制实现
 */
#include "servo.h"
#include "servo_config.h"
#include "bsp_pwm.h"
#include "sys_status.h"

/* 每个关节的标定参数 */
typedef struct
{
    int16_t limit_min;
    int16_t limit_max;
    int8_t  dir;
} servo_cfg_t;

static const servo_cfg_t s_cfg[SERVO_AXIS_NUM] =
{
    { SERVO_LIMIT_BASE_MIN,     SERVO_LIMIT_BASE_MAX,     SERVO_DIR_BASE     },
    { SERVO_LIMIT_SHOULDER_MIN, SERVO_LIMIT_SHOULDER_MAX, SERVO_DIR_SHOULDER },
    { SERVO_LIMIT_ELBOW_MIN,    SERVO_LIMIT_ELBOW_MAX,    SERVO_DIR_ELBOW    },
    { SERVO_LIMIT_GRIPPER_MIN,  SERVO_LIMIT_GRIPPER_MAX,  SERVO_DIR_GRIPPER  }
};

/* 各关节当前角度（度），对外只读 */
static int16_t s_angle[SERVO_AXIS_NUM];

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

/*
 * 角度 -> 脉宽（微秒）
 * 线性映射：0° -> SERVO_PULSE_MIN_US，180° -> SERVO_PULSE_MAX_US
 * 方向为 -1 时角度先做镜像，实现反装补偿。
 */
static uint16_t angle_to_pulse_us(servo_axis_t axis, int16_t deg)
{
    int32_t ang = (int32_t)deg;

    if (s_cfg[axis].dir < 0)
    {
        ang = (int32_t)SERVO_ANGLE_MAX_DEG - ang;
    }

    const int32_t span_us = (int32_t)SERVO_PULSE_MAX_US - (int32_t)SERVO_PULSE_MIN_US;
    int32_t us = (int32_t)SERVO_PULSE_MIN_US + (ang * span_us) / (int32_t)SERVO_ANGLE_MAX_DEG;

    /* 双保险：任何情况下都不允许输出超出舵机行程的脉宽 */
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

    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        s_angle[i] = (int16_t)SERVO_ZERO_DEG;
        BSP_PWM_SetPulseUs((bsp_pwm_ch_t)i, angle_to_pulse_us((servo_axis_t)i, s_angle[i]));
    }
}

int16_t Servo_ClampAngle(servo_axis_t axis, int16_t deg)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return deg;
    }

    int16_t a = clamp_i16(deg, (int16_t)SERVO_ANGLE_MIN_DEG, (int16_t)SERVO_ANGLE_MAX_DEG);
    return clamp_i16(a, s_cfg[axis].limit_min, s_cfg[axis].limit_max);
}

void Servo_SetAngle(servo_axis_t axis, int16_t deg)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return;
    }

    const int16_t clamped = Servo_ClampAngle(axis, deg);

    /* T3：目标越限时记录一次钳位事件（协议保留位不上报，见设计说明） */
    if (clamped != deg)
    {
        SysStatus_NoteLimitClamp();
    }

    s_angle[axis] = clamped;
    BSP_PWM_SetPulseUs((bsp_pwm_ch_t)axis, angle_to_pulse_us(axis, s_angle[axis]));
}

int16_t Servo_GetAngle(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return 0;
    }

    return s_angle[axis];
}

void Servo_SetAllToZero(void)
{
    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        Servo_SetAngle((servo_axis_t)i, (int16_t)SERVO_ZERO_DEG);
    }
}
