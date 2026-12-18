#ifndef GOHO_CORE_BOARD_H743_AUDIO_RUNTIME_H_
#define GOHO_CORE_BOARD_H743_AUDIO_RUNTIME_H_

#include <cstddef>
#include <cstdint>

#include <stm32h7xx_hal.h>

#include "goho_core/audio/pcm_frame.h"
#include "goho_lib/driver/dma_buffer.h"

namespace goho {
namespace board {
namespace h743 {

/**
 * Shared PCM3060/SAI/DMA block runtime for GOHO H743 product applications.
 * The runtime owns the DMA buffers and supplies raw synchronous GPIO samples
 * so each module can interpret board inputs without embedding module policy.
 */
class AudioRuntime final {
 public:
  static const std::size_t kMaxBlockSize = 24U;

  typedef goho::audio::PcmFrame Frame;

  struct PaddedGpioSample {
    std::uint32_t value;
    std::uint32_t padding;
  } __attribute__((packed, aligned(4)));

  typedef void (*BlockCallback)(void* context,
                                const std::uint32_t* gpio_samples,
                                const Frame* input,
                                Frame* output,
                                std::size_t frames);

  AudioRuntime() noexcept;
  ~AudioRuntime() = default;

  /** Initializes GPIO, codec control, SAI, and DMA resources. */
  bool Init() noexcept;

  /** Starts synchronous stereo audio and GPIO sampling at the requested rate. */
  bool Start(std::uint32_t sample_rate_hz,
             std::size_t block_size,
             BlockCallback callback,
             void* callback_context) noexcept;

  /** Stops transfers and places the codec in reset. */
  void Stop() noexcept;

  /** Processes one DMA half; called only by the Board's SAI DMA ISR. */
  void Fill(std::size_t half) noexcept;

  static AudioRuntime* GetInstance() noexcept { return instance_; }

  void OnDmaError(DMA_HandleTypeDef* handle) noexcept;
  void OnDmaHalf() noexcept { dma_tracker_.OnHalf(); }
  void OnDmaComplete() noexcept { dma_tracker_.OnComplete(); }
  bool dma_failed() const noexcept { return dma_tracker_.failed(); }
  bool initialized() const noexcept { return initialized_; }
  bool running() const noexcept { return running_; }

  AudioRuntime(const AudioRuntime&) = delete;
  AudioRuntime& operator=(const AudioRuntime&) = delete;

 private:
  bool InitializeGPIO() noexcept;
  bool InitializeCodec(std::uint32_t sample_rate_hz) noexcept;
  bool InitializeDMA() noexcept;
  bool InitializeGPIODMA() noexcept;

  static AudioRuntime* instance_;
  static Frame tx_dma_buffer_[kMaxBlockSize * 2U]
      __attribute__((section(".dma"), aligned(32)));
  static Frame rx_dma_buffer_[kMaxBlockSize * 2U]
      __attribute__((section(".dma"), aligned(32)));
  static PaddedGpioSample gpio_dma_buffer_[kMaxBlockSize * 2U]
      __attribute__((section(".dma"), aligned(32)));

  std::uint32_t gpio_samples_[kMaxBlockSize];
  std::size_t block_size_;
  BlockCallback callback_;
  void* callback_context_;
  volatile bool initialized_;
  volatile bool running_;
  goho::driver::DmaTransferTracker dma_tracker_;

  SAI_HandleTypeDef sai_tx_;
  SAI_HandleTypeDef sai_rx_;
  DMA_HandleTypeDef dma_sai_tx_;
  DMA_HandleTypeDef dma_sai_rx_;
  DMA_HandleTypeDef dma_sai_gpio_;

  static void DmaErrorCallback(DMA_HandleTypeDef* handle) noexcept;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_AUDIO_RUNTIME_H_
