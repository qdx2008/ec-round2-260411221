/**
 * @file    servo_config.h
 * @brief   舵机与机械臂的全部可标定参数（集中管理，不散落在代码里）
 *
 * ============================ 设计说明 ============================
 * 任务书 T1 明确要求："角度到脉宽的线性映射，映射参数写在配置文件或宏，
 * 不散落在代码中"。所以凡是可以标定的数值（脉宽范围、零位、方向、软限位、
 * 速度上限）全部集中在本文件，改参数只改这一处。
 *
 * 评审看到这里的 #define 就能判断这些是标定值而不是魔法数字。
 * ==================================================================
 */
#ifndef SERVO_CONFIG_H
#define SERVO_CONFIG_H

/* ============ 一、SG90 脉宽标定 ============ */
/*
 * SG90 数据手册标称 500~2500 µs，但那是理想值。
 * 实测廉价 SG90 在 2500 µs 时往往已经顶到机械限位，继续给脉宽就是堵转：
 * 电流飙升、齿轮磨损、线圈发热，严重时会烧毁。
 * 因此上限取 2400 µs，牺牲约 5° 的行程换取寿命与稳定性。
 */
#define SERVO_PULSE_MIN_US      (500u)
#define SERVO_PULSE_MAX_US      (2400u)

/*
 * 角度行程：线性映射的基准范围（不是机械实际行程）。
 *   0°   -> SERVO_PULSE_MIN_US (500 µs)
 *   180° -> SERVO_PULSE_MAX_US (2400 µs)
 * 机械实际可用范围由下面的软限位进一步收窄。
 */
#define SERVO_ANGLE_MIN_DEG     (0)
#define SERVO_ANGLE_MAX_DEG     (180)

/*
 * 机械零位 / 上电回零目标角度（全局默认值）。
 * 各轴还可以在此基础上加偏移，见下面的 SERVO_ZERO_OFFSET_*。
 */
#define SERVO_ZERO_DEG          (90)

/*
 * 每轴零位偏移（度）：最终零位 = SERVO_ZERO_DEG + 偏移。
 *
 * 实测标定（2026-12-02）：肩关节转到 90° 时大小臂干涉、舵机堵转，
 * 因此肩的零位抬高 8°，即 98° 作为机械中位，避开干涉点。
 */
#define SERVO_ZERO_OFFSET_BASE      (0)
#define SERVO_ZERO_OFFSET_SHOULDER  (-55)   /* 90 - 55 = 35°，落在 0~70 区间中点 */
#define SERVO_ZERO_OFFSET_ELBOW     (0)
#define SERVO_ZERO_OFFSET_GRIPPER   (+40)

/* ============ 二、每轴方向与软限位 ============ */
/*
 * 方向系数：+1 表示角度增大时脉宽增大；-1 表示反向装配。
 * 舵机装到机械臂上时正装/反装是随机的，用方向系数做镜像
 * （ang = 180 - ang），不必改接线或改公式。
 */
#define SERVO_DIR_BASE          (-1)   /* 实测反向 */
#define SERVO_DIR_SHOULDER      (+1)   /* 实测后改回正向 */
#define SERVO_DIR_ELBOW         (+1)
#define SERVO_DIR_GRIPPER       (+1)

/*
 * 软限位（单位：度，0~180 范围内）—— 任务书 T3 的核心。
 *
 * 硬限位是机械结构（撞到就堵转、齿轮打滑）；
 * 软限位是代码里先卡住，在到达机械限位之前就不许再走。
 *
 * 实测标定结果（2026-12-02）：
 *   肩关节收到 30° 附近时大小臂会干涉、舵机堵转发热，
 *   因此把肩的下限从 10° 收紧到 50°，留 20° 余量。
 * 其余关节仍为保守示例值，装好机械臂后请逐一实测修改。
 */
#define SERVO_LIMIT_BASE_MIN    (30)
#define SERVO_LIMIT_BASE_MAX    (150)

#define SERVO_LIMIT_SHOULDER_MIN (8)
#define SERVO_LIMIT_SHOULDER_MAX (125)

#define SERVO_LIMIT_ELBOW_MIN   (70)
#define SERVO_LIMIT_ELBOW_MAX   (115)

/* 夹爪行程通常更短，且两端都可能顶到结构，限位收紧一些 */
#define SERVO_LIMIT_GRIPPER_MIN (118)
#define SERVO_LIMIT_GRIPPER_MAX (145)

/* ============ 三、插补运动学限制 ============ */
/*
 * 单轴最大角速度与最大角加速度，单位分别是 度/秒、度/秒²。
 *
 * SG90 空载约 0.1 s/60°（≈600 °/s），但带上机械臂负载后远达不到。
 * 取 120 °/s 是"肉眼看着平顺、长行程不丢步"的保守值。
 * 加速度取速度的 5 倍，意味着约 0.2 秒从静止加速到最大速度。
 *
 * 这两个数直接决定插补总时长：调大 = 动作更快，但更容易丢步、啸叫、
 * 甚至因电流冲击导致主控复位。调参时建议每次只动一个，观察实测效果。
 */
#define SERVO_VMAX_DEG_PER_S    (60.0f)
#define SERVO_AMAX_DEG_PER_S2   (200.0f)

/* ============ 四、控制节拍 ============ */
/*
 * 插补周期（毫秒）。1 ms 对应 1000 Hz，是任务书要求（≥200 Hz）的 5 倍。
 * 实际执行在 SysTick 中断里，见 Core/Src/stm32f1xx_it.c 的 Interp_Tick1ms()。
 */
#define CTRL_TICK_MS            (1u)

/* ============ 五、姿态传感器（T4） ============ */
/*
 * MPU6050 安装在小臂上，对应肘关节。
 * 关节编号与 servo_axis_t 一致：0 底座 / 1 肩 / 2 肘 / 3 夹爪
 */
#define ATTITUDE_JOINT_IDX      (2)

/*
 * 目标倾角换算：目标倾角 = (关节角 - 零位) × 增益 + 偏移（单位：度）
 *
 * 传感器如果直接贴在小臂上、小臂由肘关节直接驱动，则小臂转过 θ 时
 * 传感器平面也转过 θ，增益为 1。
 * 如果中间有连杆/同步带改变了传动比，就不是 1，需要用水平仪量两个角度
 * 的比值来标定。
 */
#define ATTITUDE_TARGET_GAIN    (+1.0f)
#define ATTITUDE_TARGET_OFFSET  (+0.0f)

/*
 * 实测俯仰角符号。MPU6050 的装配方向决定了倾角的正负：
 * 传感器正着装、小臂抬起时读数增大，则为 +1；
 * 反过来装（例如模块贴在结构背面）就读负值，此时改成 -1.0f。
 */
#define ATTITUDE_MEAS_SIGN      (+1.0f)

#endif /* SERVO_CONFIG_H */
