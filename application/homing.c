/**
 * @file    homing.c
 * @brief   上电回零流程实现
 */
#include "homing.h"
#include "interp.h"
#include "servo.h"
#include "servo_config.h"
#include "sys_status.h"
#include "bsp_uart.h"

/* 回零动作最小时长（毫秒）：给足时间，避免舵机猛冲 */
#define HOMING_MIN_DURATION_MS   (1500u)

static uint8_t s_running;
static uint8_t s_homed;

void Homing_Init(void)
{
    s_running = 0u;
    s_homed   = 0u;
}

void Homing_Start(void)
{
    /* 目标按每轴的实际零位构造（含各轴偏移），避免回到干涉角度 */
    int16_t home_pose[INTERP_AXES];

    for (int i = 0; i < INTERP_AXES; i++)
    {
        home_pose[i] = Servo_GetZeroAngle((servo_axis_t)i);
    }

    if (Interp_MoveToEx(home_pose, HOMING_MIN_DURATION_MS) != 0)
    {
        BSP_LOG("[HOME] 回零指令被拒绝\r\n");
        return;
    }

    s_running = 1u;
    SysStatus_SetHoming(1);

    BSP_LOG("[HOME] 开始回零，目标 %d/%d/%d/%d deg（约 %u ms）\r\n",
            (int)home_pose[0], (int)home_pose[1], (int)home_pose[2], (int)home_pose[3],
            (unsigned)HOMING_MIN_DURATION_MS);
}

void Homing_Task(void)
{
    if (s_running == 0u)
    {
        return;
    }

    if (Interp_IsBusy() != 0)
    {
        return;
    }

    s_running = 0u;
    s_homed   = 1u;
    SysStatus_SetHoming(0);

    BSP_LOG("[HOME] 回零完成，四轴位于中位：");
    BSP_LOG("%d / %d / %d / %d deg\r\n",
            (int)Servo_GetAngle(SERVO_BASE),
            (int)Servo_GetAngle(SERVO_SHOULDER),
            (int)Servo_GetAngle(SERVO_ELBOW),
            (int)Servo_GetAngle(SERVO_GRIPPER));
}

int Homing_IsRunning(void)
{
    return (int)s_running;
}

int Homing_IsHomed(void)
{
    return (int)s_homed;
}
