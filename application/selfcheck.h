/**
 * @file    selfcheck.h
 * @brief   板级自检（任务书 T0）
 *
 * 开机后通过 USART1 打印：工程名、系统时钟、复位原因；
 * 同时驱动 LED 以 1 Hz 闪烁，按键可翻转 LED 状态。
 */
#ifndef SELFCHECK_H
#define SELFCHECK_H

#include <stdint.h>

/** 上电尽早调用：在复位标志被清除前记录复位原因 */
void SelfCheck_Init(void);

/** 打印开机自检信息（USART1，115200） */
void SelfCheck_PrintBootInfo(void);

/**
 * @brief 主循环调用：处理 LED 1 Hz 闪烁与按键翻转
 *
 * 注意：演示流程已改为回零后自动开始，不再依赖按键；
 * 按键仍可切换 LED 的闪烁/常亮状态。
 */
void SelfCheck_Task(void);

/** 让 LED 快闪（用于提示 MPU 未检测到） */
void SelfCheck_SetLedFast(int fast);

#endif /* SELFCHECK_H */
