/**
 * @file    mpu6050.c
 * @brief   MPU6050 驱动实现
 */
#include "mpu6050.h"
#include "i2c.h"

#include <math.h>
#include <stddef.h>

/* ---------------- 寄存器定义 ---------------- */
#define REG_SMPLRT_DIV      (0x19u)
#define REG_CONFIG          (0x1Au)
#define REG_GYRO_CONFIG     (0x1Bu)
#define REG_ACCEL_CONFIG    (0x1Cu)
#define REG_ACCEL_XOUT_H    (0x3Bu)
#define REG_PWR_MGMT_1      (0x6Bu)
#define REG_WHO_AM_I        (0x75u)

/* WHO_AM_I 应答值：兼容 MPU6050 / MPU6500 / MPU9250 等常见模块
 *   0x68 MPU6050    0x70 MPU6500    0x71 MPU9250(MPU6500 核)
 *   0x73 MPU9250    0x98 部分国产兼容片
 * 这些芯片的加速度/陀螺寄存器布局一致，可直接复用。
 */
#define MPU6050_WHOAMI_MPU6050  (0x68u)
#define MPU6050_WHOAMI_MPU6500  (0x70u)
#define MPU6050_WHOAMI_MPU9250  (0x71u)
#define MPU6050_WHOAMI_MPU9255  (0x73u)
#define MPU6050_WHOAMI_COMPAT   (0x98u)

#define MPU6050_I2C_TIMEOUT_MS  (20u)

/* 量程：加速度 ±2 g（16384 LSB/g），角速度 ±500 °/s（65.5 LSB/(°/s)） */
#define ACCEL_LSB_PER_G     (16384.0f)
#define GYRO_LSB_PER_DPS    (65.5f)

#define RAD_TO_DEG          (57.2957795f)

static mpu6050_data_t s_data;
static float          s_gyro_bias[3];
static uint8_t        s_present;
static uint8_t        s_whoami;                     /* 最近一次读到的 WHO_AM_I */
static uint8_t        s_addr = MPU6050_ADDR_7BIT;    /* 实际应答的 7 位地址 */

static int write_reg(uint8_t reg, uint8_t value)
{
    return (HAL_I2C_Mem_Write(&hi2c1, (uint16_t)(s_addr << 1), reg,
                              I2C_MEMADD_SIZE_8BIT, &value, 1u, MPU6050_I2C_TIMEOUT_MS) == HAL_OK)
           ? 0 : -1;
}

static int read_regs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return (HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(s_addr << 1), reg,
                             I2C_MEMADD_SIZE_8BIT, buf, len, MPU6050_I2C_TIMEOUT_MS) == HAL_OK)
           ? 0 : -1;
}

int MPU6050_Init(void)
{
    uint8_t who = 0u;

    s_present = 0u;

    /* AD0 悬空为 0x68，接高电平为 0x69：两个地址都试一次 */
    uint8_t detected = 0u;
    for (uint8_t i = 0u; i < 2u; i++)
    {
        s_addr = (uint8_t)(MPU6050_ADDR_7BIT + i);
        if (read_regs(REG_WHO_AM_I, &who, 1u) == 0)
        {
            detected = 1u;
            break;
        }
    }
    if (detected == 0u)
    {
        return -1;
    }

    const uint8_t who_base = (uint8_t)(who & 0xFEu);
    if ((who_base != MPU6050_WHOAMI_MPU6050) &&
        (who_base != MPU6050_WHOAMI_MPU6500) &&
        (who_base != MPU6050_WHOAMI_MPU9250) &&
        (who_base != MPU6050_WHOAMI_MPU9255) &&
        (who_base != MPU6050_WHOAMI_COMPAT))
    {
        s_whoami = who;      /* 记录实际值便于诊断 */
        return -1;
    }
    s_whoami = who;

    /* 唤醒，选择 PLL 时钟源 */
    if (write_reg(REG_PWR_MGMT_1, 0x01u) != 0)
    {
        return -1;
    }

    /* 采样率 1 kHz（SMPLRT_DIV=0），DLPF 带宽约 44 Hz */
    (void)write_reg(REG_SMPLRT_DIV, 0x00u);
    (void)write_reg(REG_CONFIG, 0x03u);
    (void)write_reg(REG_GYRO_CONFIG, 0x08u);   /* ±500 °/s */
    (void)write_reg(REG_ACCEL_CONFIG, 0x00u);  /* ±2 g */

    s_present = 1u;

    for (uint32_t i = 0; i < 3u; i++)
    {
        s_gyro_bias[i] = 0.0f;
    }

    return 0;
}

int MPU6050_Read(mpu6050_data_t *out)
{
    uint8_t raw[14];

    if (s_present == 0u)
    {
        return -1;
    }

    /* 0x3B 起连续 14 字节：加速度 6 + 温度 2 + 角速度 6 */
    if (read_regs(REG_ACCEL_XOUT_H, raw, sizeof(raw)) != 0)
    {
        return -1;
    }

    const int16_t ax = (int16_t)((raw[0] << 8) | raw[1]);
    const int16_t ay = (int16_t)((raw[2] << 8) | raw[3]);
    const int16_t az = (int16_t)((raw[4] << 8) | raw[5]);
    const int16_t gx = (int16_t)((raw[8] << 8) | raw[9]);
    const int16_t gy = (int16_t)((raw[10] << 8) | raw[11]);
    const int16_t gz = (int16_t)((raw[12] << 8) | raw[13]);

    s_data.ax_g = (float)ax / ACCEL_LSB_PER_G;
    s_data.ay_g = (float)ay / ACCEL_LSB_PER_G;
    s_data.az_g = (float)az / ACCEL_LSB_PER_G;

    s_data.gx_dps = ((float)gx / GYRO_LSB_PER_DPS) - s_gyro_bias[0];
    s_data.gy_dps = ((float)gy / GYRO_LSB_PER_DPS) - s_gyro_bias[1];
    s_data.gz_dps = ((float)gz / GYRO_LSB_PER_DPS) - s_gyro_bias[2];

    /* 俯仰角：绕 Y 轴旋转，用 X 轴重力分量与 YZ 平面合成分量求解 */
    s_data.pitch_deg = atan2f(-s_data.ax_g, sqrtf((s_data.ay_g * s_data.ay_g) +
                                                  (s_data.az_g * s_data.az_g))) * RAD_TO_DEG;

    if (out != NULL)
    {
        *out = s_data;
    }

    return 0;
}

int MPU6050_CalibrateGyro(uint16_t samples)
{
    float sum[3] = {0.0f, 0.0f, 0.0f};
    uint8_t raw[6];

    if (s_present == 0u)
    {
        return -1;
    }

    if (samples == 0u)
    {
        return -1;
    }

    /* 采样期间先把零偏清零，读到的就是原始角速度 */
    for (uint32_t i = 0; i < 3u; i++)
    {
        s_gyro_bias[i] = 0.0f;
    }

    for (uint16_t n = 0u; n < samples; n++)
    {
        if (read_regs(0x43u, raw, sizeof(raw)) != 0)   /* GYRO_XOUT_H */
        {
            return -1;
        }

        sum[0] += (float)(int16_t)((raw[0] << 8) | raw[1]) / GYRO_LSB_PER_DPS;
        sum[1] += (float)(int16_t)((raw[2] << 8) | raw[3]) / GYRO_LSB_PER_DPS;
        sum[2] += (float)(int16_t)((raw[4] << 8) | raw[5]) / GYRO_LSB_PER_DPS;

        HAL_Delay(1u);
    }

    for (uint32_t i = 0; i < 3u; i++)
    {
        s_gyro_bias[i] = sum[i] / (float)samples;
    }

    return 0;
}

const mpu6050_data_t *MPU6050_GetLast(void)
{
    return &s_data;
}

int MPU6050_IsPresent(void)
{
    return (int)s_present;
}

uint8_t MPU6050_GetWhoAmI(void)
{
    return s_whoami;
}
