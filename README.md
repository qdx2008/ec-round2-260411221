# ec-round2-260411221

CVIR 机甲大师 2026 电控组二轮考核提交仓库
**四自由度舵机机械臂**（底座旋转 / 肩 / 肘 / 夹爪）

| 项目 | 内容 |
|---|---|
| 学号 | 260411221 |
| 主控 | STM32F103C8T6（64 KB Flash / 20 KB SRAM，USB FS）|
| 舵机 | SG90 × 4，50 Hz PWM，500~2400 µs |
| 姿态传感器 | MPU6050，硬件 I²C 400 kHz |
| 工具链 | STM32CubeMX 6.18 + CMake 4.5 + Ninja 1.13 + arm-none-eabi-gcc 16.2 |
| 仓库 | https://github.com/qdx2008/ec-round2-260411221 |

## 构建

### 环境要求

| 组件 | 版本 | 说明 |
|---|---|---|
| STM32CubeMX | 6.18.1 | 生成工程；`.ioc` 已提交，可重新生成对照 |
| CMake | ≥ 3.22 | `CMakePresets.json` 定义 Debug / Release |
| Ninja | 任意较新版本 | 构建后端 |
| arm-none-eabi-gcc | 16.2.0 | MSYS2 `mingw-w64-ucrt-x86_64-arm-none-eabi-gcc` |

### 编译（干净目录可直接复现）

```bash
cmake --preset Debug
cmake --build --preset Debug
```

等价命令：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

产物：`build/Debug/ec-round2-260411221.elf`（实测 **0 警告**，FLASH 28912 B / RAM 2704 B）

### 烧录

调试器 **ST-Link（SWD）**，工具链 **OpenOCD**（任务书 2.2）。配置见 `.vscode/`。

```bash
cmake --build --preset Debug --target flash
```

等效 OpenOCD 命令：

```bash
openocd -f interface/stlink-dap.cfg \
        -c "transport select dapdirect_swd" \
        -f target/stm32f1x.cfg \
        -c "adapter speed 480" \
        -c "init" -c "halt" \
        -c "flash write_image erase build/Debug/ec-round2-260411221.elf" \
        -c "verify_image build/Debug/ec-round2-260411221.elf" \
        -c "exit"
```

## 接线表

引脚以 `.ioc` 为准。

| 功能 | 引脚 | 外设 | 说明 |
|---|---|---|---|
| 底座旋转 PWM | **PA6** | TIM3_CH1 | 50 Hz |
| 肩关节 PWM | **PA7** | TIM3_CH2 | 50 Hz |
| 肘关节 PWM | **PB0** | TIM3_CH3 | 50 Hz |
| 夹爪 PWM | **PB1** | TIM3_CH4 | 50 Hz |
| MPU6050 SCL | **PB6** | I2C1_SCL | 400 kHz，模块自带上拉 |
| MPU6050 SDA | **PB7** | I2C1_SDA | 400 kHz |
| 调试串口 TX | **PA9** | USART1_TX | 115200 8N1 |
| 调试串口 RX | **PA10** | USART1_RX | 115200 8N1 |
| USB D− | **PA11** | USB_FS | T5a 上报（预留）|
| USB D+ | **PA12** | USB_FS | |
| LED | **PC13** | GPIO 输出 | 低电平点亮 |
| 按键 | **PB12** | GPIO 输入 | 上拉，接 GND 触发 |
| 烧录 | PA13 / PA14 | SWD | ST-Link |
| 舵机电源 | 独立 5~6 V | — | **禁止从板载 3.3 V / 5 V 取电** |

### PWM 时序参数

```
TIM3 时钟   72 MHz
PSC = 71    → 计数频率 1 MHz（1 个计数 = 1 µs）
ARR = 19999 → 周期 20 ms，频率 50.000 Hz
脉宽范围    500 ~ 2400 µs（SG90 实测范围，避免顶死堵转）
```

已使能 **ARPE + OCxPE 预装载**：插补每 1 ms 更新 CCR，新值只在周期边界生效，避免产生毛刺脉冲。

## 通讯协议

实现遵循《任务书 附件一：通讯协议 V1.0》：

- 帧格式：`0xA5 | 类型(1) | 长度 N(1) | 载荷(N) | CRC8(1)`，多字节字段**小端**
- 校验：CRC8，多项式 `0x07`，初值 `0x00`，不反射、输出不异或
- 消息：`0x10` 状态上报(19B) / `0x20` 目标角度(11B) / `0x21` 模式切换 / `0x22` 急停 / `0x23` 心跳 / `0x24` 版本
- 实现：`protocol/` 目录（`crc8.c` / `frame.c` / `messages.c`），与传输层解耦（任务书 4.2）
- CRC8 与帧结构已用附件一给出的 **5 条示例帧**逐字节验证一致

链路层：`application/link.c` —— 25 Hz 状态上报、1 Hz 心跳、3 秒超时置位 bit5。

## 目录结构

```
ec-round2-260411221/
├── Core/                 # CubeMX 生成（仅 USER CODE 区可改）
├── Drivers/              # HAL / CMSIS
├── bsp/                  # 板级驱动：PWM、串口、GPIO
├── components/           # 器件驱动：MPU6050
├── application/          # 业务层：舵机、插补、回零、自检、姿态、链路、状态
├── protocol/             # 帧编解码、CRC8、消息定义（全工程唯一一份）
├── docs/                 # 设计说明、安全检查表、任务清单
├── cmake/                # CubeMX 生成的工具链文件
├── CMakeLists.txt        # 根 CMake（新增 .c 需登记 target_sources()）
├── CMakePresets.json     # Debug / Release 预设
└── *.ioc                 # CubeMX 工程文件
```

## 已实现任务

| 编号 | 任务 | 状态 |
|---|---|---|
| T0 | 板级自检（串口日志 / 复位原因 / LED 1 Hz / 按键）| ✅ |
| T1 | 单轴 PWM 驱动（四路 50 Hz、角度→脉宽映射参数化）| ✅ |
| T2 | 多轴联动插补（归一化梯形规划，四轴同起同停，1 kHz）| ✅ |
| T3 | 标定与限位（上电回零、软限位钳位、状态位）| ✅ |
| T4 | I²C 姿态检测（MPU6050、零偏校准、故障安全态）| ✅ 代码完成 |
| T5a | CDC 虚拟串口上报（协议层完成，传输层当前为 USART1）| ✅ 协议完成 |

## 实测记录

| 项目 | 结果 |
|---|---|
| 编译 | 0 警告，FLASH 28912 B / RAM 2704 B |
| PWM 频率 | 读回 TIM3 寄存器：PSC=71、ARR=19999、ARPE=1 → **50.000 Hz** |
| 脉宽范围 | CCR 实测 816~1406 µs，均在 500~2400 µs 内 |
| 串口自检 | 上电打印工程名、SYSCLK 72 MHz、复位原因 |
| 回零 | 上电 1.5 秒慢速回零至 90/35/90/70 |
| 已知问题 | SG90 带载保持时存在轻微抖动（模拟舵机无死区），已通过缩短保持时间、降低速度、自动卸力缓解 |

## AI 使用记录

见 [AI.MD](AI.MD)。每个 AI 参与的提交在 message 末尾带 `AI:` 与 `Verified:` 标记。

## 演示视频

见 `docs/提交说明.md` 中的链接（如采用视频提交方式）。
