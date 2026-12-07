#include "nulllab_ab_encoder.h"

namespace nulllab {

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)

AbEncoder::AbEncoder(gpio_num_t pin_a, gpio_num_t pin_b, PhaseRelation phase_relation)
    : pin_a_(pin_a), pin_b_(pin_b), phase_relation_(phase_relation) {}

AbEncoder::~AbEncoder() {
  if (!pcnt_unit_) {
    return;
  }

  // Stop the hardware counter first so no new watch events are generated.
  ESP_ERROR_CHECK(pcnt_unit_stop(pcnt_unit_));

  // Disable the interrupt service before touching the callback.
  ESP_ERROR_CHECK(pcnt_unit_disable(pcnt_unit_));

  // Unregister the callback while holding the shared spinlock.
  esp_err_t unregister_err;
  taskENTER_CRITICAL(&lock_);
  pcnt_event_callbacks_t cbs{};
  unregister_err = pcnt_unit_register_event_callbacks(pcnt_unit_, &cbs, nullptr);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(unregister_err);

  if (pcnt_channel_) {
    ESP_ERROR_CHECK(pcnt_del_channel(pcnt_channel_));
    pcnt_channel_ = nullptr;
  }
  ESP_ERROR_CHECK(pcnt_del_unit(pcnt_unit_));
  pcnt_unit_ = nullptr;
}

void AbEncoder::Init() {
  if (pcnt_unit_) {
    return;
  }

  pcnt_unit_config_t unit_config{};
  unit_config.high_limit = kHighLimit;
  unit_config.low_limit = kLowLimit;
  unit_config.flags.accum_count = 0;
  ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &pcnt_unit_));

  ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit_, kWatermark));
  ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit_, -kWatermark));

  pcnt_event_callbacks_t cbs = {
      .on_reach = OnReachV3,
  };
  ESP_ERROR_CHECK(pcnt_unit_clear_count(pcnt_unit_));
  ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(pcnt_unit_, &cbs, this));

  pcnt_chan_config_t chan_config{};
  chan_config.edge_gpio_num = pin_a_;
  chan_config.level_gpio_num = pin_b_;
  ESP_ERROR_CHECK(pcnt_new_channel(pcnt_unit_, &chan_config, &pcnt_channel_));

  ESP_ERROR_CHECK(
      pcnt_channel_set_edge_action(pcnt_channel_, PCNT_CHANNEL_EDGE_ACTION_HOLD, PCNT_CHANNEL_EDGE_ACTION_INCREASE));

  if (phase_relation_ == kAPhaseLeads) {
    ESP_ERROR_CHECK(
        pcnt_channel_set_level_action(pcnt_channel_, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
  } else {
    ESP_ERROR_CHECK(
        pcnt_channel_set_level_action(pcnt_channel_, PCNT_CHANNEL_LEVEL_ACTION_INVERSE, PCNT_CHANNEL_LEVEL_ACTION_KEEP));
  }

  pcnt_glitch_filter_config_t filter_config{};
  filter_config.max_glitch_ns = 1000;
  ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(pcnt_unit_, &filter_config));

  ESP_ERROR_CHECK(pcnt_unit_enable(pcnt_unit_));
}

int64_t AbEncoder::count() const {
  esp_err_t err;
  int64_t value;
  taskENTER_CRITICAL(&lock_);
  int raw = 0;
  err = pcnt_unit_get_count(pcnt_unit_, &raw);
  value = base_count_ + static_cast<int64_t>(raw);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
  return value;
}

void AbEncoder::set_count(int64_t count) {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  base_count_ = count;
  err = pcnt_unit_clear_count(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

void AbEncoder::Start() {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  err = pcnt_unit_start(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

void AbEncoder::Stop() {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  err = pcnt_unit_stop(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

bool AbEncoder::OnReachV3(pcnt_unit_handle_t unit, const pcnt_watch_event_data_t*, void* user_ctx) {
  if (!user_ctx) {
    return false;
  }
  return reinterpret_cast<AbEncoder*>(user_ctx)->OnReach(unit);
}

bool AbEncoder::OnReach(pcnt_unit_handle_t unit) {
  esp_err_t err_get;
  esp_err_t err_clear;
  taskENTER_CRITICAL_ISR(&lock_);

  int raw = 0;
  err_get = pcnt_unit_get_count(unit, &raw);
  base_count_ += static_cast<int64_t>(raw);
  err_clear = pcnt_unit_clear_count(unit);

  taskEXIT_CRITICAL_ISR(&lock_);

  ESP_ERROR_CHECK(err_get);
  ESP_ERROR_CHECK(err_clear);
  return false;
}

#else

namespace {

struct LegacyState {
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  bool unit_used[PCNT_UNIT_MAX] = {};
  bool isr_service_ready = false;
};

LegacyState g_legacy;

pcnt_unit_t AllocateUnit() {
  pcnt_unit_t result = PCNT_UNIT_MAX;
  taskENTER_CRITICAL(&g_legacy.mux);
  for (int i = 0; i < PCNT_UNIT_MAX; ++i) {
    if (!g_legacy.unit_used[i]) {
      g_legacy.unit_used[i] = true;
      result = static_cast<pcnt_unit_t>(i);
      break;
    }
  }
  taskEXIT_CRITICAL(&g_legacy.mux);
  return result;
}

void ReleaseUnit(pcnt_unit_t unit) {
  taskENTER_CRITICAL(&g_legacy.mux);
  if (unit < PCNT_UNIT_MAX) {
    g_legacy.unit_used[unit] = false;
  }
  taskEXIT_CRITICAL(&g_legacy.mux);
}

void EnsureIsrService() {
  bool need_install = false;
  taskENTER_CRITICAL(&g_legacy.mux);
  if (!g_legacy.isr_service_ready) {
    g_legacy.isr_service_ready = true;
    need_install = true;
  }
  taskEXIT_CRITICAL(&g_legacy.mux);
  if (need_install) {
    ESP_ERROR_CHECK(pcnt_isr_service_install(0));
  }
}

}  // namespace

AbEncoder::AbEncoder(gpio_num_t pin_a, gpio_num_t pin_b, PhaseRelation phase_relation)
    : pin_a_(pin_a), pin_b_(pin_b), phase_relation_(phase_relation) {}

AbEncoder::~AbEncoder() {
  if (pcnt_unit_ == PCNT_UNIT_MAX) {
    return;
  }

  ESP_ERROR_CHECK(pcnt_counter_pause(pcnt_unit_));
  ESP_ERROR_CHECK(pcnt_intr_disable(pcnt_unit_));
  ESP_ERROR_CHECK(pcnt_isr_handler_remove(pcnt_unit_));
  ESP_ERROR_CHECK(pcnt_event_disable(pcnt_unit_, PCNT_EVT_THRES_0));
  ESP_ERROR_CHECK(pcnt_event_disable(pcnt_unit_, PCNT_EVT_THRES_1));
  ReleaseUnit(pcnt_unit_);
  pcnt_unit_ = PCNT_UNIT_MAX;
}

void AbEncoder::Init() {
  if (pcnt_unit_ != PCNT_UNIT_MAX) {
    return;
  }

  pcnt_unit_ = AllocateUnit();
  if (pcnt_unit_ == PCNT_UNIT_MAX) {
    ESP_ERROR_CHECK(ESP_ERR_NOT_FOUND);
    return;
  }

  pcnt_config_t cfg{};
  cfg.pulse_gpio_num = static_cast<int>(pin_a_);
  cfg.ctrl_gpio_num = static_cast<int>(pin_b_);
  cfg.unit = pcnt_unit_;
  cfg.channel = PCNT_CHANNEL_0;
  cfg.pos_mode = PCNT_COUNT_DIS;
  cfg.neg_mode = PCNT_COUNT_INC;
  cfg.counter_h_lim = kHighLimit;
  cfg.counter_l_lim = kLowLimit;
  if (phase_relation_ == kAPhaseLeads) {
    cfg.hctrl_mode = PCNT_MODE_KEEP;
    cfg.lctrl_mode = PCNT_MODE_REVERSE;
  } else {
    cfg.hctrl_mode = PCNT_MODE_REVERSE;
    cfg.lctrl_mode = PCNT_MODE_KEEP;
  }
  ESP_ERROR_CHECK(pcnt_unit_config(&cfg));

  // Glitch filter: 1000 ns at 80 MHz APB ≈ 80 cycles (10-bit register).
  ESP_ERROR_CHECK(pcnt_set_filter_value(pcnt_unit_, 80));
  ESP_ERROR_CHECK(pcnt_filter_enable(pcnt_unit_));

  ESP_ERROR_CHECK(pcnt_set_event_value(pcnt_unit_, PCNT_EVT_THRES_0, kWatermark));
  ESP_ERROR_CHECK(pcnt_set_event_value(pcnt_unit_, PCNT_EVT_THRES_1, -kWatermark));
  ESP_ERROR_CHECK(pcnt_event_enable(pcnt_unit_, PCNT_EVT_THRES_0));
  ESP_ERROR_CHECK(pcnt_event_enable(pcnt_unit_, PCNT_EVT_THRES_1));
  ESP_ERROR_CHECK(pcnt_counter_clear(pcnt_unit_));

  EnsureIsrService();
  ESP_ERROR_CHECK(pcnt_isr_handler_add(pcnt_unit_, OnReachV2, this));
}

int64_t AbEncoder::count() const {
  esp_err_t err;
  int64_t value;
  taskENTER_CRITICAL(&lock_);
  int16_t raw = 0;
  err = pcnt_get_counter_value(pcnt_unit_, &raw);
  value = base_count_ + static_cast<int64_t>(raw);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
  return value;
}

void AbEncoder::set_count(int64_t count) {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  base_count_ = count;
  err = pcnt_counter_clear(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

void AbEncoder::Start() {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  err = pcnt_counter_resume(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

void AbEncoder::Stop() {
  esp_err_t err;
  taskENTER_CRITICAL(&lock_);
  err = pcnt_counter_pause(pcnt_unit_);
  taskEXIT_CRITICAL(&lock_);
  ESP_ERROR_CHECK(err);
}

void AbEncoder::OnReachV2(void* arg) {
  if (!arg) {
    return;
  }
  reinterpret_cast<AbEncoder*>(arg)->OnReach();
}

void AbEncoder::OnReach() {
  esp_err_t err_get;
  esp_err_t err_clear;
  taskENTER_CRITICAL_ISR(&lock_);

  int16_t raw = 0;
  err_get = pcnt_get_counter_value(pcnt_unit_, &raw);
  base_count_ += static_cast<int64_t>(raw);
  err_clear = pcnt_counter_clear(pcnt_unit_);

  taskEXIT_CRITICAL_ISR(&lock_);

  ESP_ERROR_CHECK(err_get);
  ESP_ERROR_CHECK(err_clear);
}

#endif

}  // namespace nulllab
