#ifndef GOHO_CORE_BOARD_H743_WS2812_TRANSMITTER_H_
#define GOHO_CORE_BOARD_H743_WS2812_TRANSMITTER_H_

#include <cstddef>
#include <cstdint>

#include <stm32h7xx_hal.h>

namespace goho::board::h743 {

/** H743 PWM/DMA transport for a caller-prepared WS2812 compare frame. */
class Ws2812Transmitter final {
 public:
  typedef void (*FrameCallback)(void* context);

  Ws2812Transmitter() noexcept;

  /**
   * Configures the Board-profile PWM/DMA output and frame cadence.
   * The initial frame is transmitted before periodic callbacks begin.
   */
  bool Init(FrameCallback callback,
            void* context,
            const std::uint16_t* initial_frame,
            std::size_t frame_size) noexcept;

  /** Starts one DMA transfer; false leaves the transmitter ready to retry. */
  bool Start(const std::uint16_t* frame, std::size_t frame_size) noexcept;

  /** True when the current DMA transfer has completed or failed. */
  bool ready() const noexcept { return dma_ready_; }

  static void TimerIrqHandler() noexcept;
  static void DmaIrqHandler() noexcept;
  static void HalTransferComplete() noexcept;

 private:
  void OnTimerIrq() noexcept;

  TIM_HandleTypeDef timer_;
  TIM_HandleTypeDef update_timer_;
  DMA_HandleTypeDef dma_;
  volatile bool dma_ready_;
  std::uint8_t update_divider_;
  FrameCallback callback_;
  void* callback_context_;

  static Ws2812Transmitter* instance_;
};

}  // namespace goho::board::h743

#endif  // GOHO_CORE_BOARD_H743_WS2812_TRANSMITTER_H_
