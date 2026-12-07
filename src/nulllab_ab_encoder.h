#pragma once

#include <Arduino.h>

#include <cstdint>

#include "driver/gpio.h"
#include "freertos/task.h"

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
#include "driver/pulse_cnt.h"
#else
#include "driver/pcnt.h"
#endif

namespace nulllab {

/**
 * @~English
 * @brief AB (quadrature) encoder counter with a 64-bit count, built on ESP32 PCNT.
 *
 * The PCNT hardware counter is only 16 bits wide. This class extends it to
 * int64_t transparently: the count keeps growing across hardware wraps and,
 * in practice, never overflows — regardless of pulse rate or how long the
 * motor runs. All the work is handled internally; users only supply two GPIOs
 * and the phase relation.
 *
 * The decoding mode currently implemented is 1x: only the falling edge of
 * phase A is counted, and the level of phase B at that moment determines the
 * direction.
 *
 * @~Chinese
 * @brief 基于 ESP32 PCNT 的 AB（正交）编码器计数器，提供 64 位宽度的计数值。
 *
 * PCNT 硬件计数只有 16 位。本类将其透明地扩展为 int64_t：硬件回绕时计数自动
 * 连续累加，实际使用中无论脉冲频率多高、连续运行多久都不会溢出。所有工作由
 * 内部完成，用户只需提供两个 GPIO 和相位关系。
 *
 * 当前实现的解码模式为单倍频（1x）：只在 A 相下降沿计数，此刻 B 相的电平决定
 * 方向。
 */
class AbEncoder {
 public:
  enum PhaseRelation : uint8_t {
    kAPhaseLeads,  // 正转时 A 相领先于 B 相 / A leads B when rotating forward
    kBPhaseLeads,  // 正转时 B 相领先于 A 相 / B leads A when rotating forward
  };

  /**
   * @~English
   * @brief Constructor.
   * @param pin_a GPIO connected to encoder phase A.
   * @param pin_b GPIO connected to encoder phase B.
   * @param phase_relation Which phase leads when the motor rotates forward;
   *        use the complementary value if the count runs backwards.
   *
   * @~Chinese
   * @brief 构造函数。
   * @param pin_a 连接编码器 A 相的 GPIO。
   * @param pin_b 连接编码器 B 相的 GPIO。
   * @param phase_relation 正转时哪一相领先；若计数值方向相反，传相反值即可。
   */
  explicit AbEncoder(gpio_num_t pin_a, gpio_num_t pin_b, PhaseRelation phase_relation);

  /**
   * @~English
   * @brief Destructor; stops counting and releases the hardware resources.
   * @~Chinese
   * @brief 析构函数，停止计数并释放硬件资源。
   */
  ~AbEncoder();

  /**
   * @~English
   * @brief Set up the encoder hardware. Call once before Start().
   *
   * Repeated calls are ignored.
   *
   * @~Chinese
   * @brief 初始化编码器硬件，需在 Start() 之前调用一次。
   *
   * 重复调用会被忽略。
   */
  void Init();

  /**
   * @~English
   * @brief Read the current encoder count.
   * @return int64_t The 64-bit count. The returned value is always consistent
   *         and never torn.
   * @~Chinese
   * @brief 读取当前编码器计数值。
   * @return int64_t 64 位计数值，始终一致、不割裂。
   */
  int64_t count() const;

  /**
   * @~English
   * @brief Set the current encoder count.
   *
   * Takes effect immediately; counting continues without stopping. Useful for
   * zeroing the count or establishing a reference position.
   *
   * @~Chinese
   * @brief 设置当前编码器计数值。
   *
   * 新值立即生效，计数不中断。常用于清零或设定参考位置。
   */
  void set_count(int64_t count);

  /**
   * @~English
   * @brief Start counting.
   * @~Chinese
   * @brief 开始计数。
   */
  void Start();

  /**
   * @~English
   * @brief Stop counting.
   * @~Chinese
   * @brief 停止计数。
   */
  void Stop();

 private:
  static constexpr int kHighLimit = 32767;
  static constexpr int kLowLimit = -32768;
  static constexpr int kWatermark = kHighLimit / 2;

  AbEncoder(const AbEncoder&) = delete;
  AbEncoder& operator=(const AbEncoder&) = delete;
  AbEncoder(AbEncoder&&) = delete;
  AbEncoder& operator=(AbEncoder&&) = delete;

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  static bool OnReachV3(pcnt_unit_handle_t unit, const pcnt_watch_event_data_t*, void* user_ctx);
  bool OnReach(pcnt_unit_handle_t unit);
#else
  static void OnReachV2(void* arg);
  void OnReach();
#endif

  const gpio_num_t pin_a_;
  const gpio_num_t pin_b_;
  const PhaseRelation phase_relation_;
  mutable portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  int64_t base_count_ = 0;
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  pcnt_unit_handle_t pcnt_unit_{};
  pcnt_channel_handle_t pcnt_channel_{};
#else
  pcnt_unit_t pcnt_unit_{PCNT_UNIT_MAX};
#endif
};

}  // namespace nulllab
