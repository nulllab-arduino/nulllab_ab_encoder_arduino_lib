# Nulllab AB Encoder Arduino Lib

English | [简体中文](README.zh-CN.md)

## Overview

**Nulllab AB Encoder Arduino Lib** (`nulllab_ab_encoder`) is an Arduino library for AB (quadrature) incremental encoders on ESP32 boards. Built on the ESP32 PCNT peripheral, it provides a 64-bit count that keeps accumulating without overflow — at any practical speed and over any practical runtime.

Key features:

- **64-bit count**: the hardware counter is transparently extended to `int64_t`; in practice it never wraps, regardless of pulse rate or how long the motor runs;
- **Consistent reads**: `count()` always returns a coherent snapshot, so concurrent interrupts never split a value;
- **Minimal setup**: two GPIOs and one phase-relation value are all you need;
- **Simple C++ library**: include one header and create an object; the Arduino IDE compiles the source file for you.

> Requires the **ESP32 Arduino core** (ESP32 / ESP32-S3 / ESP32-C3 / ESP32-P4, etc.). Not available on AVR or other architectures.

## Hardware Requirements

- An AB (quadrature) incremental encoder;
- An ESP32-family board.

### Wiring

Connect the encoder's A and B outputs to two GPIOs and pass them to the constructor as `pin_a` and `pin_b`. For example, the first encoder in the bundled example uses:

| Encoder signal | ESP32 board |
| -------------- | ----------- |
| A              | GPIO 18     |
| B              | GPIO 19     |
| GND            | GND         |
| VCC            | per encoder spec |

Multiple encoders can be used at once, each with its own GPIO pair.

## Installation

Install the library through the Arduino Library Manager:

1. In the Arduino IDE, open **Tools → Manage Libraries**;
2. Search for `nulllab_ab_encoder` and install it;
3. Select an ESP32 board and install the ESP32 Arduino core if prompted;
4. `#include "nulllab_ab_encoder.h"` in your sketch to start using it.

The example logs through [cyfney-cpp](https://github.com/cyfney/cyfney-cpp-arduino); install it if you want to build the example as-is (`CLOGI`). The library itself only needs the ESP32 core.

> If you use arduino-cli or PlatformIO, install this library (and cyfney-cpp for the example) before compiling.

## Example

The bundled example `examples/ab_encoder/ab_encoder.ino` counts four encoders and prints all four values periodically. Open it in the Arduino IDE via **File → Examples → nulllab_ab_encoder → ab_encoder**, or browse the source directly: [examples/ab_encoder/ab_encoder.ino](examples/ab_encoder/ab_encoder.ino).

### How it works

- `setup()` starts the serial port at 115200 bps, then calls `Init()` and `Start()` on each of the four `AbEncoder` objects;
- `loop()` calls `count()` on all four objects and prints the values every 50 ms.

### Expected serial output (115200 bps)

```text
00.00.00.000 I ab_encoder.ino:14 setup] ab_encoder demo
00.00.00.002 I ab_encoder.ino:15 setup] ESP_ARDUINO_VERSION: 3.3.10
00.00.00.003 I ab_encoder.ino:31 loop] count: 0, 0, 0, 0
00.00.00.053 I ab_encoder.ino:31 loop] count: 1, 0, -2, 0
...
```

> The numbers above are illustrative only. The log format (timestamp, level, source line) comes from cyf's logging module.

## Configuration and API

### Constructor

```cpp
nulllab::AbEncoder encoder(pin_a, pin_b, phase_relation);
```

| Parameter | Description |
| --------- | ----------- |
| `pin_a` | GPIO connected to encoder phase A |
| `pin_b` | GPIO connected to encoder phase B |
| `phase_relation` | `kAPhaseLeads` if phase A leads B on forward rotation, otherwise `kBPhaseLeads` |

### Counting behavior

The library uses 1x decoding: one count per full cycle of phase A, taken on its falling edge. Phase B at that instant decides the direction. With this mode, counts per revolution equals the encoder's A-phase line count.

### API

| Method | Description |
| ------ | ----------- |
| `AbEncoder(pin_a, pin_b, phase_relation)` | Constructor; see table above |
| `Init()` | Set up the encoder. Call once before `Start()` |
| `Start()` | Start counting |
| `Stop()` | Stop counting |
| `count() const` | Return the current 64-bit count |
| `set_count(count)` | Set the current count; counting continues |

For the full API reference, see the header file: [src/nulllab_ab_encoder.h](src/nulllab_ab_encoder.h).

## Troubleshooting

**Q: The count goes the wrong way when the motor rotates forward?**

Swap the phase relation: use `kBPhaseLeads` instead of `kAPhaseLeads` (or vice versa).

**Q: The count stays at zero?**

Check that A and B are wired to the GPIOs passed to the constructor, that `Init()` and `Start()` were both called, and that the signal levels match the board's logic voltage.

**Q: Compile error about PCNT / `driver/pulse_cnt.h`?**

This library requires the ESP32 Arduino core. Select an ESP32-family board; it will not compile on AVR or other architectures.

**Q: Nothing at all on the serial monitor?**

The example uses a 115200 bps baud rate — make sure the serial monitor matches.

## License

This project is released under the [MIT License](LICENSE).
