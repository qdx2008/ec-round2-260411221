/**
 * @file    sys_status.c
 * @brief   系统状态位实现
 */
#include "sys_status.h"

static uint8_t  s_status;
static uint32_t s_limit_clamp_count;

void SysStatus_Init(void)
{
    s_status            = 0u;
    s_limit_clamp_count = 0u;
}

static void set_bit(uint8_t mask, int on)
{
    if (on != 0)
    {
        s_status |= mask;
    }
    else
    {
        s_status = (uint8_t)(s_status & (uint8_t)(~mask));
    }
}

void SysStatus_SetAutoMode(int on)    { set_bit(SYS_STAT_AUTO, on); }
void SysStatus_SetHoming(int on)      { set_bit(SYS_STAT_HOMING, on); }
void SysStatus_SetFault(int on)       { set_bit(SYS_STAT_FAULT, on); }
void SysStatus_SetMoving(int on)      { set_bit(SYS_STAT_MOVING, on); }
void SysStatus_SetI2cFault(int on)    { set_bit(SYS_STAT_I2C_FAULT, on); }
void SysStatus_SetCmdTimeout(int on)  { set_bit(SYS_STAT_CMD_TIMEOUT, on); }

uint8_t SysStatus_GetByte(void)
{
    /* bit6~7 保留，保持为 0 */
    return (uint8_t)(s_status & 0x3Fu);
}

void SysStatus_NoteLimitClamp(void)
{
    s_limit_clamp_count++;
}

uint32_t SysStatus_GetLimitClampCount(void)
{
    return s_limit_clamp_count;
}
