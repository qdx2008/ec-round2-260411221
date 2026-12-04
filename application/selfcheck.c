/**
 * @file    selfcheck.c
 * @brief   板级自检实现（任务书 T0）
 */
#include "selfcheck.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"

#include "main.h"

#include <stdio.h>

#define PROJECT_NAME        "ec-round2-260411221"
#define MCU_NAME            "STM32F103C8T6"
#define LED_BLINK_HALF_MS   (500u)   /* 500 ms 翻转一次 = 1 Hz 闪烁 */

/* LED 工作模式 */
typedef enum
{
    LED_MODE_BLINK = 0,
    LED_MODE_ON
} led_mode_t;

static char       s_reset_reason[48];
static led_mode_t s_led_mode;
static uint32_t   s_led_tick;
static uint8_t    s_fast_blink;   /* 1 = 快闪（表示 MPU 未检测到） */

/**
 * @brief 读取并记录复位原因
 *
 * 必须在任何代码清除 RCC_CSR 的复位标志之前调用，否则读到的全是 0。
 */
void SelfCheck_Init(void)
{
    s_led_mode = LED_MODE_BLINK;
    s_led_tick = HAL_GetTick();

    if (__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "LPWRRST(低功耗)");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "WWDGRST(窗口看门狗)");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "IWDGRST(独立看门狗)");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "SFTRST(软件复位)");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "PORRST(上电复位)");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST))
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "PINRST(外部复位)");
    }
    else
    {
        (void)snprintf(s_reset_reason, sizeof(s_reset_reason), "未知");
    }

    /* 记录完毕后再清除标志，供下次上电判断 */
    __HAL_RCC_CLEAR_RESET_FLAGS();
}

void SelfCheck_PrintBootInfo(void)
{
    const uint32_t sysclk = HAL_RCC_GetSysClockFreq();

    BSP_LOG("\r\n");
    BSP_LOG("========================================\r\n");
    BSP_LOG(" 工程名  : %s\r\n", PROJECT_NAME);
    BSP_LOG(" 主控    : %s\r\n", MCU_NAME);
    BSP_LOG(" 编译时间: %s %s\r\n", __DATE__, __TIME__);
    BSP_LOG(" SYSCLK  : %lu Hz (%lu MHz)\r\n",
            (unsigned long)sysclk, (unsigned long)(sysclk / 1000000u));
    BSP_LOG(" HCLK    : %lu MHz\r\n", (unsigned long)(HAL_RCC_GetHCLKFreq() / 1000000u));
    BSP_LOG(" PCLK1   : %lu MHz\r\n", (unsigned long)(HAL_RCC_GetPCLK1Freq() / 1000000u));
    BSP_LOG(" PCLK2   : %lu MHz\r\n", (unsigned long)(HAL_RCC_GetPCLK2Freq() / 1000000u));
    BSP_LOG(" 复位原因: %s\r\n", s_reset_reason);
    BSP_LOG("========================================\r\n");
    BSP_LOG(" 自检完成，按键切换 LED：闪烁 <-> 常亮\r\n");
}

void SelfCheck_SetLedFast(int fast)
{
    s_fast_blink = (fast != 0) ? 1u : 0u;
}

void SelfCheck_Task(void)
{
    const uint32_t now = HAL_GetTick();

    /* 按键：翻转 LED 模式（仅影响 LED，不影响演示流程） */
    if (BSP_KEY_Pressed() != 0u)
    {
        if (s_led_mode == LED_MODE_BLINK)
        {
            s_led_mode = LED_MODE_ON;
            BSP_LED_Set(1u);
            BSP_LOG("[KEY] LED 常亮\r\n");
        }
        else
        {
            s_led_mode = LED_MODE_BLINK;
            s_led_tick = now;
            BSP_LOG("[KEY] LED 1Hz 闪烁\r\n");
        }
    }

    /* LED 1 Hz 闪烁 */
    const uint32_t led_half = (s_fast_blink != 0u) ? 100u : LED_BLINK_HALF_MS;
    if ((s_led_mode == LED_MODE_BLINK) && ((now - s_led_tick) >= led_half))
    {
        s_led_tick = now;
        BSP_LED_Toggle();
    }
}
