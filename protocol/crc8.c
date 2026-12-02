/**
 * @file    crc8.c
 * @brief   CRC8 实现（与任务书附件一给出的参考实现逐字一致）
 */
#include "crc8.h"

uint8_t crc8(const uint8_t *buf, uint32_t len)
{
    uint8_t crc = 0x00u;

    while (len--)
    {
        crc ^= *buf++;
        for (int i = 0; i < 8; i++)
        {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
        }
    }

    return crc;
}
