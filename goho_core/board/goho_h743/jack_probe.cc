#include "goho_core/board/goho_h743/jack_probe.h"

#include "goho_core/board/goho_h743/pins.h"

namespace goho {
namespace board {
namespace h743 {

bool JackProbe::Init(unsigned prescaler) noexcept {
  GPIO_InitTypeDef gpio = {};
  gpio.Pin = NORMALIZATION_PROBE_GPIO_PIN;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(NORMALIZATION_PROBE_GPIO_PORT, &gpio);
  tracker_.Init(prescaler);
  HAL_GPIO_WritePin(NORMALIZATION_PROBE_GPIO_PORT,
                    NORMALIZATION_PROBE_GPIO_PIN, GPIO_PIN_RESET);
  return true;
}

void JackProbe::Start() noexcept {
  tracker_.Start();
}

void JackProbe::Stop() noexcept {
  tracker_.Stop();
  HAL_GPIO_WritePin(NORMALIZATION_PROBE_GPIO_PORT,
                    NORMALIZATION_PROBE_GPIO_PIN, GPIO_PIN_RESET);
}

void JackProbe::Process(bool seed_active, std::int32_t audio_left,
                        std::int32_t audio_right,
                        const std::uint16_t* cv_adc) noexcept {
  tracker_.Process(seed_active, audio_left, audio_right, cv_adc);
  HAL_GPIO_WritePin(NORMALIZATION_PROBE_GPIO_PORT,
                    NORMALIZATION_PROBE_GPIO_PIN,
                    tracker_.probe_value() ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

}  // namespace h743
}  // namespace board
}  // namespace goho
