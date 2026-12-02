/**
 * @file    frame.c
 * @brief   帧编解码实现
 */
#include "frame.h"
#include "crc8.h"
#include <stddef.h>

/* 解析状态机 */
typedef enum
{
    FRAME_ST_WAIT_HEAD = 0,
    FRAME_ST_WAIT_TYPE,
    FRAME_ST_WAIT_LEN,
    FRAME_ST_PAYLOAD,
    FRAME_ST_WAIT_CRC
} frame_state_t;

static frame_state_t s_state;
static uint8_t       s_type;
static uint8_t       s_len;
static uint8_t       s_idx;
static uint8_t       s_payload[FRAME_MAX_PAYLOAD];
static uint8_t       s_crc;

uint32_t Frame_Encode(uint8_t type, const uint8_t *payload, uint8_t len,
                      uint8_t *out, uint32_t out_size)
{
    const uint32_t total = 3u + (uint32_t)len + 1u;

    if ((out == NULL) || (len > FRAME_MAX_PAYLOAD) || (out_size < total))
    {
        return 0u;
    }

    if ((payload == NULL) && (len != 0u))
    {
        return 0u;
    }

    out[0] = FRAME_HEAD;
    out[1] = type;
    out[2] = len;

    for (uint8_t i = 0u; i < len; i++)
    {
        out[3u + i] = payload[i];
    }

    out[3u + len] = crc8(out, 3u + (uint32_t)len);

    return total;
}

void Frame_ParserReset(void)
{
    s_state = FRAME_ST_WAIT_HEAD;
    s_type  = 0u;
    s_len   = 0u;
    s_idx   = 0u;
    s_crc   = 0u;
}

void Frame_ParserPush(uint8_t byte, frame_handler_t handler)
{
    switch (s_state)
    {
    case FRAME_ST_WAIT_HEAD:
        if (byte == FRAME_HEAD)
        {
            s_state = FRAME_ST_WAIT_TYPE;
        }
        break;

    case FRAME_ST_WAIT_TYPE:
        s_type  = byte;
        s_state = FRAME_ST_WAIT_LEN;
        break;

    case FRAME_ST_WAIT_LEN:
        if (byte > FRAME_MAX_PAYLOAD)
        {
            /* 长度非法：丢弃，重新找帧头 */
            Frame_ParserReset();
            break;
        }
        s_len   = byte;
        s_idx   = 0u;
        s_state = (s_len == 0u) ? FRAME_ST_WAIT_CRC : FRAME_ST_PAYLOAD;
        break;

    case FRAME_ST_PAYLOAD:
        s_payload[s_idx++] = byte;
        if (s_idx >= s_len)
        {
            s_state = FRAME_ST_WAIT_CRC;
        }
        break;

    case FRAME_ST_WAIT_CRC:
    {
        /* 用收到的字节重新组帧头部分算 CRC，避免维护增量状态 */
        uint8_t  buf[3u + FRAME_MAX_PAYLOAD];
        uint32_t n = 0u;

        buf[n++] = FRAME_HEAD;
        buf[n++] = s_type;
        buf[n++] = s_len;
        for (uint8_t i = 0u; i < s_len; i++)
        {
            buf[n++] = s_payload[i];
        }

        s_crc = crc8(buf, n);

        if (s_crc == byte)
        {
            if ((handler != NULL) && (s_len > 0u))
            {
                handler(s_type, s_payload, s_len);
            }
            else if ((handler != NULL) && (s_len == 0u))
            {
                handler(s_type, NULL, 0u);
            }
        }

        Frame_ParserReset();
        break;
    }

    default:
        Frame_ParserReset();
        break;
    }
}
