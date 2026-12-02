/**
 * @file    link.h
 * @brief   上位机链路层（任务书 T5a）
 *
 * 职责：
 *   - 按 20~50 Hz 上报 0x10 状态帧
 *   - 解析并执行上位机指令（0x20 目标角 / 0x21 模式 / 0x22 急停 / 0x23 心跳 / 0x24 版本）
 *   - 3 秒收不到目标角或心跳 -> 置位 bit5（指令超时），保持当前姿态
 *
 * 传输层可插拔：通过 Link_Init() 传入发送函数。
 *   - 现在：传 BSP_UART_Write 的包装（用 CH340 就能测）
 *   - 以后：传 USB CDC 的发送函数（任务书要求的 T5a 正式形态）
 */
#ifndef LINK_H
#define LINK_H

#include <stdint.h>

/** 发送函数原型：把一段字节交给传输层 */
typedef void (*link_send_fn)(const uint8_t *data, uint32_t len);

/**
 * @brief 初始化链路层
 * @param send 传输层发送函数（不能为 NULL）
 */
void Link_Init(link_send_fn send);

/** 主循环调用：负责周期上报、心跳、超时检测 */
void Link_Task(void);

/**
 * @brief 收到一帧完整数据时的回调（由传输层解析器调用）
 */
void Link_OnFrame(uint8_t type, const uint8_t *payload, uint8_t len);

/** 同步自动/手动模式到状态位（由主流程调用） */
void Link_SetAutoMode(uint8_t auto_mode);

/** 1 = 处于指令超时状态 */
int Link_IsTimeout(void);

#endif /* LINK_H */
