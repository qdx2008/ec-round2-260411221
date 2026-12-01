/**
 * @file    bsp_gpio.c
 * @brief   板载 LED 与按键实现
 */
#include "bsp_gpio.h"
#include "main.h"

#define BSP_LED_PIN       GPIO_PIN_13
#define BSP_LED_PORT      GPIOC
#define BSP_KEY_PIN       GPIO_PIN_12
#define BSP_KEY_PORT      GPIOB

#define KEY_DEBOUNCE_MS   (20u)

static uint8_t  s_key_last_raw  = 0u;   /* 上一次的原始电平 */
static uint8_t  s_key_stable    = 0u;   /* 消抖后的稳定电平 */
static uint32_t s_key_change_ms = 0u;   /* 电平开始变化的时间 */

void BSP_GPIO_Init(void)
{
    GPIO_InitTypeDef init = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* LED：推挽输出，初始熄灭（PC13 高电平 = 灭） */
    HAL_GPIO_WritePin(BSP_LED_PORT, BSP_LED_PIN, GPIO_PIN_SET);
    init.Pin   = BSP_LED_PIN;
    init.Mode  = GPIO_MODE_OUTPUT_PP;
    init.Pull  = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BSP_LED_PORT, &init);

    /* 按键：上拉输入，按下为低电平 */
    init.Pin  = BSP_KEY_PIN;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BSP_KEY_PORT, &init);

    s_key_last_raw  = (HAL_GPIO_ReadPin(BSP_KEY_PORT, BSP_KEY_PIN) == GPIO_PIN_SET) ? 1u : 0u;
    s_key_stable    = s_key_last_raw;
    s_key_change_ms = HAL_GetTick();
}

void BSP_LED_Set(uint8_t on)
{
    HAL_GPIO_WritePin(BSP_LED_PORT, BSP_LED_PIN, (on != 0u) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

void BSP_LED_Toggle(void)
{
    HAL_GPIO_TogglePin(BSP_LED_PORT, BSP_LED_PIN);
}

uint8_t BSP_KEY_Pressed(void)
{
    const uint32_t now = HAL_GetTick();
    const uint8_t  raw = (HAL_GPIO_ReadPin(BSP_KEY_PORT, BSP_KEY_PIN) == GPIO_PIN_SET) ? 1u : 0u;

    if (raw != s_key_last_raw)
    {
        s_key_last_raw  = raw;
        s_key_change_ms = now;
        return 0u;
    }

    /* 电平稳定超过消抖时间才认为有效 */
    if ((raw != s_key_stable) && ((now - s_key_change_ms) >= KEY_DEBOUNCE_MS))
    {
        s_key_stable = raw;
        /* 上拉输入：0 表示按下 */
        return (raw == 0u) ? 1u : 0u;
    }

    return 0u;
}
