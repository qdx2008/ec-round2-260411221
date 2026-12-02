/**
 * @file    messages.h
 * @brief   协议消息定义与编解码（任务书附件一第 3、4 节）
 *
 * 所有消息的载荷均为小端；载荷里不含帧头/长度/CRC。
 */
#ifndef MESSAGES_H
#define MESSAGES_H

#include <stdint.h>

/* ---- 消息类型码 ---- */
#define MSG_TYPE_STATUS      (0x10u)   /* 设备 -> 上位机，20~50 Hz */
#define MSG_TYPE_TARGET      (0x20u)   /* 上位机 -> 设备，按需 */
#define MSG_TYPE_MODE        (0x21u)   /* 上位机 -> 设备，事件触发 */
#define MSG_TYPE_ESTOP       (0x22u)   /* 上位机 -> 设备，事件触发 */
#define MSG_TYPE_HEARTBEAT   (0x23u)   /* 双向，1 Hz */
#define MSG_TYPE_VERSION     (0x24u)   /* 双向，连接时一次 */

/* ---- 载荷长度 ---- */
#define MSG_STATUS_LEN       (19u)
#define MSG_TARGET_LEN       (11u)

/* ---- 0x21 模式切换的取值 ---- */
#define MSG_MODE_MANUAL      (0u)
#define MSG_MODE_AUTO        (1u)
#define MSG_MODE_HOMING      (2u)
#define MSG_MODE_CLEAR_FAULT (3u)

/* ---- 0x20 目标角度的速度规划类型 ---- */
#define MSG_PROFILE_STEP     (0u)      /* 阶跃 */
#define MSG_PROFILE_TRAPEZOID (1u)     /* 梯形 */
#define MSG_PROFILE_SCURVE   (2u)      /* S 曲线 */

/* 0x10 状态上报（载荷 19 字节） */
typedef struct
{
    int16_t q_act[4];    /*!< 四轴实际角度，单位 0.1° */
    int16_t q_tgt[4];    /*!< 四轴目标角度，单位 0.1° */
    int16_t pitch;       /*!< 末端实测俯仰角，单位 0.1°；无传感器填 0 */
    uint8_t status;      /*!< 状态位，见附件一 4.1 */
} msg_status_t;

/* 0x20 目标角度（载荷 11 字节） */
typedef struct
{
    int16_t  q_tgt[4];      /*!< 四轴目标角度，单位 0.1° */
    uint16_t duration_ms;   /*!< 预计运动时间；0 表示按最大速度 */
    uint8_t  profile;       /*!< 0 阶跃 / 1 梯形 / 2 S 曲线 */
} msg_target_t;

/**
 * @brief 组装 0x10 状态上报载荷（19 字节，小端）
 */
void Msg_BuildStatus(const msg_status_t *s, uint8_t out[MSG_STATUS_LEN]);

/**
 * @brief 解析 0x20 目标角度载荷
 * @return 0 成功，-1 长度不符或参数为空
 */
int Msg_ParseTarget(const uint8_t *payload, uint8_t len, msg_target_t *out);

/** 解析 0x21 模式切换（载荷 1 字节） */
int Msg_ParseMode(const uint8_t *payload, uint8_t len, uint8_t *mode);

/** 解析 0x22 急停（载荷 1 字节，1 = 急停） */
int Msg_ParseEstop(const uint8_t *payload, uint8_t len, uint8_t *estop);

/** 解析 0x23 心跳（载荷 1 字节序号） */
int Msg_ParseHeartbeat(const uint8_t *payload, uint8_t len, uint8_t *seq);

/** 组装 0x24 版本应答载荷（2 字节：major, minor） */
void Msg_BuildVersion(uint8_t major, uint8_t minor, uint8_t out[2]);

#endif /* MESSAGES_H */
