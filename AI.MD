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
| 1 | 2026-11-30 | `README.md`、`.gitignore`、`AI.MD`、`docs/设计说明.md`、`docs/供电与接口安全检查表.md`、`docs/任务清单.md` | 依据任务书生成仓库骨架与文档模板（构建说明、接线表、协议摘要、采购清单、安全检查表） | 采用 | 人工逐条对照任务书 5.1 / 1.5 / 附件一 / 附件三 核对 | `fbe2758` |
| 2 | 2026-12-01 | `bsp/bsp_pwm.c`、`bsp/bsp_pwm.h`、`application/servo.c`、`application/servo.h`、`application/servo_config.h`、`application/interp.c`、`application/interp.h`、`Core/Src/main.c`、`Core/Src/stm32f1xx_it.c`、`CMakeLists.txt` | 舵机驱动分层（bsp/application）、角度到脉宽映射、软限位钳位、四轴同步梯形速度插补、1 ms 节拍挂载与演示动作序列 | 采用 | `cmake --preset Debug && cmake --build --preset Debug` 编译通过，0 警告；FLASH 11844 B / RAM 2192 B；人工核对脉宽上限 2400 µs 与软限位钳位逻辑 | `4130b55` |
| 3 | 2026-12-01 | `bsp/bsp_uart.c`、`bsp/bsp_uart.h`、`bsp/bsp_gpio.c`、`bsp/bsp_gpio.h`、`application/selfcheck.c`、`application/selfcheck.h`、`Core/Src/main.c`、`CMakeLists.txt` | T0 板级自检：USART1 格式化日志（工程名/时钟/复位原因）、复位标志解析、LED 1 Hz 闪烁、按键 20 ms 消抖翻转 | 采用 | 编译通过 0 警告，FLASH 18640 B / RAM 2536 B；核对 USART1 参数为 115200 8N1；串口实际输出待上电验证 | `{{CODE_COMMIT}}` |

## 3. 未采用的部分

| 方案 | 放弃原因 |
|---|---|
| 将 PWM 分辨率提高到 0.347 µs（TIM3 PSC=24 / ARR=57599） | 经评估，SG90 机械精度（死区数微秒、重复定位 ±1°）无法利用更细分辨率；且需同步修改角度换算系数，改动风险大于收益。最终保持 PSC=71 / ARR=19999（1 µs/计数），实测脉宽偏差 ≤ 2 µs，满足 T1 判据 |
| 通过 printf 重定向（`_write`）输出日志 | 会与 newlib 的 syscalls 实现冲突且增加链接复杂度；改用 `BSP_LOG()` 内部 `vsnprintf` + 阻塞发送，行为更可控 |

## 4. 声明

本人能够解释每一处与 AI 相关的代码，包括原理、边界条件与失效表现。

- 姓名：曲东旭
- 学号：260411221
