// Copyright 2018 Fred's Lab and Mutable Instruments.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// Author: Frédéric Meslin (fred@fredslab.net)
// Author: Oliver Rockstedt (info@sourcebox.de)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Drivers for the PCM3060 24bit stereo ADC & DAC.

#include "goho_core/board/goho_h743/audio_runtime.h"
#include "goho_core/board/goho_h743/pins.h"
#include "goho_lib/driver/codec.h"

#include <cstring>

// Internal hardware definitions / configuration
#include "goho_core/board/goho_h743/board_profile.h"

#define CODEC_SAI                   GOHO_H743_CODEC_SAI_INSTANCE
#define CODEC_DMA                   GOHO_H743_CODEC_DMA_CONTROLLER

#define CODEC_DAC_SAI_BLOCK         GOHO_H743_CODEC_DAC_SAI_BLOCK
#define CODEC_DAC_DMA_STREAM        GOHO_H743_CODEC_DAC_DMA_INSTANCE

#define CODEC_ADC_SAI_BLOCK         GOHO_H743_CODEC_ADC_SAI_BLOCK
#define CODEC_ADC_DMA_STREAM        GOHO_H743_CODEC_ADC_DMA_INSTANCE
#define CODEC_ADC_DMA_ISR           CODEC_DMA->LISR
#define CODEC_ADC_DMA_IFCR          CODEC_DMA->LIFCR
#define CODEC_ADC_DMA_ISR_FLAG_TC   DMA_LISR_TCIF1
#define CODEC_ADC_DMA_ISR_FLAG_HT   DMA_LISR_HTIF1
#define CODEC_ADC_STREAM_IRQ        GOHO_H743_CODEC_ADC_DMA_IRQ
#define CODEC_ADC_STREAM_HANDLER    GOHO_H743_CODEC_ADC_DMA_IRQ_HANDLER

#define IDR_PORT                    SEED_GPIO_PORT
namespace goho { namespace board { namespace h743 {

AudioRuntime::AudioRuntime() noexcept
    : gpio_samples_{},
      block_size_(0U),
      callback_(NULL),
      callback_context_(NULL),
      initialized_(false),
      running_(false) {
}

/* static */
AudioRuntime* AudioRuntime::instance_;

/* static */
AudioRuntime::Frame AudioRuntime::tx_dma_buffer_[AudioRuntime::kMaxBlockSize * 2];

/* static */
AudioRuntime::Frame AudioRuntime::rx_dma_buffer_[AudioRuntime::kMaxBlockSize * 2];

/* static */
AudioRuntime::PaddedGpioSample AudioRuntime::gpio_dma_buffer_[AudioRuntime::kMaxBlockSize * 2];

bool AudioRuntime::Init() noexcept {
  callback_ = NULL;
  callback_context_ = NULL;
  block_size_ = 0U;
  running_ = false;
  initialized_ = false;
  dma_tracker_.Stop();

  bool success = InitializeGPIO() && \
      InitializeDMA() && \
      InitializeGPIODMA();
  if (success) {
    initialized_ = true;
    instance_ = this;
  } else {
    instance_ = NULL;
  }
  
  return success;
}

bool AudioRuntime::InitializeGPIO() noexcept {
  GPIO_InitTypeDef gpio_init = {};
  gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
  gpio_init.Pull = GPIO_NOPULL;
  gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
  gpio_init.Pin = CODEC_RESET_GPIO_PIN;
  HAL_GPIO_Init(CODEC_RESET_GPIO_PORT, &gpio_init);
  
  gpio_init.Pin = CODEC_MCK_GPIO_PIN | CODEC_WS_GPIO_PIN | \
      CODEC_SCK_GPIO_PIN | CODEC_MOSI_GPIO_PIN | CODEC_MISO_GPIO_PIN;
  gpio_init.Mode = GPIO_MODE_AF_PP;
  gpio_init.Pull = GPIO_NOPULL;
  gpio_init.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio_init.Alternate = GOHO_H743_CODEC_GPIO_AF;
  HAL_GPIO_Init(GPIOE, &gpio_init);

  return true;
}

bool AudioRuntime::InitializeCodec(std::uint32_t sample_rate) noexcept {
  const goho::driver::Pcm3060Config format =
      goho::driver::MakePcm3060Config(static_cast<uint32_t>(sample_rate));
  if (!goho::driver::ValidatePcm3060Config(format)) {
    return false;
  }

  GOHO_H743_ENABLE_CODEC_CLOCK();

  memset(&sai_tx_, 0, sizeof(SAI_HandleTypeDef));
  sai_tx_.Instance = CODEC_DAC_SAI_BLOCK;
  sai_tx_.Init.AudioMode = SAI_MODEMASTER_TX;
  sai_tx_.Init.Synchro = SAI_ASYNCHRONOUS;
  sai_tx_.Init.OutputDrive = SAI_OUTPUTDRIVE_DISABLE;
  sai_tx_.Init.NoDivider = SAI_MASTERDIVIDER_ENABLE;
  sai_tx_.Init.FIFOThreshold = SAI_FIFOTHRESHOLD_EMPTY;
  sai_tx_.Init.AudioFrequency =
      static_cast<uint32_t>(format.sample_rate_hz);
  sai_tx_.Init.Mckdiv = 0;
  sai_tx_.Init.SynchroExt = SAI_SYNCEXT_DISABLE;
  sai_tx_.Init.MonoStereoMode = SAI_STEREOMODE;
  sai_tx_.Init.CompandingMode = SAI_NOCOMPANDING;
  sai_tx_.Init.TriState = SAI_OUTPUT_NOTRELEASED;
  if (HAL_SAI_InitProtocol(&sai_tx_,
                           SAI_I2S_STANDARD,
                           SAI_PROTOCOL_DATASIZE_32BIT,
                           2) != HAL_OK)
    return false;

  memset(&sai_rx_, 0, sizeof(SAI_HandleTypeDef));
  sai_rx_.Instance = CODEC_ADC_SAI_BLOCK;
  sai_rx_.Init.AudioMode = SAI_MODESLAVE_RX;
  sai_rx_.Init.Synchro = SAI_SYNCHRONOUS;
  sai_rx_.Init.OutputDrive = SAI_OUTPUTDRIVE_DISABLE;
  sai_rx_.Init.FIFOThreshold = SAI_FIFOTHRESHOLD_EMPTY;
  sai_rx_.Init.SynchroExt = SAI_SYNCEXT_DISABLE;
  sai_rx_.Init.MonoStereoMode = SAI_STEREOMODE;
  sai_rx_.Init.CompandingMode = SAI_NOCOMPANDING;
  sai_rx_.Init.TriState = SAI_OUTPUT_NOTRELEASED;
  if (HAL_SAI_InitProtocol(&sai_rx_,
                           SAI_I2S_STANDARD,
                           SAI_PROTOCOL_DATASIZE_32BIT,
                           2) != HAL_OK)
    return false;

  return true;
}

bool AudioRuntime::InitializeDMA() noexcept {
  memset(&dma_sai_tx_, 0, sizeof(DMA_HandleTypeDef));
  dma_sai_tx_.Instance = CODEC_DAC_DMA_STREAM;
  dma_sai_tx_.Init.Request = GOHO_H743_CODEC_DAC_DMA_REQUEST;
  dma_sai_tx_.Init.Direction = DMA_MEMORY_TO_PERIPH;
  dma_sai_tx_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_sai_tx_.Init.MemInc = DMA_MINC_ENABLE;
  dma_sai_tx_.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  dma_sai_tx_.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  dma_sai_tx_.Init.Mode = DMA_CIRCULAR;
  dma_sai_tx_.Init.Priority = DMA_PRIORITY_HIGH;
  dma_sai_tx_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&dma_sai_tx_) != HAL_OK)
    return false;
  dma_sai_tx_.XferErrorCallback = DmaErrorCallback;

  memset(&dma_sai_rx_, 0, sizeof(DMA_HandleTypeDef));
  dma_sai_rx_.Instance = CODEC_ADC_DMA_STREAM;
  dma_sai_rx_.Init.Request = GOHO_H743_CODEC_ADC_DMA_REQUEST;
  dma_sai_rx_.Init.Direction = DMA_PERIPH_TO_MEMORY;
  dma_sai_rx_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_sai_rx_.Init.MemInc = DMA_MINC_ENABLE;
  dma_sai_rx_.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  dma_sai_rx_.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  dma_sai_rx_.Init.Mode = DMA_CIRCULAR;
  dma_sai_rx_.Init.Priority = DMA_PRIORITY_HIGH;
  dma_sai_rx_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  
  if (HAL_DMA_Init(&dma_sai_rx_) != HAL_OK)
    return false;
  dma_sai_rx_.XferErrorCallback = DmaErrorCallback;

  // Enable the IRQ for the ADC DMA transfers
  // The specific events (Half-transfer and Transfer-complete are 
  // enabled in AudioRuntime::Start
  HAL_NVIC_EnableIRQ(CODEC_ADC_STREAM_IRQ);
  HAL_NVIC_SetPriority(CODEC_ADC_STREAM_IRQ, 1, 0);

  return true;
}

bool AudioRuntime::InitializeGPIODMA() noexcept {
  HAL_DMA_MuxSyncConfigTypeDef pSyncConfig;
  pSyncConfig.SyncSignalID = 0;
  pSyncConfig.SyncPolarity = HAL_DMAMUX_SYNC_NO_EVENT;
  pSyncConfig.SyncEnable = DISABLE;
  pSyncConfig.EventEnable = ENABLE;
  pSyncConfig.RequestNumber = 1;
  if (HAL_DMAEx_ConfigMuxSync(&dma_sai_rx_, &pSyncConfig) != HAL_OK)
    return false;
  
  dma_sai_gpio_.Instance = GOHO_H743_CODEC_IDR_DMA_INSTANCE;
  dma_sai_gpio_.Init.Request = GOHO_H743_CODEC_IDR_DMA_REQUEST;
  dma_sai_gpio_.Init.Direction = DMA_PERIPH_TO_MEMORY;
  dma_sai_gpio_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_sai_gpio_.Init.MemInc = DMA_MINC_ENABLE;
  dma_sai_gpio_.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  dma_sai_gpio_.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  dma_sai_gpio_.Init.Mode = DMA_CIRCULAR;
  dma_sai_gpio_.Init.Priority = DMA_PRIORITY_MEDIUM;
  dma_sai_gpio_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&dma_sai_gpio_) != HAL_OK)
    return false;
  dma_sai_gpio_.XferErrorCallback = DmaErrorCallback;

  HAL_DMA_MuxRequestGeneratorConfigTypeDef pRequestGeneratorConfig;
  pRequestGeneratorConfig.SignalID = HAL_DMAMUX1_REQ_GEN_DMAMUX1_CH1_EVT;
  pRequestGeneratorConfig.Polarity = HAL_DMAMUX_REQ_GEN_RISING;
  pRequestGeneratorConfig.RequestNumber = 1;
  if (HAL_DMAEx_ConfigMuxRequestGenerator(&dma_sai_gpio_,
                                          &pRequestGeneratorConfig) != HAL_OK)
    return false;
 
  return true;
}

bool AudioRuntime::Start(
    std::uint32_t sample_rate,
    std::size_t block_size,
    BlockCallback callback,
    void* callback_context) noexcept {
  if (!initialized_ || !callback || block_size == 0U ||
      block_size > AudioRuntime::kMaxBlockSize) {
    return false;
  }

  // A restart is explicit. Clear the callback before touching hardware so a
  // failed reconfiguration cannot continue processing stale DMA buffers.
  callback_ = NULL;
  callback_context_ = NULL;
  block_size_ = 0U;
  running_ = false;
  dma_tracker_.Stop();

  if (!InitializeCodec(sample_rate)) {
    return false;
  }

  // Enable the codec only after the SAI format has been accepted.
  CODEC_RESET_GPIO_PORT->BSRR = CODEC_RESET_GPIO_PIN;

  const size_t buffer_size_in_words =
      sizeof(Frame) / sizeof(uint32_t) * block_size * 2U;

  // Every HAL start/resume result is checked. A partial DMA start is not a
  // usable audio state, so Stop() tears it down before returning failure.
  if (HAL_DMA_Start(
          &dma_sai_gpio_,
          (uint32_t)&IDR_PORT->IDR,
          (uint32_t)gpio_dma_buffer_,
          buffer_size_in_words) != HAL_OK) {
    Stop();
    return false;
  }
  if (HAL_DMAEx_EnableMuxRequestGenerator(&dma_sai_gpio_) != HAL_OK) {
    Stop();
    return false;
  }
  if (HAL_DMA_Start(
          &dma_sai_tx_,
          (uint32_t)(&tx_dma_buffer_[0]),
          (uint32_t)&sai_tx_.Instance->DR,
          buffer_size_in_words) != HAL_OK) {
    Stop();
    return false;
  }
  if (HAL_DMA_Start(
          &dma_sai_rx_,
          (uint32_t)&sai_rx_.Instance->DR,
          (uint32_t)(&rx_dma_buffer_[0]),
          buffer_size_in_words) != HAL_OK) {
    Stop();
    return false;
  }

  // Enable TC and HT interrupts for the DMA associated with data reception.
  ((DMA_Stream_TypeDef*)dma_sai_rx_.Instance)->CR |= DMA_IT_TC | DMA_IT_HT;

  // Enable the SAI peripherals (and their DMA requests).
  if (HAL_SAI_DMAResume(&sai_tx_) != HAL_OK ||
      HAL_SAI_DMAResume(&sai_rx_) != HAL_OK) {
    Stop();
    return false;
  }

  callback_ = callback;
  callback_context_ = callback_context;
  block_size_ = block_size;
  running_ = true;
  dma_tracker_.Start();
  return true;
}

void AudioRuntime::Stop() noexcept {
  running_ = false;
  callback_ = NULL;
  callback_context_ = NULL;
  block_size_ = 0U;
  if (!initialized_) {
    dma_tracker_.Stop();
    return;
  }
  HAL_DMA_Abort(&dma_sai_tx_);
  HAL_DMA_Abort(&dma_sai_rx_);
  HAL_DMA_Abort(&dma_sai_gpio_);
  
  HAL_SAI_DeInit(&sai_tx_);
  HAL_SAI_DeInit(&sai_rx_);

  // Disable the codec.
  CODEC_RESET_GPIO_PORT->BSRR = CODEC_RESET_GPIO_PIN << 16U;  

  dma_tracker_.Stop();
}

void AudioRuntime::OnDmaError(DMA_HandleTypeDef* handle) noexcept {
  if (handle == &dma_sai_tx_ || handle == &dma_sai_rx_ ||
      handle == &dma_sai_gpio_) {
    dma_tracker_.OnError();
    // Do not execute the audio callback after a DMA fault. Recovery is an
    // explicit Stop()/Start() sequence from the application state machine.
    running_ = false;
  }
}

void AudioRuntime::DmaErrorCallback(DMA_HandleTypeDef* handle) noexcept {
  AudioRuntime* runtime = GetInstance();
  if (runtime != NULL) {
    runtime->OnDmaError(handle);
  }
}

void AudioRuntime::Fill(std::size_t half) noexcept {
  if (running_ && callback_ && !dma_tracker_.failed()) {
    const std::size_t offset = half * block_size_;
    
    const Frame* in = &rx_dma_buffer_[offset];
    Frame* out = &tx_dma_buffer_[offset];
    
    for (size_t i = 0; i < block_size_; ++i) {
      gpio_samples_[i] = gpio_dma_buffer_[offset + i].value;
    }

    callback_(callback_context_, gpio_samples_, in, out, block_size_);
  }
}

} } }  // namespace goho::board::h743

// DMA & SAI related interrupts
extern "C" {

void CODEC_ADC_STREAM_HANDLER(void) {
  if (CODEC_ADC_DMA_ISR & CODEC_ADC_DMA_ISR_FLAG_TC) {
    goho::board::h743::AudioRuntime* runtime =
        goho::board::h743::AudioRuntime::GetInstance();
    if (runtime != NULL) {
      runtime->OnDmaComplete();
      runtime->Fill(1U);
    }
    CODEC_ADC_DMA_IFCR = CODEC_ADC_DMA_ISR_FLAG_TC;
  }
  if (CODEC_ADC_DMA_ISR & CODEC_ADC_DMA_ISR_FLAG_HT) {
    goho::board::h743::AudioRuntime* runtime =
        goho::board::h743::AudioRuntime::GetInstance();
    if (runtime != NULL) {
      runtime->OnDmaHalf();
      runtime->Fill(0U);
    }
    CODEC_ADC_DMA_IFCR = CODEC_ADC_DMA_ISR_FLAG_HT;
  }
}

}
