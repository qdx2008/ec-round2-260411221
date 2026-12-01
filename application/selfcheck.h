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
 * @return 1 = 本次调用检测到一次按键"按下"事件；0 = 无
 *
 * 返回值供主循环切换"演示/待机"状态使用，避免重复消费按键事件。
 */
uint8_t SelfCheck_Task(void);

#endif /* SELFCHECK_H */
