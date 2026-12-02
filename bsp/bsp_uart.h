/**
 * @file    bsp_uart.h
 * @brief   调试串口（USART1，PA9/PA10，115200 8N1）
 */
#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>

/** 串口底层无需额外初始化（CubeMX 已生成 MX_USART1_UART_Init） */
void BSP_UART_Init(void);

/** 发送指定长度的原始数据 */
void BSP_UART_Write(const char *data, uint32_t len);

/**
 * @brief 非阻塞读取一个字节（轮询，不等待）
 * @return 1 = 读到；0 = 当前无数据
 */
int BSP_UART_ReadByte(uint8_t *out);

/**
 * @brief 格式化打印（等价于 printf，输出到 USART1）
 *
 * 不使用 printf 重定向，避免与 newlib 的 _write 冲突；
 * 内部用 vsnprintf 组包后整包发送，单次最多 BSP_LOG_BUF_SIZE-1 字节。
 */
void BSP_LOG(const char *fmt, ...);

#endif /* BSP_UART_H */
