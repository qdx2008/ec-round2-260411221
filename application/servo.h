/**
 * @file    servo.h
 * @brief   舵机角度控制（角度 -> 脉宽 -> 硬件）
 *
 * 角度内部以 0.1 度为单位存储，插补器使用 Servo_SetAngleDeci() 可获得更平滑的运动。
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

/** 初始化：记录零位角度（上电不输出 PWM，舵机卸力） */
void Servo_Init(void);

/** 标定模式：绕过软限位，用于找出机械安全范围 */
void Servo_SetCalibMode(int on);

/** 设置角度（单位：度），自动钳位到软限位 */
void Servo_SetAngle(servo_axis_t axis, int16_t deg);

/**
 * @brief 以 0.1 度精度设置角度（插补器使用）
 * @param deci_deg 角度 ×10，例如 90.5° 传入 905
 */
void Servo_SetAngleDeci(servo_axis_t axis, int16_t deci_deg);

/** 读取当前角度（度，向下取整） */
int16_t Servo_GetAngle(servo_axis_t axis);

/** 读取当前角度（0.1 度） */
int16_t Servo_GetAngleDeci(servo_axis_t axis);

/** 把角度按该轴的软限位钳位后返回，不改变输出 */
int16_t Servo_ClampAngle(servo_axis_t axis, int16_t deg);

/** 取该轴的实际零位角度（全局零位 + 该轴偏移，已做软限位钳位） */
int16_t Servo_GetZeroAngle(servo_axis_t axis);

/** 四个关节回到零位 */
void Servo_SetAllToZero(void);

#endif /* SERVO_H */
