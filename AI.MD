# AI 使用记录

> 依据《CVIR 机甲大师 2026 电控组二轮考核 · 任务书 V1.0》附件三编写。
> 评审方式：`git log --grep="^AI:"` 与本文件逐条对照；答辩时随机抽取一处要求现场解释。

## 1. 使用的工具

| 工具名称 | 版本 | 大致使用时段 |
|---|---|---|
| DeepSeek Harness（模型 deepseek-flash） | 待填写 | 2026-11-30 起 |

## 2. 使用记录

| # | 日期 | 涉及文件 / 模块 | 用途 | 是否采用 | 验证方式 | commit |
|---|---|---|---|---|---|---|
| 1 | 2026-11-30 | `README.md`、`.gitignore`、`AI.MD`、`docs/设计说明.md`、`docs/供电与接口安全检查表.md`、`docs/任务清单.md` | 依据任务书生成仓库骨架与文档模板 | 采用 | 人工逐条对照任务书 5.1 / 1.5 / 附件一 / 附件三 核对 | `fbe2758` |
| 2 | 2026-12-01 | `bsp/bsp_pwm.*`、`application/servo.*`、`application/servo_config.h`、`application/interp.*`、`Core/Src/main.c`、`Core/Src/stm32f1xx_it.c`、`CMakeLists.txt` | 舵机驱动分层、角度到脉宽映射、软限位钳位、四轴同步梯形速度插补、1 ms 节拍与演示序列 | 采用 | 编译通过 0 警告；FLASH 11844 B / RAM 2192 B；人工核对脉宽上限 2400 µs 与钳位逻辑 | `4130b55` |
| 3 | 2026-12-01 | `bsp/bsp_uart.*`、`bsp/bsp_gpio.*`、`application/selfcheck.*`、`Core/Src/main.c`、`CMakeLists.txt` | T0 板级自检：USART1 日志、复位原因解析、LED 1 Hz、按键 20 ms 消抖 | 采用 | 编译通过 0 警告；FLASH 18640 B / RAM 2536 B；核对 USART1 为 115200 8N1 | `f88dbdb` |
| 4 | 2026-12-01 | `application/sys_status.*`、`application/homing.*`、`application/interp.*`、`application/servo.c`、`Core/Src/main.c`、`CMakeLists.txt` | T3：按附件一 4.1 实现 status 状态位；上电慢速回零（置位 bit1）；Interp_MoveToEx 支持最小时长；目标越限钳位并计数 | 采用 | 编译通过 0 警告；FLASH 19288 B / RAM 2552 B；代码走查：钳位后输出必在 500~2400 µs 内，回零结束后 bit1 清零 | `0be6b51` |
| 5 | 2026-12-01 | `components/mpu6050.*`、`application/attitude.*`、`application/servo_config.h`、`application/interp.*`、`Core/Src/main.c`、`CMakeLists.txt` | T4：MPU6050 驱动（WHO_AM_I 检测、±2g/±500°/s）、静止零偏校准、目标倾角与实测俯仰角对比、I2C 断线 1 s 安全态与自动恢复、未接传感器时降级运行 | 采用 | 编译通过 0 警告；FLASH 26108 B / RAM 2624 B；代码走查：连续 1 s 读失败触发 `Interp_Abort()` 并置位 bit4/bit2；硬件实测待传感器接入 | `{{CODE_COMMIT}}` |

## 3. 未采用的部分

| 方案 | 放弃原因 |
|---|---|
| 将 PWM 分辨率提高到 0.347 µs（TIM3 PSC=24 / ARR=57599） | SG90 机械精度无法利用更细分辨率，且需同步修改换算系数，风险大于收益。保持 1 µs/计数，实测脉宽偏差 ≤ 2 µs，满足 T1 判据 |
| 通过 printf 重定向（`_write`）输出日志 | 与 newlib syscalls 冲突且增加链接复杂度，改用 `BSP_LOG()` 内部 `vsnprintf` |
| 把"限位钳位"事件放进 0x10 状态帧的 bit6~7 | 协议规定 bit6~7 为保留位且填 0，改为内部计数 + 串口日志，见设计说明 |
| 串口日志使用 `%f` 打印浮点角度 | newlib-nano 默认不链接浮点 printf，需额外 `-u _printf_float` 增加约 10 KB Flash；改为打印 0.1° 定点整数 |

## 4. 声明

本人能够解释每一处与 AI 相关的代码，包括原理、边界条件与失效表现。

- 姓名：曲东旭
- 学号：260411221
