# Nulllab AB Encoder Arduino Lib

[English](README.md) | 简体中文

## 概述

**Nulllab AB Encoder Arduino Lib**（`nulllab_ab_encoder`）是用于 ESP32 开发板上 AB（正交）增量编码器的 Arduino 库。它基于 ESP32 的 PCNT 外设，提供 64 位计数值，在任何实际转速和运行时间下都不会溢出。

主要能力：

- **64 位计数**：硬件计数被透明扩展为 `int64_t`，无论脉冲频率多高、运行多久都不会回绕；
- **读数一致**：`count()` 始终返回一致、不割裂的数值；
- **接线简单**：只需两个 GPIO 和一个相位关系参数；
- **使用简单 C++ 库**：包含一个头文件、创建一个对象即可，Arduino IDE 会自动编译源文件。

> 需要 **ESP32 Arduino 内核**（ESP32 / ESP32-S3 / ESP32-C3 / ESP32-P4 等），不支持 AVR 或其它架构。

## 前置条件

- AB（正交）增量编码器；
- ESP32 系列开发板。

### 接线

把编码器的 A、B 输出接到两个 GPIO，作为构造函数的 `pin_a`、`pin_b`。示例中第一个编码器的接法如下：

| 编码器信号 | ESP32 开发板 |
| ---------- | ------------ |
| A          | GPIO 18      |
| B          | GPIO 19      |
| GND        | GND          |
| VCC        | 按编码器规格 |

多个编码器可同时使用，各自使用独立的 GPIO 对。

## 安装

通过 Arduino 库管理器安装：

1. 打开 Arduino IDE，依次进入 **工具 → 管理库**（Tools → Manage Libraries）；
2. 搜索 `nulllab_ab_encoder` 并安装；
3. 选择 ESP32 开发板，如提示则安装 ESP32 Arduino 内核；
4. 在工程中 `#include "nulllab_ab_encoder.h"` 即可使用。

示例通过 [cyfney-cpp](https://github.com/cyfney/cyfney-cpp-arduino) 输出日志（用到 `CLOGI`），若要原样编译示例请一并安装；库本身只需要 ESP32 内核。

> 若使用 arduino-cli 或 PlatformIO，请在编译前安装本库（示例还需 cyfney-cpp）。

## 示例

`examples/ab_encoder/ab_encoder.ino` 对四个编码器计数，并定时打印四路数值，建议从这里入手。可在 Arduino IDE 中通过 **文件 → 示例 → nulllab_ab_encoder → ab_encoder** 打开，或直接查看源码：[examples/ab_encoder/ab_encoder.ino](examples/ab_encoder/ab_encoder.ino)。

### 工作流程

- `setup()` 以 115200 bps 启动串口，然后对四个 `AbEncoder` 对象分别调用 `Init()` 和 `Start()`；
- `loop()` 调用四个对象的 `count()`，每 50 ms 打印一次。

### 预期串口输出（115200 bps）

```text
00.00.00.000 I ab_encoder.ino:14 setup] ab_encoder demo
00.00.00.002 I ab_encoder.ino:15 setup] ESP_ARDUINO_VERSION: 3.3.10
00.00.00.003 I ab_encoder.ino:31 loop] count: 0, 0, 0, 0
00.00.00.053 I ab_encoder.ino:31 loop] count: 1, 0, -2, 0
...
```

> 上述数值仅为示意。日志格式（时间戳、级别、源码行）来自 cyf 的日志模块。

## 配置与 API

### 构造函数

```cpp
nulllab::AbEncoder encoder(pin_a, pin_b, phase_relation);
```

| 参数 | 说明 |
| :--- | :--- |
| `pin_a` | 连接编码器 A 相的 GPIO |
| `pin_b` | 连接编码器 B 相的 GPIO |
| `phase_relation` | 正转时 A 相超前 B 相则传 `kAPhaseLeads`，否则传 `kBPhaseLeads` |

### 计数方式

采用单倍频（1x）解码：只在 A 相下降沿计一次数，此刻 B 相电平决定方向。因此每转计数值等于编码器 A 相的线数。

### API

| 方法 | 说明 |
| :--- | :--- |
| `AbEncoder(pin_a, pin_b, phase_relation)` | 构造函数，参数见上表 |
| `Init()` | 初始化编码器，`Start()` 之前调用一次 |
| `Start()` | 开始计数 |
| `Stop()` | 停止计数 |
| `count() const` | 返回当前 64 位计数值 |
| `set_count(count)` | 设置当前计数值，计数不中断 |

完整 API 参考见头文件：[src/nulllab_ab_encoder.h](src/nulllab_ab_encoder.h)。

## 故障排查

**Q：电机正转时计数方向反了？**

交换相位关系：把 `kAPhaseLeads` 改成 `kBPhaseLeads`，或反之。

**Q：计数一直是 0？**

检查 A、B 是否接到构造函数传入的 GPIO，`Init()` 和 `Start()` 是否都调用了，信号电平是否匹配板卡逻辑电平。

**Q：编译报 PCNT / `driver/pulse_cnt.h` 相关错误？**

本库需要 ESP32 Arduino 内核，请选择 ESP32 系列开发板；AVR 等架构无法编译。

**Q：串口监视器没有输出？**

示例使用 115200 bps 波特率，请确保串口监视器设置一致。

## 许可证

本项目基于 [MIT License](LICENSE) 发布。
