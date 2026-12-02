/**
 * @file    bsp_uart.c
 * @brief   调试串口实现（基于 CubeMX 生成的 huart1）
 */
#include "bsp_uart.h"
#include "usart.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#define BSP_LOG_BUF_SIZE   (160u)
#define BSP_UART_TIMEOUT_MS (50u)

void BSP_UART_Init(void)
{
    /* USART1 已由 CubeMX 的 MX_USART1_UART_Init() 初始化，这里无须重复配置 */
}

void BSP_UART_Write(const char *data, uint32_t len)
{
    if ((data == NULL) || (len == 0u))
    {
        return;
    }

    (void)HAL_UART_Transmit(&huart1, (const uint8_t *)data, (uint16_t)len, BSP_UART_TIMEOUT_MS);
}

int BSP_UART_ReadByte(uint8_t *out)
{
    if (out == NULL)
    {
        return 0;
    }

    /* 超时 0 = 纯轮询，不阻塞 */
    if (HAL_UART_Receive(&huart1, out, 1u, 0u) == HAL_OK)
    {
        return 1;
    }

    return 0;
}

void BSP_LOG(const char *fmt, ...)
{
    static char buf[BSP_LOG_BUF_SIZE];
    va_list args;

    if (fmt == NULL)
    {
        return;
    }

    va_start(args, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (n <= 0)
    {
        return;
    }

    uint32_t len = (uint32_t)n;
    if (len >= sizeof(buf))
    {
        len = sizeof(buf) - 1u;
    }

    BSP_UART_Write(buf, len);
}
