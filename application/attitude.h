/**
 * @file    attitude.h
 * @brief   姿态检测与安全态（任务书 T4）
 *
 * 职责：
 *  - 周期性读取 MPU6050，计算小臂实测俯仰角
 *  - 与"目标倾角"（由关节目标角换算）对比并打印
 *  - I2C 连续 1 s 失败时进入安全态：中止运动、置位 bit4/bit2
 *  - 传感器恢复后自动清除故障，可继续工作
 */
#ifndef ATTITUDE_H
#define ATTITUDE_H

#include <stdint.h>

/** 初始化（含静止零偏校准；未接传感器时降级运行，不影响其他功能） */
void Attitude_Init(void);

/** 主循环调用，内部按 10 ms 周期采样 */
void Attitude_Task(void);

/** 1 = 当前处于 I2C 故障安全态 */
int Attitude_IsFault(void);

/** 1 = 已检测到 MPU6050 */
int Attitude_HasSensor(void);

#endif /* ATTITUDE_H */
