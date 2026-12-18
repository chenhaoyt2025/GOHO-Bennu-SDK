#ifndef GOHO_CORE_BOARD_H743_POTS_ADC_H_
#define GOHO_CORE_BOARD_H743_POTS_ADC_H_

#include <cstddef>
#include <cstdint>

#include <stm32h7xx_hal.h>

namespace goho {
namespace board {
namespace h743 {

/** Raw five-direct/seven-mux potentiometer acquisition for this H743 board. */
class PotsAdc final {
 public:
  static const std::size_t kMuxedChannelCount = 7U;
  static const std::size_t kFirstDirectChannel = kMuxedChannelCount;
  static const std::size_t kDirectChannelCount = 5U;
  static const std::size_t kChannelCount =
      kMuxedChannelCount + kDirectChannelCount;

  PotsAdc() noexcept : muxed_channel_count_(0) { }
  ~PotsAdc() = default;

  bool Init() noexcept;
  void DeInit() noexcept;
  void Convert() noexcept;
  bool StartMuxedPotsConversion() noexcept;
  void Cycle() noexcept;
  void OnAdcConversionComplete(ADC_HandleTypeDef* hadc) noexcept;
  void Adc3DmaIrqHandler() noexcept;

  std::uint16_t value(std::size_t channel) const noexcept {
    return channel < kChannelCount ? values_[channel] : 0U;
  }
  float float_value(std::size_t channel) const noexcept {
    return static_cast<float>(value(channel)) / 65536.0f;
  }
  static PotsAdc* GetInstance() noexcept { return instance_; }

  PotsAdc(const PotsAdc&) = delete;
  PotsAdc& operator=(const PotsAdc&) = delete;

 private:
  static const std::size_t kMuxSamplesPerChannel = 2U;
  static const std::size_t kMuxDmaSampleCount =
      kMuxedChannelCount * kMuxSamplesPerChannel;

  bool InitializeADC2() noexcept;
  bool InitializeADC3() noexcept;
  bool InitializeGPIO() noexcept;
  bool InitializeTimer() noexcept;
  void AcceptMuxSamples() noexcept;

  static std::uint16_t values_[16] __attribute__((section(".dma"), aligned(32)));
  static std::uint16_t mux_values_[16] __attribute__((section(".dma"), aligned(32)));
  static std::uint32_t mux_pin_map_[16] __attribute__((section(".dma"), aligned(32)));
  static PotsAdc* instance_;

  ADC_HandleTypeDef adc2_;
  ADC_HandleTypeDef adc3_;
  DMA_HandleTypeDef dma_adc2_;
  DMA_HandleTypeDef dma_adc3_;
  TIM_HandleTypeDef tim8_;
  DMA_HandleTypeDef dma_tim8_;
  int muxed_channel_count_;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_POTS_ADC_H_
