/**
 * @file    homing.h
 * @brief   上电回零流程（任务书 T3）
 *
 * 上电后四轴以较慢速度回到机械零位（servo_config.h 中的 SERVO_ZERO_DEG），
 * 期间置位 status 的 bit1（正在回零），到位后清除并打印日志。
 */
#ifndef HOMING_H
#define HOMING_H

/** 初始化回零模块（不启动） */
void Homing_Init(void);

/** 启动回零流程（上电时自动调用一次） */
void Homing_Start(void);

/** 主循环调用：轮询回零是否完成 */
void Homing_Task(void);

/** 1 = 正在回零 */
int Homing_IsRunning(void);

/** 1 = 上电后已完成过一次回零 */
int Homing_IsHomed(void);

#endif /* HOMING_H */
