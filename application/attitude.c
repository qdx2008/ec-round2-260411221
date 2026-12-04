/**
 * @file    attitude.c
 * @brief   姿态检测与安全态实现（任务书 T4）
 */
#include "attitude.h"
#include "mpu6050.h"
#include "servo.h"
#include "servo_config.h"
#include "sys_status.h"
#include "interp.h"
#include "bsp_uart.h"

#include "main.h"
#include "i2c.h"

#define ATT_SAMPLE_PERIOD_MS   (10u)     /* 采样周期 10 ms = 100 Hz */
#define ATT_FAULT_TIMEOUT_MS   (1000u)   /* 连续 1 s 无有效数据 -> 安全态（任务书要求） */
#define ATT_RECOVER_HOLD_MS    (500u)    /* 恢复后稳定 500 ms 才清故障 */
#define ATT_LOG_PERIOD_MS      (500u)    /* 日志 2 Hz */
#define ATT_RETRY_PERIOD_MS    (1000u)   /* 未检测到传感器时每秒重试一次 */
#define ATT_CALIB_SAMPLES      (200u)    /* 零偏校准采样次数 */

static uint32_t s_last_sample_ms;
static uint32_t s_last_good_ms;
static uint32_t s_last_log_ms;
static uint32_t s_last_retry_ms;
static uint32_t s_fault_since_ms;
static uint8_t  s_fault;

/* I2C 引脚电平诊断（内部上拉输入测得，供调试器读取） */
volatile uint8_t g_diag_scl;
volatile uint8_t g_ack68;
volatile uint8_t g_ack69;
volatile uint8_t g_diag_sda;
static uint8_t  s_sensor;

/* 目标与实测俯仰角，单位 0.1°（避免使用浮点 printf） */
static int32_t  s_target_cdeg;
static int32_t  s_meas_cdeg;

/** 由关节目标角换算目标倾角（度） */
static float target_pitch_deg(void)
{
    const float angle  = (float)Servo_GetAngle((servo_axis_t)ATTITUDE_JOINT_IDX);
    const float zero   = (float)SERVO_ZERO_DEG;

    return (angle - zero) * ATTITUDE_TARGET_GAIN + ATTITUDE_TARGET_OFFSET;
}

void Attitude_Init(void)
{
    /*
     * I2C 引脚电平诊断：
     * 临时把 PB6/PB7 配成内部上拉输入读取电平，
     *   读到 1 = 线上有上拉（模块已供电，正常）
     *   读到 0 = 被外部拉低（短路到 GND，或模块把线拉死）
     * 读完后恢复 I2C 功能。
     */
    {
        GPIO_InitTypeDef g = {0};
        g.Pin  = GPIO_PIN_6 | GPIO_PIN_7;
        g.Mode = GPIO_MODE_INPUT;
        g.Pull = GPIO_PULLUP;
        HAL_GPIO_Init(GPIOB, &g);
        HAL_Delay(2u);
        const uint32_t idr = GPIOB->IDR;
        g_diag_scl = (uint8_t)((idr >> 6) & 1u);
        g_diag_sda = (uint8_t)((idr >> 7) & 1u);
        HAL_I2C_DeInit(&hi2c1);
        MX_I2C1_Init();
    }

    s_last_sample_ms = HAL_GetTick();
    s_last_good_ms   = s_last_sample_ms;
    s_last_log_ms    = s_last_sample_ms;
    s_last_retry_ms  = s_last_sample_ms;
    s_fault          = 0u;
    s_sensor         = 0u;

    if (MPU6050_Init() == 0)
    {
        s_sensor = 1u;
        BSP_LOG("[T4] MPU6050 就绪（I2C1 400kHz），开始静止零偏校准...\r\n");

        if (MPU6050_CalibrateGyro(ATT_CALIB_SAMPLES) == 0)
        {
            const mpu6050_data_t *d = MPU6050_GetLast();
            BSP_LOG("[T4] 零偏校准完成，请保持静止；当前俯仰角见周期日志\r\n");
            (void)d;
        }
        else
        {
            BSP_LOG("[T4] 警告：零偏校准失败\r\n");
        }
    }
    else
    {
        BSP_LOG("[T4] 未检测到 MPU6050（SDA/SCL 未接或器件未供电），T4 降级运行\r\n");
        /* 扫描 I2C1 总线，把能应答的地址打印出来，便于排查接线 */
        {
            uint8_t found = 0u;
            BSP_LOG("[T4] 扫描 I2C1 总线（0x08~0x77）...\r\n");
            for (uint16_t a = 0x08u; a <= 0x77u; a++)
            {
                if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(a << 1), 1u, 5u) == HAL_OK)
                {
                    BSP_LOG("[T4]   发现器件地址 0x%02X\r\n", (unsigned)a);
                    found++;
                }
            }
            if (found == 0u)
            {
                BSP_LOG("[T4]   总线上没有任何器件应答：检查 VCC/GND/SCL(PB6)/SDA(PB7)\r\n");
            }
            else
            {
                BSP_LOG("[T4]   共发现 %u 个器件（MPU6050 正常为 0x68 或 0x69）\r\n",
                        (unsigned)found);
            }
        }
    }
}

/** 进入安全态：中止当前运动并置位故障位 */
static void enter_safe_state(void)
{
    s_fault          = 1u;
    s_fault_since_ms = HAL_GetTick();

    Interp_Abort();                 /* 停止输出运动指令，保持当前姿态 */
    SysStatus_SetI2cFault(1);
    SysStatus_SetFault(1);

    BSP_LOG("[T4] !! I2C 故障，已进入安全态（停止运动）\r\n");
}

/** 退出安全态 */
static void leave_safe_state(void)
{
    s_fault = 0u;

    SysStatus_SetI2cFault(0);
    SysStatus_SetFault(0);

    BSP_LOG("[T4] I2C 恢复，故障清除，可继续运动\r\n");
}

void Attitude_Task(void)
{
    const uint32_t now = HAL_GetTick();

    /* 未检测到传感器：周期性重试，插上模块后自动生效 */
    if (s_sensor == 0u)
    {
        if ((now - s_last_retry_ms) >= ATT_RETRY_PERIOD_MS)
        {
            s_last_retry_ms = now;
            if (MPU6050_Init() == 0)
            {
                s_sensor       = 1u;
                s_last_good_ms = now;
                BSP_LOG("[T4] MPU6050 已接入，开始零偏校准...\r\n");
                (void)MPU6050_CalibrateGyro(ATT_CALIB_SAMPLES);
                BSP_LOG("[T4] 零偏校准完成\r\n");
            }
        }
        return;
    }

    /* 采样周期控制 */
    if ((now - s_last_sample_ms) < ATT_SAMPLE_PERIOD_MS)
    {
        return;
    }
    s_last_sample_ms = now;

    if (MPU6050_Read(NULL) == 0)
    {
        s_last_good_ms = now;

        /* 故障中恢复：稳定 500 ms 后清除 */
        if ((s_fault != 0u) && ((now - s_fault_since_ms) >= ATT_RECOVER_HOLD_MS))
        {
            leave_safe_state();
        }
    }
    else
    {
        /* 连续 1 s 读不到 -> 安全态（任务书 T4 判据） */
        if ((s_fault == 0u) && ((now - s_last_good_ms) >= ATT_FAULT_TIMEOUT_MS))
        {
            enter_safe_state();
        }

        /*
         * I2C 总线恢复：
         * 拔线或从机把 SDA 拉死时，HAL 会一直返回 BUSY，仅靠重读无法恢复。
         * 每 2 秒重新初始化一次 I2C 外设（复位状态机），再尝试读一次。
         */
        if ((now - s_last_retry_ms) >= 2000u)
        {
            s_last_retry_ms = now;
            (void)HAL_I2C_DeInit(&hi2c1);
            MX_I2C1_Init();
            if (MPU6050_Read(NULL) == 0)
            {
                s_last_good_ms = now;
                leave_safe_state();
            }
        }
    }

    /* 目标角 vs 实测倾角，2 Hz 打印（单位 0.1°） */
    if ((now - s_last_log_ms) >= ATT_LOG_PERIOD_MS)
    {
        s_last_log_ms = now;

        const mpu6050_data_t *d = MPU6050_GetLast();

        const float tgt = target_pitch_deg();
        const float mea = d->pitch_deg * ATTITUDE_MEAS_SIGN;

        s_target_cdeg = (int32_t)((tgt >= 0.0f) ? (tgt * 10.0f + 0.5f) : (tgt * 10.0f - 0.5f));
        s_meas_cdeg   = (int32_t)((mea >= 0.0f) ? (mea * 10.0f + 0.5f) : (mea * 10.0f - 0.5f));

        BSP_LOG("[T4] 目标 %ld.%ld°  实测 %ld.%ld°  误差 %ld.%ld°  %s\r\n",
                (long)(s_target_cdeg / 10), (long)((s_target_cdeg % 10 + 10) % 10),
                (long)(s_meas_cdeg / 10),   (long)((s_meas_cdeg % 10 + 10) % 10),
                (long)((s_target_cdeg - s_meas_cdeg) / 10),
                (long)(((s_target_cdeg - s_meas_cdeg) % 10 + 10) % 10),
                (s_fault != 0u) ? "[故障]" : "[正常]");
    }
}

int Attitude_IsFault(void)
{
    return (int)s_fault;
}

int Attitude_HasSensor(void)
{
    return (int)s_sensor;
}
