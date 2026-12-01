# ec-round2-260411221

CVIR 机甲大师 2026 电控组二轮考核提交仓库
**四自由度舵机机械臂**（底座旋转 / 肩 / 肘 / 夹爪）

| 项目 | 内容 |
|---|---|
| 学号 | 260411221 |
| 主控 | STM32F103C8T6（64 KB Flash / 20 KB SRAM，USB FS Device）|
| 舵机 | SG90 × 4，50 Hz PWM，500~2500 µs |
| 姿态传感器 | MPU6050，硬件 I²C 400 kHz |
| 上位机 | 实验室提供（CDC / Custom HID 双链路）|

## 构建

### 环境要求

| 组件 | 版本 | 说明 |
|---|---|---|
| STM32CubeMX | 6.18.1 | 生成工程；`.ioc` 已提交，可重新生成对照 |
| CMake | 3.22+ | `CMakePresets.json` 定义 Debug / Release |
| Ninja | 任意较新版本 | 构建后端 |
| arm-none-eabi-gcc | 待填写 | 推荐 STM32CubeCLT 自带版本 |

### 编译（干净目录可直接复现）

```bash
cmake --preset Release
cmake --build --preset Release
```

未使用预设时的等价命令：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### 烧录

调试器 **ST-Link（SWD）**，工具链 **OpenOCD**（任务书 2.2），相关配置见 `.vscode/`。

一条命令烧录（先构建，再烧录并校验）：

```bash
cmake --build --preset Debug --target flash
```

等效的 OpenOCD 命令（本机实测参数，速度为 100 kHz 以兼容 ST-Link 克隆）：

```bash
openocd -f interface/stlink-dap.cfg \
        -c "transport select dapdirect_swd" \
        -f target/stm32f1x.cfg \
        -c "reset_config none" -c "adapter speed 100" \
        -c "init" -c "halt" \
        -c "flash write_image erase build/Debug/ec-round2-260411221.elf" \
        -c "verify_image build/Debug/ec-round2-260411221.elf" \
        -c "exit"
```

> 注：本机 ST-Link 的 NRST 未接线，OpenOCD 无法软复位目标，因此 **烧录完成后需按一下板子 RESET 键**（或断电重上）运行新固件。

### VS Code 工作流

打开仓库文件夹后：

| 操作 | 快捷键 |
|---|---|
| 构建 Debug | `Ctrl + Shift + B` |
| 构建 Release / 烧录 | `Ctrl + Shift + P` → `Tasks: Run Task` → 选择 |
| 调试（Cortex-Debug） | `F5`，需安装 `Cortex-Debug` 扩展 |


## 接线表

> 引脚分配以 `.ioc` 为准，此处为总览，详细电气说明见 `docs/设计说明.md`。

| 功能 | 引脚 | 外设 | 备注 |
|---|---|---|---|
| 底座旋转 PWM | 待填写 | TIMx_CHx | 50 Hz |
| 肩关节 PWM | 待填写 | TIMx_CHx | 50 Hz |
| 肘关节 PWM | 待填写 | TIMx_CHx | 50 Hz |
| 夹爪 PWM | 待填写 | TIMx_CHx | 50 Hz |
| MPU6050 SCL | 待填写 | I2C1_SCL | 400 kHz，上拉 |
| MPU6050 SDA | 待填写 | I2C1_SDA | 400 kHz，上拉 |
| 调试串口 TX/RX | 待填写 | USART1 | 115200 8N1 |
| USB D− / D+ | PA11 / PA12 | USB_FS | 全速 Device |
| 按键 | 待填写 | GPIO 输入 | 上拉，翻转 LED |
| LED | 待填写 | GPIO 输出 | 1 Hz 闪烁 |
| 舵机电源 | 独立 5~6 V | — | **禁止**从板载 3.3 V / 5 V 取电 |

## 通讯协议

实现遵循《任务书 附件一：通讯协议 V1.0》，要点：

- 帧格式：`0xA5 | 类型(1) | 长度 N(1) | 载荷(N) | CRC8(1)`，多字节字段**小端**
- 校验：CRC8，多项式 `0x07`，初值 `0x00`，不反射、输出不异或
- 消息：`0x10` 状态上报(19B) / `0x20` 目标角度(11B) / `0x21` 模式切换 / `0x22` 急停 / `0x23` 心跳 / `0x24` 版本
- 传输层：CDC 为变长字节流；Custom HID 每帧固定 64 字节、报告 ID 为 0，一次传输只放一帧
- **协议解析代码只有一份**，与传输层解耦（`bsp_usb_cdc.c` / `bsp_usb_hid.c` 各自实现发送与轮询接口）

代码位置：`protocol/`（帧编解码、CRC8、消息表）。

## 演示视频

待补充（提交后在此填写链接）。

## AI 使用记录

本仓库的 AI 使用情况记录于 [AI.MD](AI.MD)，每个 AI 参与的提交在 message 末尾带 `AI:` 与 `Verified:` 标记。

## 目录结构

```
ec-round2-260411221/
├── Core/                 # CubeMX 生成，仅 USER CODE 区可改
├── Drivers/              # HAL / CMSIS
├── application/          # 任务与行为层：标定、插补、状态机
├── bsp/                  # 板级驱动：PWM、I2C、USART、GPIO、定时器、USB 传输层
├── components/           # 可复用组件：PID、MPU6050 驱动、算法
├── protocol/             # 帧编解码、CRC8、上位机通讯（全工程唯一一份）
├── docs/                 # 设计说明、供电与接口安全检查表、状态机图
├── cmake/                # CubeMX 生成的工具链文件
├── CMakeLists.txt        # 根 CMake，新增 .c 需登记到 target_sources()
├── CMakePresets.json     # Debug / Release 预设
└── *.ioc                 # CubeMX 工程文件，必须提交
```
