/**
 * @file    servo.h
 * @brief   舵机角度控制（角度 -> 脉宽 -> 硬件）
 *
 * 对应任务书 2.3 建议结构中的 application/ 层：
 * 负责角度语义、方向、软限位，向下调用 bsp_pwm。
 */
#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>

/* 四个关节，顺序须与 bsp_pwm_ch_t 一致 */
typedef enum
{
    SERVO_BASE = 0,
    SERVO_SHOULDER,
    SERVO_ELBOW,
    SERVO_GRIPPER,
    SERVO_AXIS_NUM
} servo_axis_t;

/** 初始化：启动 PWM，并让四个关节停在中位 */
void Servo_Init(void);

/**
 * @brief 设置某个关节的目标角度（立即生效，不插补）
 * @param axis 关节
 * @param deg  角度，0~180；超出软限位会被钳位（任务书 T3 要求）
 */
void Servo_SetAngle(servo_axis_t axis, int16_t deg);

/** 读取某个关节当前角度（度） */
int16_t Servo_GetAngle(servo_axis_t axis);

/** 把角度按该轴的软限位钳位后返回，不改变输出 */
int16_t Servo_ClampAngle(servo_axis_t axis, int16_t deg);

/** 取该轴的实际零位角度（全局零位 + 该轴偏移，已做软限位钳位） */
int16_t Servo_GetZeroAngle(servo_axis_t axis);

/** 四个关节回到零位 */
void Servo_SetAllToZero(void);

#endif /* SERVO_H */
