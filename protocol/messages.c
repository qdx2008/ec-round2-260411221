/**
 * @file    messages.c
 * @brief   协议消息编解码实现
 *
 * 所有多字节字段按任务书要求使用小端（低字节在前）。
 */
#include "messages.h"
#include <stddef.h>

/* ---------- 小端读写 ---------- */

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void put_i16(uint8_t *p, int16_t v)
{
    put_u16(p, (uint16_t)v);
}

static int16_t get_i16(const uint8_t *p)
{
    return (int16_t)get_u16(p);
}

/* ---------- 0x10 状态上报 ---------- */

void Msg_BuildStatus(const msg_status_t *s, uint8_t out[MSG_STATUS_LEN])
{
    if ((s == NULL) || (out == NULL))
    {
        return;
    }

    uint32_t i = 0u;

    /* 偏移 0~7：四轴实际角度 */
    for (int k = 0; k < 4; k++)
    {
        put_i16(&out[i], s->q_act[k]);
        i += 2u;
    }

    /* 偏移 8~15：四轴目标角度 */
    for (int k = 0; k < 4; k++)
    {
        put_i16(&out[i], s->q_tgt[k]);
        i += 2u;
    }

    /* 偏移 16~17：实测俯仰角 */
    put_i16(&out[i], s->pitch);
    i += 2u;

    /* 偏移 18：状态位 */
    out[i] = s->status;
}

/* ---------- 0x20 目标角度 ---------- */

int Msg_ParseTarget(const uint8_t *payload, uint8_t len, msg_target_t *out)
{
    if ((payload == NULL) || (out == NULL) || (len != MSG_TARGET_LEN))
    {
        return -1;
    }

    for (int k = 0; k < 4; k++)
    {
        out->q_tgt[k] = get_i16(&payload[k * 2]);
    }

    out->duration_ms = get_u16(&payload[8]);
    out->profile     = payload[10];

    return 0;
}

/* ---------- 0x21 模式切换 ---------- */

int Msg_ParseMode(const uint8_t *payload, uint8_t len, uint8_t *mode)
{
    if ((payload == NULL) || (mode == NULL) || (len != 1u))
    {
        return -1;
    }

    *mode = payload[0];
    return 0;
}

/* ---------- 0x22 急停 ---------- */

int Msg_ParseEstop(const uint8_t *payload, uint8_t len, uint8_t *estop)
{
    if ((payload == NULL) || (estop == NULL) || (len != 1u))
    {
        return -1;
    }

    *estop = payload[0];
    return 0;
}

/* ---------- 0x23 心跳 ---------- */

int Msg_ParseHeartbeat(const uint8_t *payload, uint8_t len, uint8_t *seq)
{
    if ((payload == NULL) || (seq == NULL) || (len != 1u))
    {
        return -1;
    }

    *seq = payload[0];
    return 0;
}

/* ---------- 0x24 版本 ---------- */

void Msg_BuildVersion(uint8_t major, uint8_t minor, uint8_t out[2])
{
    if (out == NULL)
    {
        return;
    }

    out[0] = major;
    out[1] = minor;
}
