/**
 * @file    sys_status.h
 * @brief   系统状态位（对应《任务书 附件一》4.1 status 字节定义）
 *
 * bit0 自动/手动  bit1 正在回零  bit2 故障态
 * bit3 正在运动    bit4 I2C 失效  bit5 指令超时  bit6~7 保留（填 0）
 */
#ifndef SYS_STATUS_H
#define SYS_STATUS_H

#include <stdint.h>

#define SYS_STAT_AUTO         (1u << 0)   /*!< 1 = 自动模式，0 = 手动 */
#define SYS_STAT_HOMING       (1u << 1)   /*!< 正在回零 */
#define SYS_STAT_FAULT        (1u << 2)   /*!< 故障态 */
#define SYS_STAT_MOVING       (1u << 3)   /*!< 正在运动 */
#define SYS_STAT_I2C_FAULT    (1u << 4)   /*!< I2C 传感器失效 */
#define SYS_STAT_CMD_TIMEOUT  (1u << 5)   /*!< 指令超时 */

void SysStatus_Init(void);

void SysStatus_SetAutoMode(int on);
void SysStatus_SetHoming(int on);
void SysStatus_SetFault(int on);
void SysStatus_SetMoving(int on);
void SysStatus_SetI2cFault(int on);
void SysStatus_SetCmdTimeout(int on);

/** 取当前状态字节，直接用于 0x10 状态上报帧 */
uint8_t SysStatus_GetByte(void);

/**
 * @brief 记录一次"目标超限被钳位"事件
 *
 * 协议 status 的 bit6~7 为保留位（填 0），因此钳位事件不计入状态字节，
 * 单独计数并在调试串口打印，详见设计说明。
 */
void     SysStatus_NoteLimitClamp(void);
uint32_t SysStatus_GetLimitClampCount(void);

#endif /* SYS_STATUS_H */
