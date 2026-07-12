# F4LEDTest - STM32F407 编码器与光电传感器综合测试

基于 STM32F407ZGT6 的传感器信号采集与 LED 指示项目，同时接入 **EC11 旋转编码器**和**光电传感器模块**，通过串口实时输出采集数据。

## 硬件平台

| 项目 | 规格 |
|---|---|
| MCU | STM32F407ZGT6 (Cortex-M4, 168MHz 能力，本工程运行 @72MHz) |
| 封装 | LQFP144 |
| 调试接口 | SWD (PA13-SWDIO, PA14-SWCLK) |
| 外部晶振 | HSE 25MHz, LSE 32.768kHz |
| HAL 库 | STM32Cube FW_F4 V1.28.3 |
| 构建系统 | CMake + Ninja + arm-none-eabi-gcc |

## 外设接线

| 外设 | 引脚 | 说明 |
|---|---|---|
| **EC11 编码器 A 相** | PA0 (TIM2_CH1) | 旋转编码器信号 |
| **EC11 编码器 B 相** | PA1 (TIM2_CH2) | 旋转编码器信号 |
| **光电传感器** | PB4 | 下降沿触发，内部上拉 |
| **串口 UART4 TX** | PC10 | 115200-8-N-1 |
| **串口 UART4 RX** | PC11 | 115200-8-N-1 |
| **LED1 (F9)** | PF9 | 低电平点亮，编码器/光电共用 |
| **LED2 (F10)** | PF10 | 低电平点亮，系统心跳指示 |

## 功能说明

### 1. 旋转编码器 (TIM2 编码器模式)

- **模式**: TI12 双边沿计数，仅响应上升沿
- **去抖**: 静默确认法，脉冲停止 25ms 后提交净累计值
- **计数**: 仅累加（正转），0~20 循环
- **串口**: 每确认一步输出 `ENC=<count>`
- **LED**: 每步闪 PF9 80ms

### 2. 光电传感器 (PB4 下降沿检测)

- **触发**: 下降沿计数，内部上拉保持空闲高电平
- **串口**: 每次下降沿输出 `PB=<count>`
- **触发阈值**: 累计 >5 次 → PF9 常亮 1 秒 → 计数归零

### 3. LED 指示

| LED | 行为 | 含义 |
|---|---|---|
| PF9 (共享) | 编码器步进时闪 80ms | 编码器正转指示 |
| PF9 (共享) | 光电计数 >5 时常亮 1s | 光电触发告警 |
| PF10 | 每 2s 亮 100ms | 系统心跳，正常运行 |

> PF9 冲突时，光电触发（1s 常亮）优先级高于编码器闪烁。

### 4. 串口输出格式

```
ENC=1      ← 编码器正转一步
PB=1       ← 光电传感器第 1 次触发
PB=2
...
PB=6       ← 超过 5 次，PF9 亮 1 秒
ENC=2
```

## 构建与烧录

### 前提

- `arm-none-eabi-gcc` 工具链
- CMake ≥ 3.22
- Ninja 构建工具
- STM32CubeProgrammer 或 OpenOCD（烧录用）

### 构建

```bash
cmake --preset Debug
cmake --build --preset Debug
```

### 烧录（STM32CubeProgrammer）

```bash
STM32_Programmer_CLI -c port=SWD -w build/Debug/F4LEDTest.elf -v -rst
```

## 项目结构

```
F4LEDTest/
├── F4LEDTest.ioc              # STM32CubeMX 项目配置
├── CMakeLists.txt              # 顶层 CMake 构建
├── CMakePresets.json           # Debug / Release 预设
├── STM32F407XX_FLASH.ld        # 链接脚本 (1024K Flash / 128K RAM)
├── startup_stm32f407xx.s       # 启动汇编
├── Core/
│   ├── Inc/                    # 头文件
│   │   ├── main.h
│   │   ├── gpio.h / tim.h / usart.h
│   │   └── stm32f4xx_hal_conf.h
│   └── Src/                    # 源文件
│       ├── main.c              # 主逻辑（编码器+光电+LED+串口）
│       ├── gpio.c / tim.c / usart.c
│       └── stm32f4xx_it.c
├── Drivers/
│   ├── CMSIS/
│   └── STM32F4xx_HAL_Driver/
└── cmake/
    ├── gcc-arm-none-eabi.cmake # GCC 交叉编译工具链
    └── stm32cubemx/CMakeLists.txt
```

## 许可

基于 STM32CubeMX 生成，使用 STMicroelectronics HAL 库。
