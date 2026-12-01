/**
 * @file    bsp_pwm.c
 * @brief   舵机 PWM 输出板级封装实现
 */
#include "bsp_pwm.h"
#include "tim.h"   /* TIM_HandleTypeDef htim3 的 extern 声明在这里（CubeMX 生成） */

/*
 * TIM3 时基：72 MHz / (PSC+1=72) = 1 MHz
 * 即 1 个计数 = 1 µs，因此 CCR 的数值可以直接当微秒用。
 * 若后续修改 PSC/ARR，这里必须同步改（换算系数集中在 BSP_PWM_1US_IN_COUNTS）。
 */
#define BSP_PWM_1US_IN_COUNTS   (1u)

static const uint32_t s_channel[BSP_PWM_NUM] =
{
    TIM_CHANNEL_1,
    TIM_CHANNEL_2,
    TIM_CHANNEL_3,
    TIM_CHANNEL_4
};

static uint16_t s_pulse_us[BSP_PWM_NUM];

void BSP_PWM_Init(void)
{
    for (uint32_t i = 0; i < (uint32_t)BSP_PWM_NUM; i++)
    {
        (void)HAL_TIM_PWM_Start(&htim3, s_channel[i]);
        s_pulse_us[i] = 0u;
    }
}

void BSP_PWM_SetPulseUs(bsp_pwm_ch_t ch, uint16_t pulse_us)
{
    if (ch >= BSP_PWM_NUM)
    {
        return;
    }

    s_pulse_us[ch] = pulse_us;
    __HAL_TIM_SET_COMPARE(&htim3, s_channel[ch],
                          (uint32_t)pulse_us * BSP_PWM_1US_IN_COUNTS);
}

uint16_t BSP_PWM_GetPulseUs(bsp_pwm_ch_t ch)
{
    if (ch >= BSP_PWM_NUM)
    {
        return 0u;
    }

    return s_pulse_us[ch];
}
