#include "cyf.h"  // Triggers Arduino IDE to locate cyfney-cpp (used by CLOGI below)
#include "cyf/log.h"
#include "nulllab_ab_encoder.h"

namespace {
nulllab::AbEncoder g_encoder_0(GPIO_NUM_18, GPIO_NUM_19, nulllab::AbEncoder::kAPhaseLeads);
nulllab::AbEncoder g_encoder_1(GPIO_NUM_5, GPIO_NUM_23, nulllab::AbEncoder::kAPhaseLeads);
nulllab::AbEncoder g_encoder_2(GPIO_NUM_35, GPIO_NUM_36, nulllab::AbEncoder::kAPhaseLeads);
nulllab::AbEncoder g_encoder_3(GPIO_NUM_34, GPIO_NUM_39, nulllab::AbEncoder::kAPhaseLeads);
}  // namespace

void setup() {
  Serial.begin(115200);
  CLOGI("ab_encoder demo");
  CLOGI("ESP_ARDUINO_VERSION: %d.%d.%d", ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);

  g_encoder_0.Init();
  g_encoder_0.Start();

  g_encoder_1.Init();
  g_encoder_1.Start();

  g_encoder_2.Init();
  g_encoder_2.Start();

  g_encoder_3.Init();
  g_encoder_3.Start();
}

void loop() {
  CLOGI("count: %lld, %lld, %lld, %lld", static_cast<long long>(g_encoder_0.count()),
        static_cast<long long>(g_encoder_1.count()), static_cast<long long>(g_encoder_2.count()),
        static_cast<long long>(g_encoder_3.count()));
  delay(50);
}
