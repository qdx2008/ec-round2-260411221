/**
 * @file    bsp_gpio.h
 * @brief   板载 LED 与按键（PC13 / PB12）
 *
 * 说明：这两个引脚当前未在 .ioc 中配置，由本文件在代码里初始化，
 * 便于 T0 自检先行验证；后续在 CubeMX 中补上配置也不会冲突。
 */
#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include <stdint.h>

/** 初始化 LED（PC13 推挽输出）与按键（PB12 上拉输入） */
void BSP_GPIO_Init(void);

/** LED 控制，on = 1 点亮（板载 LED 为低电平点亮） */
void BSP_LED_Set(uint8_t on);

/** LED 翻转 */
void BSP_LED_Toggle(void);

/**
 * @brief 按键事件（带 20 ms 消抖）
 * @return 1 = 检测到一次"按下"事件，0 = 无事件
 *
 * 非阻塞，需在主循环中反复调用。
 */
uint8_t BSP_KEY_Pressed(void);

#endif /* BSP_GPIO_H */
