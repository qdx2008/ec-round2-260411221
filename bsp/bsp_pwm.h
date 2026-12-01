/**
 * @file    bsp_pwm.h
 * @brief   舵机 PWM 输出板级封装（TIM3 CH1~CH4，50 Hz）
 *
 * 对应任务书 2.3 建议结构中的 bsp/ 层：只负责"把某个通道输出某个脉宽"，
 * 不关心角度、限位、插补等业务逻辑。
 */
#ifndef BSP_PWM_H
#define BSP_PWM_H

#include <stdint.h>

/* 四路 PWM 通道，顺序与机械臂关节一致 */
typedef enum
{
    BSP_PWM_BASE = 0,   /*!< 底座旋转  TIM3_CH1 / PA6 */
    BSP_PWM_SHOULDER,   /*!< 肩关节    TIM3_CH2 / PA7 */
    BSP_PWM_ELBOW,      /*!< 肘关节    TIM3_CH3 / PB0 */
    BSP_PWM_GRIPPER,    /*!< 夹爪      TIM3_CH4 / PB1 */
    BSP_PWM_NUM
} bsp_pwm_ch_t;

/** 启动四路 PWM 输出（上电后调用一次） */
void BSP_PWM_Init(void);

/** 设置指定通道的高电平脉宽，单位微秒 */
void BSP_PWM_SetPulseUs(bsp_pwm_ch_t ch, uint16_t pulse_us);

/** 读取最近一次设置的脉宽，单位微秒 */
uint16_t BSP_PWM_GetPulseUs(bsp_pwm_ch_t ch);

#endif /* BSP_PWM_H */
