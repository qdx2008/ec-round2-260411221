/**
 * @file    interp.h
 * @brief   多轴同步插补（任务书 T2）
 *
 * 特性：
 *  - 归一化梯形速度规划，四轴同起同停
 *  - 相邻两拍角度增量连续，无阶跃
 *  - 1 ms 节拍调用 Interp_Tick1ms()，即 1000 Hz 插补（要求 >= 200 Hz）
 */
#ifndef INTERP_H
#define INTERP_H

#include <stdint.h>

#define INTERP_AXES   (4)

/** 初始化插补器（上电调用一次，放在 Servo_Init 之后） */
void Interp_Init(void);

/**
 * @brief 四轴同时运动到目标角度
 * @param target_deg 目标角度数组，长度 INTERP_AXES，超软限位自动钳位
 * @return 0 成功
 *
 * 速度/加速度按 servo_config.h 的限制自动计算总时长，各轴按位移比例缩放，
 * 保证同时到达。
 */
int Interp_MoveTo(const int16_t target_deg[INTERP_AXES]);

/**
 * @brief 同 Interp_MoveTo，但可指定最小运动时长
 * @param min_duration_ms 最小时长（毫秒）；回零等需要慢速的场合使用
 */
int Interp_MoveToEx(const int16_t target_deg[INTERP_AXES], uint16_t min_duration_ms);

/** 是否仍在运动中，1 = 运动中 */
int Interp_IsBusy(void);

/** 中止当前运动（保持当前姿态），用于故障安全态 */
void Interp_Abort(void);

/**
 * @brief 插补节拍，必须在 1 ms 中断中调用
 *
 * 当前挂在 SysTick 的 1 ms 中断里（stm32f1xx_it.c 的 USER CODE 区），
 * 满足任务书 1.3 "至少 1 个 1 ms 定时器作为控制节拍"。
 */
void Interp_Tick1ms(void);

#endif /* INTERP_H */
