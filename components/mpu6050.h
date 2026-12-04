/**
 * @file    mpu6050.h
 * @brief   MPU6050 六轴传感器驱动（硬件 I2C1，400 kHz）
 *
 * 对应任务书 2.3 建议结构中的 components/devices/：
 * 只负责读寄存器并换算成物理量，不含业务逻辑。
 */
#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>

/* I2C 从机地址（AD0 接地时为 7 位 0x68） */
#define MPU6050_ADDR_7BIT   (0x68u)

/* 一次读取的物理量 */
typedef struct
{
    float ax_g;      /*!< X 轴加速度，单位 g */
    float ay_g;
    float az_g;
    float gx_dps;    /*!< X 轴角速度，单位 °/s */
    float gy_dps;
    float gz_dps;
    float pitch_deg; /*!< 由加速度解算的俯仰角，单位 ° */
} mpu6050_data_t;

/**
 * @brief 初始化并检测器件
 * @return 0 = 找到并配置成功；-1 = 未检测到（WHO_AM_I 不匹配或 I2C 无响应）
 */
int MPU6050_Init(void);

/**
 * @brief 读取一次数据（加速度 + 角速度 + 解算俯仰角）
 * @return 0 = 成功；-1 = I2C 出错（NAK/超时）
 */
int MPU6050_Read(mpu6050_data_t *out);

/**
 * @brief 静止零偏校准：取多次采样的平均值作为角速度零偏
 * @param samples 采样次数（建议 200，约 200 ms）
 * @return 0 = 成功；-1 = 采样过程中出错
 */
int MPU6050_CalibrateGyro(uint16_t samples);

/** 最近一次成功读取的数据（未读取过则全 0） */
const mpu6050_data_t *MPU6050_GetLast(void);

/** 是否已成功初始化 */
int MPU6050_IsPresent(void);

/** 最近一次读到的 WHO_AM_I（诊断用） */
uint8_t MPU6050_GetWhoAmI(void);

#endif /* MPU6050_H */
