/**
 * @file    frame.h
 * @brief   帧编解码（任务书附件一第 2 节）
 *
 * 帧结构： 0xA5 | 类型(1) | 载荷长度 N(1) | 载荷(N) | CRC8(1)
 *  - 长度字段只算载荷字节数，不含帧头/类型/CRC
 *  - CRC 覆盖第 0 字节到第 3+N-1 字节
 *  - 多字节字段一律小端
 */
#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

#define FRAME_HEAD          (0xA5u)
#define FRAME_MAX_PAYLOAD   (32u)
#define FRAME_OVERHEAD      (4u)                                   /* 头+类型+长度+CRC */
#define FRAME_MAX_SIZE      (3u + FRAME_MAX_PAYLOAD + 1u)

/** 解析到一帧完整数据后的回调 */
typedef void (*frame_handler_t)(uint8_t type, const uint8_t *payload, uint8_t len);

/**
 * @brief 组一帧
 * @param type     消息类型
 * @param payload  载荷（可为 NULL，当 len=0）
 * @param len      载荷长度
 * @param out      输出缓冲区
 * @param out_size 输出缓冲区容量
 * @return 帧总长度；0 表示失败（缓冲区不足或长度超限）
 */
uint32_t Frame_Encode(uint8_t type, const uint8_t *payload, uint8_t len,
                      uint8_t *out, uint32_t out_size);

/** 复位解析状态机 */
void Frame_ParserReset(void);

/**
 * @brief 逐字节喂入解析器（适合 CDC 的字节流）
 * @param byte    收到的字节
 * @param handler 解析出完整且 CRC 正确的帧时调用
 *
 * 容错：收到非法长度、CRC 错误时丢弃该帧并重新找帧头，不阻塞、不缓存。
 */
void Frame_ParserPush(uint8_t byte, frame_handler_t handler);

#endif /* FRAME_H */
