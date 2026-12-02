/**
 * @file    crc8.h
 * @brief   CRC8 校验（任务书附件一第 7 节：多项式 0x07，初值 0x00，不反射，输出不异或）
 */
#ifndef CRC8_H
#define CRC8_H

#include <stdint.h>

/**
 * @brief 计算 CRC8
 * @param buf 数据首地址
 * @param len 字节数
 * @return CRC8 结果
 */
uint8_t crc8(const uint8_t *buf, uint32_t len);

#endif /* CRC8_H */
