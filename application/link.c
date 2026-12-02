/**
 * @file    link.c
 * @brief   上位机链路层实现
 */
#include "link.h"
#include "frame.h"
#include "messages.h"
#include "crc8.h"

#include "servo.h"
#include "interp.h"
#include "sys_status.h"
#include "mpu6050.h"

#include "main.h"

#include <stddef.h>

#define LINK_STATUS_PERIOD_MS   (40u)     /* 25 Hz 上报（要求 20~50 Hz） */
#define LINK_HEARTBEAT_MS       (1000u)   /* 1 Hz 心跳 */
#define LINK_TIMEOUT_MS         (3000u)   /* 3 秒无指令 -> 超时（任务书 6 节） */
#define LINK_VERSION_MAJOR      (0x01u)
#define LINK_VERSION_MINOR      (0x00u)

#define LINK_AXES               (4)

static link_send_fn s_send;
static uint32_t     s_last_status_ms;
static uint32_t     s_last_heartbeat_ms;
static uint32_t     s_last_cmd_ms;
static uint8_t      s_hb_seq;
static uint8_t      s_timeout;
static uint8_t      s_connected;   /* 收到第一帧后才开始上报，避免占用串口 */

static int16_t servo_deg_to_cdeg(int16_t deg)
{
    return (int16_t)(deg * 10);
}

/** 组帧并交给传输层发送 */
static void send_frame(uint8_t type, const uint8_t *payload, uint8_t len)
{
    uint8_t  buf[FRAME_MAX_SIZE];
    uint32_t n;

    if (s_send == NULL)
    {
        return;
    }

    n = Frame_Encode(type, payload, len, buf, sizeof(buf));
    if (n > 0u)
    {
        s_send(buf, n);
    }
}

void Link_Init(link_send_fn send)
{
    s_send             = send;
    s_last_status_ms   = HAL_GetTick();
    s_last_heartbeat_ms = s_last_status_ms;
    s_last_cmd_ms      = s_last_status_ms;
    s_hb_seq           = 0u;
    s_timeout          = 0u;
    s_connected        = 0u;

    Frame_ParserReset();
}

void Link_SetAutoMode(uint8_t auto_mode)
{
    SysStatus_SetAutoMode((auto_mode != 0u) ? 1 : 0);
}

int Link_IsTimeout(void)
{
    return (int)s_timeout;
}

/** 上报 0x10 状态帧 */
static void send_status(void)
{
    msg_status_t st;

    for (int i = 0; i < LINK_AXES; i++)
    {
        st.q_act[i] = servo_deg_to_cdeg(Servo_GetAngle((servo_axis_t)i));
        st.q_tgt[i] = servo_deg_to_cdeg(Servo_GetAngle((servo_axis_t)i));
    }

    /* 实测俯仰角：无传感器时按协议填 0 */
    if (MPU6050_IsPresent() != 0)
    {
        const float p = MPU6050_GetLast()->pitch_deg;
        st.pitch = (int16_t)((p >= 0.0f) ? (p * 10.0f + 0.5f) : (p * 10.0f - 0.5f));
    }
    else
    {
        st.pitch = 0;
    }

    st.status = SysStatus_GetByte();

    uint8_t payload[MSG_STATUS_LEN];
    Msg_BuildStatus(&st, payload);
    send_frame(MSG_TYPE_STATUS, payload, MSG_STATUS_LEN);
}

/** 上报 0x23 心跳（序号自增，收到后原样回发） */
static void send_heartbeat(uint8_t seq)
{
    send_frame(MSG_TYPE_HEARTBEAT, &seq, 1u);
}

/** 处理 0x20 目标角度 */
static void handle_target(const uint8_t *payload, uint8_t len)
{
    msg_target_t tg;

    if (Msg_ParseTarget(payload, len, &tg) != 0)
    {
        return;
    }

    s_last_cmd_ms = HAL_GetTick();

    if (s_timeout != 0u)
    {
        s_timeout = 0u;
        SysStatus_SetCmdTimeout(0);
    }

    /* 上位机下发的是 0.1°，转成整度交给插补器；
     * 运动时长 duration_ms 暂不参与规划（插补器按速度上限自动定时长）。 */
    int16_t target[LINK_AXES];
    for (int i = 0; i < LINK_AXES; i++)
    {
        target[i] = (int16_t)(tg.q_tgt[i] / 10);
    }

    (void)Interp_MoveTo(target);
}

/** 处理 0x21 模式切换 */
static void handle_mode(const uint8_t *payload, uint8_t len)
{
    uint8_t mode = 0u;

    if (Msg_ParseMode(payload, len, &mode) != 0)
    {
        return;
    }

    s_last_cmd_ms = HAL_GetTick();

    switch (mode)
    {
    case MSG_MODE_MANUAL:
        Link_SetAutoMode(0u);
        break;

    case MSG_MODE_AUTO:
        Link_SetAutoMode(1u);
        break;

    case MSG_MODE_HOMING:
        /* 由主流程处理回零请求：这里只置位，具体动作见 main */
        break;

    case MSG_MODE_CLEAR_FAULT:
        SysStatus_SetFault(0);
        SysStatus_SetI2cFault(0);
        break;

    default:
        break;
    }
}

/** 处理 0x22 急停 */
static void handle_estop(const uint8_t *payload, uint8_t len)
{
    uint8_t estop = 0u;

    if (Msg_ParseEstop(payload, len, &estop) != 0)
    {
        return;
    }

    if (estop == 1u)
    {
        /* 立即停止输出并进入故障态；仅 0x21 填 3 可复位 */
        Interp_Abort();
        SysStatus_SetFault(1);
    }
}

/** 处理 0x24 版本查询：回 0x24 应答 */
static void handle_version(void)
{
    uint8_t payload[2];

    Msg_BuildVersion(LINK_VERSION_MAJOR, LINK_VERSION_MINOR, payload);
    send_frame(MSG_TYPE_VERSION, payload, 2u);
}

void Link_OnFrame(uint8_t type, const uint8_t *payload, uint8_t len)
{
    /* 收到任何一帧都视为上位机已连接，开始周期上报 */
    s_connected = 1u;

    switch (type)
    {
    case MSG_TYPE_TARGET:
        handle_target(payload, len);
        break;

    case MSG_TYPE_MODE:
        handle_mode(payload, len);
        break;

    case MSG_TYPE_ESTOP:
        handle_estop(payload, len);
        break;

    case MSG_TYPE_HEARTBEAT:
        s_last_cmd_ms = HAL_GetTick();
        if ((payload != NULL) && (len == 1u))
        {
            send_heartbeat(payload[0]);   /* 原样回发 */
        }
        break;

    case MSG_TYPE_VERSION:
        handle_version();
        break;

    default:
        break;
    }
}

void Link_Task(void)
{
    const uint32_t now = HAL_GetTick();

    if (s_connected == 0u)
    {
        return;   /* 上位机还没发过帧，不占用传输层 */
    }

    /* 25 Hz 状态上报 */
    if ((now - s_last_status_ms) >= LINK_STATUS_PERIOD_MS)
    {
        s_last_status_ms = now;
        send_status();
    }

    /* 1 Hz 心跳 */
    if ((now - s_last_heartbeat_ms) >= LINK_HEARTBEAT_MS)
    {
        s_last_heartbeat_ms = now;
        s_hb_seq++;
        send_heartbeat(s_hb_seq);
    }

    /* 3 秒收不到指令 -> 置位 bit5，保持当前姿态（不停止输出） */
    if ((s_timeout == 0u) && ((now - s_last_cmd_ms) >= LINK_TIMEOUT_MS))
    {
        s_timeout = 1u;
        SysStatus_SetCmdTimeout(1);
    }
}
