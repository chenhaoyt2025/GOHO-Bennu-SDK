#include "goho_core/board/goho_h743/ws2812_transmitter.h"

#include "goho_core/board/goho_h743/board_profile.h"

namespace goho::board::h743 {
namespace {

constexpr std::uint32_t kTimerPrescaler = GOHO_H743_WS2812_TIMER_PRESCALER;
constexpr std::uint32_t kTimerPeriod = GOHO_H743_WS2812_TIMER_PERIOD;
constexpr std::uint32_t kUpdateFrequency =
    GOHO_H743_WS2812_UPDATE_FREQUENCY;
constexpr std::uint8_t kUpdatesPerFrame =
    GOHO_H743_WS2812_UPDATES_PER_FRAME;

}  // namespace

Ws2812Transmitter* Ws2812Transmitter::instance_ = nullptr;

Ws2812Transmitter::Ws2812Transmitter() noexcept
    : dma_ready_(false), update_divider_(0U), callback_(nullptr),
      callback_context_(nullptr) {}

bool Ws2812Transmitter::Init(FrameCallback callback,
                             void* context,
                             const std::uint16_t* initial_frame,
                             std::size_t frame_size) noexcept {
  if (callback == nullptr || initial_frame == nullptr || frame_size == 0U ||
      frame_size > 0xFFFFU) {
    return false;
  }
  instance_ = this;
  callback_ = callback;
  callback_context_ = context;
  dma_ready_ = false;
  update_divider_ = 0U;

  GOHO_H743_ENABLE_WS2812_CLOCKS();

  GPIO_InitTypeDef gpio = {};
  gpio.Pin = GOHO_H743_WS2812_GPIO_PIN;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Alternate = GOHO_H743_WS2812_GPIO_AF;
  HAL_GPIO_Init(GOHO_H743_WS2812_GPIO_PORT, &gpio);

  timer_ = {};
  timer_.Instance = GOHO_H743_WS2812_TIMER_INSTANCE;
  timer_.Init.Prescaler = kTimerPrescaler;
  timer_.Init.CounterMode = TIM_COUNTERMODE_UP;
  timer_.Init.Period = kTimerPeriod;
  timer_.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  timer_.Init.RepetitionCounter = 0U;
  timer_.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&timer_) != HAL_OK) {
    return false;
  }

  TIM_OC_InitTypeDef output = {};
  output.OCMode = TIM_OCMODE_PWM1;
  output.Pulse = 0U;
  output.OCPolarity = TIM_OCPOLARITY_HIGH;
  output.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  output.OCFastMode = TIM_OCFAST_DISABLE;
  output.OCIdleState = TIM_OCIDLESTATE_RESET;
  output.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(
          &timer_, &output, GOHO_H743_WS2812_TIMER_CHANNEL) != HAL_OK) {
    return false;
  }

  dma_ = {};
  dma_.Instance = GOHO_H743_WS2812_DMA_INSTANCE;
  dma_.Init.Request = GOHO_H743_WS2812_DMA_REQUEST;
  dma_.Init.Direction = DMA_MEMORY_TO_PERIPH;
  dma_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_.Init.MemInc = DMA_MINC_ENABLE;
  dma_.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
  dma_.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
  dma_.Init.Mode = DMA_NORMAL;
  dma_.Init.Priority = DMA_PRIORITY_LOW;
  dma_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  dma_.Init.MemBurst = DMA_MBURST_SINGLE;
  dma_.Init.PeriphBurst = DMA_PBURST_SINGLE;
  if (HAL_DMA_Init(&dma_) != HAL_OK) {
    return false;
  }
  __HAL_LINKDMA(&timer_, hdma[GOHO_H743_WS2812_TIMER_DMA_ID], dma_);

  HAL_NVIC_SetPriority(GOHO_H743_WS2812_DMA_IRQ, 1U, 0U);
  HAL_NVIC_EnableIRQ(GOHO_H743_WS2812_DMA_IRQ);
  if (HAL_TIM_PWM_Start_DMA(
          &timer_, GOHO_H743_WS2812_TIMER_CHANNEL,
          reinterpret_cast<std::uint32_t*>(const_cast<std::uint16_t*>(initial_frame)),
          static_cast<std::uint16_t>(frame_size)) != HAL_OK) {
    return false;
  }

  update_timer_ = {};
  update_timer_.Instance = GOHO_H743_WS2812_UPDATE_TIMER_INSTANCE;
  update_timer_.Init.Prescaler = 0U;
  update_timer_.Init.CounterMode = TIM_COUNTERMODE_UP;
  update_timer_.Init.Period =
      (HAL_RCC_GetPCLK1Freq() * 2U) / kUpdateFrequency - 1U;
  update_timer_.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  update_timer_.Init.RepetitionCounter = 0U;
  update_timer_.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&update_timer_) != HAL_OK) {
    return false;
  }

  HAL_NVIC_SetPriority(GOHO_H743_WS2812_UPDATE_TIMER_IRQ, 2U, 0U);
  HAL_NVIC_EnableIRQ(GOHO_H743_WS2812_UPDATE_TIMER_IRQ);
  return HAL_TIM_Base_Start_IT(&update_timer_) == HAL_OK;
}

bool Ws2812Transmitter::Start(const std::uint16_t* frame,
                              std::size_t frame_size) noexcept {
  if (frame == nullptr || frame_size == 0U || frame_size > 0xFFFFU) {
    dma_ready_ = true;
    return false;
  }
  dma_ready_ = false;
  const HAL_StatusTypeDef status = HAL_DMA_Start_IT(
      &dma_, reinterpret_cast<std::uint32_t>(frame),
      reinterpret_cast<std::uint32_t>(GOHO_H743_WS2812_COMPARE_REGISTER),
      static_cast<std::uint32_t>(frame_size));
  if (status != HAL_OK) {
    dma_ready_ = true;
    return false;
  }
  return true;
}

void Ws2812Transmitter::OnTimerIrq() noexcept {
  if (++update_divider_ < kUpdatesPerFrame) {
    return;
  }
  update_divider_ = 0U;
  if (dma_ready_ && callback_ != nullptr) {
    callback_(callback_context_);
  }
}

void Ws2812Transmitter::TimerIrqHandler() noexcept {
  Ws2812Transmitter* instance = instance_;
  if (instance == nullptr ||
      __HAL_TIM_GET_FLAG(&instance->update_timer_, TIM_FLAG_UPDATE) == RESET ||
      __HAL_TIM_GET_IT_SOURCE(&instance->update_timer_, TIM_IT_UPDATE) ==
          RESET) {
    return;
  }
  __HAL_TIM_CLEAR_IT(&instance->update_timer_, TIM_IT_UPDATE);
  instance->OnTimerIrq();
}

void Ws2812Transmitter::HalTransferComplete() noexcept {
  if (instance_ != nullptr) {
    instance_->dma_ready_ = true;
  }
}

void Ws2812Transmitter::DmaIrqHandler() noexcept {
  if (instance_ != nullptr) {
    HAL_DMA_IRQHandler(&instance_->dma_);
  }
}

}  // namespace goho::board::h743

extern "C" void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef* htim) {
  if (htim != nullptr &&
      htim->Instance == GOHO_H743_WS2812_TIMER_INSTANCE) {
    goho::board::h743::Ws2812Transmitter::HalTransferComplete();
  }
}

extern "C" void GOHO_H743_WS2812_UPDATE_TIMER_IRQ_HANDLER() {
  goho::board::h743::Ws2812Transmitter::TimerIrqHandler();
}

extern "C" void GOHO_H743_WS2812_DMA_IRQ_HANDLER() {
  goho::board::h743::Ws2812Transmitter::DmaIrqHandler();
}
