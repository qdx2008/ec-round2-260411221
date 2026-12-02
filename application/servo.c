/**
 * @file    servo.c
 * @brief   舵机角度控制实现
 *
 * ============================ 模块职责 ============================
 * 处在 application 层，负责"角度"这层语义：
 *   - 角度 -> 微秒的线性映射
 *   - 方向（正装/反装）补偿
 *   - 软限位钳位（任务书 T3）
 * 向下只调用 bsp_pwm 的"设置某通道脉宽"，不直接碰 HAL 寄存器。
 * ==================================================================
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
    int8_t  zero_offset; /*!< 零位偏移（度），最终零位 = SERVO_ZERO_DEG + 偏移 */
} servo_cfg_t;

/* 参数表顺序必须与 servo_axis_t / bsp_pwm_ch_t 一致 */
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

/* 各关节当前角度（度）。对外通过 Servo_GetAngle() 只读，
 * 插补器每拍都从这里取起点，保证运动连续。 */
static int16_t s_angle[SERVO_AXIS_NUM];

/**
 * @brief 通用区间钳位
 */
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
 * @brief 角度 -> 脉宽（微秒）
 *
 * 数学形式：
 *     脉宽 = 最小脉宽 + 角度 × (最大脉宽 - 最小脉宽) / 最大角度
 *          = 500 + ang × 1900 / 180
 *
 * 典型取值：
 *     ang = 0   -> 500  µs
 *     ang = 90  -> 1450 µs   （注意：不是 1500，因为映射区间是 500~2400）
 *     ang = 180 -> 2400 µs
 *
 * @param axis 关节
 * @param deg  已钳位的角度（调用者保证在 0~180 内）
 */
static uint16_t angle_to_pulse_us(servo_axis_t axis, int16_t deg)
{
    /* 用 int32_t 而不是 int16_t：ang × span_us 最大 180×1900 = 342000，
     * 超出 int16_t 的 32767，会溢出成负数。 */
    int32_t ang = (int32_t)deg;

    /* 反装补偿：把角度镜像，等价于脉宽方向取反 */
    if (s_cfg[axis].dir < 0)
    {
        ang = (int32_t)SERVO_ANGLE_MAX_DEG - ang;
    }

    const int32_t span_us = (int32_t)SERVO_PULSE_MAX_US - (int32_t)SERVO_PULSE_MIN_US;
    int32_t us = (int32_t)SERVO_PULSE_MIN_US + (ang * span_us) / (int32_t)SERVO_ANGLE_MAX_DEG;

    /*
     * 双保险：任何情况下都不允许输出超出舵机行程的脉宽。
     * 任务书 T3 判据明确要求"不得输出超出舵机行程的脉宽"。
     *
     * 理论上前面已经钳位过，不可能越界；但这里是防御性编程，
     * 兜住三种意外：改了 ANGLE_MAX 忘改公式、dir 配错、整数运算异常。
     */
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

/**
 * @brief 初始化：启动四路 PWM，并让所有关节停在中位
 */
void Servo_Init(void)
{
    BSP_PWM_Init();

    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        s_angle[i] = Servo_GetZeroAngle((servo_axis_t)i);
        BSP_PWM_SetPulseUs((bsp_pwm_ch_t)i, angle_to_pulse_us((servo_axis_t)i, s_angle[i]));
    }
}

/**
 * @brief 取某轴的实际零位（全局零位 + 该轴偏移，并做软限位钳位）
 *
 * 各轴机械装配角度不同，用偏移量把"代码零位"对到"机械安全姿势"，
 * 这样回零时不会撞到结构。
 */
int16_t Servo_GetZeroAngle(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return (int16_t)SERVO_ZERO_DEG;
    }

    return Servo_ClampAngle(axis, (int16_t)((int16_t)SERVO_ZERO_DEG + s_cfg[axis].zero_offset));
}

/**
 * @brief 把角度按该轴的软限位钳位后返回（不改变输出）
 *
 * 分两步：先钳到舵机物理行程 0~180，再钳到该关节的机械软限位。
 * 两步都必要：第一步防止公式越界，第二步防止撞机械结构。
 */
int16_t Servo_ClampAngle(servo_axis_t axis, int16_t deg)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return deg;
    }

    int16_t a = clamp_i16(deg, (int16_t)SERVO_ANGLE_MIN_DEG, (int16_t)SERVO_ANGLE_MAX_DEG);
    return clamp_i16(a, s_cfg[axis].limit_min, s_cfg[axis].limit_max);
}

/**
 * @brief 设置某个关节角度（立即生效，不插补）
 *
 * 注意执行顺序：先钳位 -> 再记录钳位事件 -> 最后才写 PWM。
 * 如果先写 PWM 再钳位，舵机会先收到一次越界脉宽，哪怕只有几微秒，
 * 也可能造成机械冲击。
 */
void Servo_SetAngle(servo_axis_t axis, int16_t deg)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return;
    }

    const int16_t clamped = Servo_ClampAngle(axis, deg);

    /*
     * 任务书 T3：目标越限时要"钳位并置位状态位"。
     * 但协议 0x10 的 status 字节 bit6~7 是保留位（规定填 0），
     * 没有专门的限位位，所以这里做独立事件计数 + 串口日志，
     * 不污染状态帧（详见设计说明）。
     */
    if (clamped != deg)
    {
        SysStatus_NoteLimitClamp();
    }

    s_angle[axis] = clamped;
    BSP_PWM_SetPulseUs((bsp_pwm_ch_t)axis, angle_to_pulse_us(axis, s_angle[axis]));
}

/**
 * @brief 读取当前角度（度）
 */
int16_t Servo_GetAngle(servo_axis_t axis)
{
    if (axis >= SERVO_AXIS_NUM)
    {
        return 0;
    }

    return s_angle[axis];
}

/**
 * @brief 四轴回到零位（不做插补，直接赋值）
 *
 * 上电初始化时用；正常运行时的回零走 Homing_Start()，
 * 那条路径是带插补的慢速回零，避免舵机猛冲。
 */
void Servo_SetAllToZero(void)
{
    for (uint32_t i = 0; i < (uint32_t)SERVO_AXIS_NUM; i++)
    {
        Servo_SetAngle((servo_axis_t)i, Servo_GetZeroAngle((servo_axis_t)i));
    }
}
