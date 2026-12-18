#ifndef GOHO_CORE_BOARD_H743_CV_ADC_H_
#define GOHO_CORE_BOARD_H743_CV_ADC_H_

#include <cstddef>
#include <cstdint>

#include <stm32h7xx_hal.h>

#include "goho_core/board/goho_h743/cv_hardware_profile.h"

namespace goho {
namespace board {
namespace h743 {

/** Raw six-channel CV acquisition for the GOHO H743 BEADS-compatible board. */
class CvAdc final {
 public:
  static const std::size_t kChannelCount = 6U;

  CvAdc() noexcept = default;
  ~CvAdc() = default;

  bool Init() noexcept;
  void DeInit() noexcept;
  void Convert() noexcept;

  std::uint16_t value(std::size_t channel) const noexcept {
    return channel < kChannelCount ? values_[channel] : 0U;
  }
  float float_value(std::size_t channel) const noexcept {
    return static_cast<float>(value(channel)) / 65536.0f;
  }
  float corrected_value(std::size_t channel) const noexcept {
    return CorrectedCvNormalized(channel, float_value(channel));
  }
  float corrected_bipolar_value(std::size_t channel) const noexcept {
    return CorrectedCvBipolar(channel, float_value(channel));
  }
  float voltage_value(std::size_t channel) const noexcept {
    return CvVoltage(channel, float_value(channel));
  }
  const std::uint16_t* values() const noexcept { return values_; }

  CvAdc(const CvAdc&) = delete;
  CvAdc& operator=(const CvAdc&) = delete;

 private:
  bool InitializeADC() noexcept;
  bool InitializeGPIO() noexcept;

  static std::uint16_t values_[16] __attribute__((section(".dma"), aligned(32)));
  ADC_HandleTypeDef adc_;
  DMA_HandleTypeDef dma_adc_;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_CV_ADC_H_
