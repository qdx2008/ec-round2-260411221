/**
 * @file    servo_config.h
 * @brief   舵机与机械臂的全部可标定参数（集中管理，不散落在代码里）
 *
 * 任务书 T1 要求："角度到脉宽的线性映射，映射参数写在配置文件或宏，
 * 不散落在代码中"。所有标定值都集中在本文件，改参数只改这里。
 */
#ifndef SERVO_CONFIG_H
#define SERVO_CONFIG_H

/* ============ 一、SG90 脉宽标定 ============ */
/*
 * 标称 500~2500 µs，实测多落在 500~2400 µs（任务书 1.1）。
 * 这里按实测取 500~2400，避免顶到机械限位造成堵转发热。
 */
#define SERVO_PULSE_MIN_US      (500u)
#define SERVO_PULSE_MAX_US      (2400u)

/* 角度行程（与脉宽线性对应的完整范围） */
#define SERVO_ANGLE_MIN_DEG     (0)
#define SERVO_ANGLE_MAX_DEG     (180)

/* 机械零位/上电回零目标角度 */
#define SERVO_ZERO_DEG          (90)

/* ============ 二、每轴方向与软限位 ============ */
/* 方向：+1 表示角度增大时脉宽增大；-1 表示反向装配 */
#define SERVO_DIR_BASE          (+1)
#define SERVO_DIR_SHOULDER      (+1)
#define SERVO_DIR_ELBOW         (+1)
#define SERVO_DIR_GRIPPER       (+1)

/*
 * 软限位（单位：度，0~180 范围内）。
 * 必须按实际机械结构标定后收紧，防止撞限位堵转。
 * 当前为保守示例值，装好机械臂后请逐一实测修改。
 */
#define SERVO_LIMIT_BASE_MIN    (10)
#define SERVO_LIMIT_BASE_MAX    (170)

#define SERVO_LIMIT_SHOULDER_MIN (10)
#define SERVO_LIMIT_SHOULDER_MAX (170)

#define SERVO_LIMIT_ELBOW_MIN   (10)
#define SERVO_LIMIT_ELBOW_MAX   (170)

#define SERVO_LIMIT_GRIPPER_MIN (20)
#define SERVO_LIMIT_GRIPPER_MAX (120)

/* ============ 三、插补运动学限制 ============ */
/*
 * 单轴最大角速度与最大角加速度，单位分别是 度/秒、度/秒²。
 * 数值偏保守，保证 SG90 长行程不丢步、不啸叫；可按实测调大。
 */
#define SERVO_VMAX_DEG_PER_S    (120.0f)
#define SERVO_AMAX_DEG_PER_S2   (600.0f)

/* ============ 四、控制节拍 ============ */
/* 插补周期（毫秒），1 ms 对应 1000 Hz，远高于任务书要求的 200 Hz */
#define CTRL_TICK_MS            (1u)

/* ============ 五、姿态传感器（T4） ============ */
/*
 * MPU6050 安装在小臂上，对应肘关节。
 * 关节编号：0 底座 / 1 肩 / 2 肘 / 3 夹爪
 */
#define ATTITUDE_JOINT_IDX      (2)

/*
 * 目标倾角 = (关节角 - 零位) * 增益 + 偏移（单位：度）
 * 装好机械臂后按实际几何关系修改：若小臂转过 θ，传感器所在平面也转过 θ，则增益为 1。
 */
#define ATTITUDE_TARGET_GAIN    (+1.0f)
#define ATTITUDE_TARGET_OFFSET  (+0.0f)

/* 实测俯仰角符号：传感器装配方向相反时改为 -1.0f */
#define ATTITUDE_MEAS_SIGN      (+1.0f)

#endif /* SERVO_CONFIG_H */
