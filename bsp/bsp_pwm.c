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
#define BSP_PWM_IDLE_MS         (60000u)   /* 空闲多久后卸力 */

static const uint32_t s_channel[BSP_PWM_NUM] =
{
    TIM_CHANNEL_1,
    TIM_CHANNEL_2,
    TIM_CHANNEL_3,
    TIM_CHANNEL_4
};

static uint16_t s_pulse_us[BSP_PWM_NUM];
static uint8_t  s_enabled;
static uint32_t s_last_update_ms;

void BSP_PWM_Init(void)
{
    /*
     * 使能自动重载预装载（ARPE）与四路比较寄存器预装载（OCxPE）。
     *
     * 插补每 1 ms 更新一次 CCR，而 PWM 周期是 20 ms。若不使能预装载，
     * 在周期中途写 CCR 会让当前周期产生一个宽度异常的脉冲（毛刺），
     * 舵机因此抖动、发嗡嗡声。使能后新 CCR 只在下一个更新事件生效，
     * 输出始终是干净的 50 Hz。
     */
    __HAL_TIM_ENABLE_OCxPRELOAD(&htim3, TIM_CHANNEL_1);
    __HAL_TIM_ENABLE_OCxPRELOAD(&htim3, TIM_CHANNEL_2);
    __HAL_TIM_ENABLE_OCxPRELOAD(&htim3, TIM_CHANNEL_3);
    __HAL_TIM_ENABLE_OCxPRELOAD(&htim3, TIM_CHANNEL_4);
    htim3.Instance->CR1 |= TIM_CR1_ARPE;

    /* 上电不立即输出：等第一次设定脉宽时再启动，
     * 避免上电瞬间把舵机猛推到某个位置（可能顶住结构）。 */
    for (uint32_t i = 0; i < (uint32_t)BSP_PWM_NUM; i++)
    {
        s_pulse_us[i] = 0u;
    }

    s_enabled        = 0u;
    s_last_update_ms = HAL_GetTick();
}

static void pwm_start_all(void)
{
    for (uint32_t i = 0; i < (uint32_t)BSP_PWM_NUM; i++)
    {
        (void)HAL_TIM_PWM_Start(&htim3, s_channel[i]);
    }
    s_enabled = 1u;
}

static void pwm_stop_all(void)
{
    for (uint32_t i = 0; i < (uint32_t)BSP_PWM_NUM; i++)
    {
        (void)HAL_TIM_PWM_Stop(&htim3, s_channel[i]);
    }
    s_enabled = 0u;
}

void BSP_PWM_SetPulseUs(bsp_pwm_ch_t ch, uint16_t pulse_us)
{
    if (ch >= BSP_PWM_NUM)
    {
        return;
    }

    if (s_enabled == 0u)
    {
        pwm_start_all();
    }

    s_pulse_us[ch] = pulse_us;
    s_last_update_ms = HAL_GetTick();

    __HAL_TIM_SET_COMPARE(&htim3, s_channel[ch],
                          (uint32_t)pulse_us * BSP_PWM_1US_IN_COUNTS);
}

void BSP_PWM_IdleTask(void)
{
    if ((s_enabled != 0u) && ((HAL_GetTick() - s_last_update_ms) >= BSP_PWM_IDLE_MS))
    {
        pwm_stop_all();
    }
}

int BSP_PWM_IsEnabled(void)
{
    return (int)s_enabled;
}

uint16_t BSP_PWM_GetPulseUs(bsp_pwm_ch_t ch)
{
    if (ch >= BSP_PWM_NUM)
    {
        return 0u;
    }

    return s_pulse_us[ch];
}
