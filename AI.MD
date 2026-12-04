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
| 1 | 2026-11-30 | `README.md`、`.gitignore`、`AI.MD`、`docs/*` | 依据任务书生成仓库骨架与文档模板 | 采用 | 人工逐条对照任务书 5.1 / 1.5 / 附件一 / 附件三 核对 | `fbe2758` |
| 2 | 2026-12-01 | `bsp/bsp_pwm.*`、`application/servo.*`、`application/servo_config.h`、`application/interp.*`、`Core/Src/main.c`、`Core/Src/stm32f1xx_it.c`、`CMakeLists.txt` | 舵机驱动分层、角度到脉宽映射、软限位钳位、四轴同步梯形速度插补、1 ms 节拍与演示序列 | 采用 | 编译通过 0 警告；FLASH 11844 B / RAM 2192 B | `4130b55` |
| 3 | 2026-12-01 | `bsp/bsp_uart.*`、`bsp/bsp_gpio.*`、`application/selfcheck.*`、`Core/Src/main.c`、`CMakeLists.txt` | T0 板级自检：USART1 日志、复位原因解析、LED 1 Hz、按键 20 ms 消抖 | 采用 | 编译通过 0 警告；FLASH 18640 B / RAM 2536 B | `f88dbdb` |
| 4 | 2026-12-01 | `application/sys_status.*`、`application/homing.*`、`application/interp.*`、`application/servo.c`、`Core/Src/main.c`、`CMakeLists.txt` | T3：status 状态位；上电慢速回零；Interp_MoveToEx；目标越限钳位并计数 | 采用 | 编译通过 0 警告；FLASH 19288 B / RAM 2552 B | `0be6b51` |
| 5 | 2026-12-01 | `components/mpu6050.*`、`application/attitude.*`、`application/servo_config.h`、`application/interp.*`、`Core/Src/main.c`、`CMakeLists.txt` | T4：MPU6050 驱动、静止零偏校准、目标/实测倾角对比、I2C 断线 1 s 安全态与恢复 | 采用 | 编译通过 0 警告；FLASH 26108 B / RAM 2624 B | `1ee3bb2` |
| 6 | 2026-12-01 | `CMakeLists.txt`、`.vscode/tasks.json`、`.vscode/launch.json`、`.vscode/settings.json`、`README.md` | 增加 CMake `flash` 目标（OpenOCD + ST-Link）与 VS Code 构建/烧录/调试配置，补全 README 烧录说明 | 采用 | `cmake --preset Debug` 输出"烧录目标可用"，`--target help` 列出 `flash`；README 命令与实际脚本一致 | `7d91351` |

| 7 | 2026-12-01 | `application/interp.c`、`application/servo.c`、`application/servo_config.h` | 为答辩补充逐行注释：算法推导、参数取值理由、失效边界 | 采用 | 编译通过 0 警告，代码逻辑未改动 | `559d5cb` |

| 8 | 2026-12-01 | `Core/Src/main.c`、`application/selfcheck.c`、`application/selfcheck.h` | 演示改为按键控制的自动/手动模式：上电回零后待机，按键切换演示启停并同步 status bit0 | 采用 | 编译通过 0 警告；FLASH 26272 B / RAM 2624 B | `aab586a` |

| 9 | 2026-12-02 | `Core/Src/main.c`、`application/selfcheck.c`、`application/selfcheck.h` | 演示改为回零后自动开始，去除对按键 PB12 的依赖 | 采用 | 编译通过 0 警告；FLASH 26428 B / RAM 2632 B | `bc9764f` |

| 10 | 2026-12-02 | `application/servo_config.h`、`Core/Src/main.c` | 依据实测把肩关节软限位从 10° 收紧到 50°，演示位姿肩角抬到 55~90°，消除垂直位置机械干涉 | 采用 | 编译通过 0 警告；上电后肩关节不再堵转 | `676a573` |

| 11 | 2026-12-02 | `protocol/crc8.*`、`protocol/frame.*`、`protocol/messages.*`、`application/link.*`、`bsp/bsp_uart.*`、`Core/Src/main.c`、`CMakeLists.txt` | T5a 协议层与链路层：CRC8、帧编解码、六种消息、25Hz 上报、1Hz 心跳、3 秒超时；传输层可插拔（当前 USART1，后续换 USB CDC） | 采用 | 编译通过 0 警告，FLASH 28220 B / RAM 2680 B；CRC8 与帧结构对 5 条示例帧验证一致 | `f0a62f5` |

| 12 | 2026-12-03 | `application/servo.c`、`application/servo.h`、`application/interp.c`、`bsp/bsp_pwm.c`、`application/servo_config.h`、`Core/Src/main.c` | 0.1 度插补精度、PWM 预装载（ARPE+OCxPE）、演示停顿 600->200ms、按实测收紧各关节限位并降速、插补分频宏 | 采用 | 编译 0 警告；实机验证抖动次数明显减少；TIM3 寄存器读回 50.000Hz | `8a5b9fd` |

| 15 | 2026-12-03 | `application/servo_config.h`、`Core/Src/main.c` | 实机标定：底座方向取反（-1）、夹爪范围改为 120~140（零位 130），演示位姿同步更新 | 采用 | 实机确认四轴动作方向与结构一致；编译 0 警告 | `5ac7a70` |

| 16 | 2026-12-03 | `application/servo_config.h`、`Core/Src/main.c`、`application/attitude.c` | 肩关节行程扩到 55~120、夹爪放松到 132/144、演示动作成型；新增 I2C 总线扫描诊断 | 采用 | 实机确认行程合理；编译 0 警告 | `0a929f8` |

| 17 | 2026-12-04 | `application/servo_config.h`、`Core/Src/main.c` | 演示改为插补模式并把速度降到 25°/s、加速度 60°/s²，动作平缓不卡 | 采用 | 实机连续运行无卡顿；编译 0 警告 | `f11da07` |

| 18 | 2026-12-04 | `Core/Src/i2c.c`、`components/mpu6050.*`、`application/attitude.c`、`application/selfcheck.c`、`Core/Src/main.c` | T4 接通：I2C 降速至 100kHz、MPU 多型号/双地址兼容、引脚电平诊断、LED 快闪提示、故障暂停演示 | 采用 | 实机识别成功且俯仰角正常变化；编译 0 警告 | `83caecb` |

## 3. 未采用的部分

| 方案 | 放弃原因 |
|---|---|
| 将 PWM 分辨率提高到 0.347 µs（TIM3 PSC=24 / ARR=57599） | SG90 机械精度无法利用更细分辨率，且需同步修改换算系数，风险大于收益。保持 1 µs/计数 |
| 通过 printf 重定向（`_write`）输出日志 | 与 newlib syscalls 冲突，改用 `BSP_LOG()` 内部 `vsnprintf` |
| 把"限位钳位"事件放进 0x10 状态帧的 bit6~7 | 协议规定 bit6~7 为保留位且填 0，改为内部计数 + 串口日志 |
| 串口日志使用 `%f` 打印浮点角度 | newlib-nano 默认不链接浮点 printf，改为 0.1° 定点整数 |
| 用 STM32CubeProgrammer / Keil 作为唯一烧录方式 | 任务书 2.2 指定 ST-Link + OpenOCD/pyOCD 且要求提交 VS Code 配置，故以 OpenOCD 为准 |

## 4. 声明

本人能够解释每一处与 AI 相关的代码，包括原理、边界条件与失效表现。

- 姓名：曲东旭
- 学号：260411221
