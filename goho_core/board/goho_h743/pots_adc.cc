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
// Driver for ADC1 and ADC2 - used for scanning pots.

#include "goho_core/board/goho_h743/pots_adc.h"

#include "goho_core/board/goho_h743/analog_scan_profile.h"
#include "goho_core/board/goho_h743/board_profile.h"
#include <cstring>
#include <algorithm>

namespace goho {
namespace board {
namespace h743 {

using namespace std;

const uint32_t kMaximumScanFrequency = 5000;

const uint32_t kPinResetMask = (POT_MUX_S0_GPIO_PIN | POT_MUX_S1_GPIO_PIN | POT_MUX_S2_GPIO_PIN) << 16;

/* static */
PotsAdc* PotsAdc::instance_;

/* static */
uint16_t PotsAdc::values_[16];

/* static */
uint16_t PotsAdc::mux_values_[16];

/* static */
uint32_t PotsAdc::mux_pin_map_[16];

bool PotsAdc::Init() {
  // Keep the 4051 address order and settling policy in the GOHO adapter
  // profile instead of scattering board assumptions through the HAL setup.
  if (!ValidateAnalogScanProfile()) {
    return false;
  }
  muxed_channel_count_ = 0;
  
  const std::size_t dma_sample_count =
      goho::driver::MuxDmaSampleCount(kPotMuxScanPlan);
  for (std::size_t sample = 0U; sample < dma_sample_count; ++sample) {
    const std::size_t address = sample / kMuxSamplesPerChannel;
    mux_pin_map_[sample] = goho::driver::BuildMuxBsrWord(
        static_cast<uint8_t>(address),
        POT_MUX_S0_GPIO_PIN,
        POT_MUX_S1_GPIO_PIN,
        POT_MUX_S2_GPIO_PIN);
  }
  
  bool success = InitializeADC2() && \
      InitializeADC3() && \
      InitializeGPIO() && \
      InitializeTimer();
  if (success) {
    instance_ = this;
  }
  return success;
}

bool PotsAdc::InitializeADC2() {
  bool old_silicon = HAL_GetREVID() <= REV_ID_Y;
  
  adc2_ = {};
  dma_adc2_ = {};
  adc2_.Instance = GOHO_H743_DIRECT_POT_ADC_INSTANCE;
  adc2_.Init.ClockPrescaler = old_silicon
      ? ADC_CLOCK_ASYNC_DIV8
      : ADC_CLOCK_ASYNC_DIV4;
  adc2_.Init.Resolution = ADC_RESOLUTION_16B;
  adc2_.Init.ScanConvMode = ADC_SCAN_ENABLE;
  adc2_.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  adc2_.Init.LowPowerAutoWait = DISABLE;
  adc2_.Init.ContinuousConvMode = DISABLE;
  adc2_.Init.NbrOfConversion =
      static_cast<uint32_t>(kDirectPotScanPlan.channel_count);
  adc2_.Init.DiscontinuousConvMode = ENABLE;
  adc2_.Init.NbrOfDiscConversion =
      static_cast<uint32_t>(kDirectPotScanPlan.channel_count);
  adc2_.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  adc2_.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  adc2_.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DMA_CIRCULAR;
  adc2_.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  adc2_.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
  adc2_.Init.OversamplingMode = ENABLE;
  adc2_.Init.Oversampling.Ratio = 8;
  adc2_.Init.Oversampling.RightBitShift = ADC_RIGHTBITSHIFT_3;
  adc2_.Init.Oversampling.TriggeredMode = ADC_TRIGGEREDMODE_SINGLE_TRIGGER;
  adc2_.Init.Oversampling.OversamplingStopReset = ADC_REGOVERSAMPLING_CONTINUED_MODE;
  
  if (HAL_ADC_Init(&adc2_) != HAL_OK)
    return false;

  // Configure regular channel.
  ADC_ChannelConfTypeDef channel_config = {};
  channel_config.Channel = ADC_CHANNEL_18;
  channel_config.Rank = ADC_REGULAR_RANK_1;
  channel_config.SamplingTime = ADC_SAMPLETIME_32CYCLES_5;
  channel_config.SingleDiff = ADC_SINGLE_ENDED;
  channel_config.OffsetNumber = ADC_OFFSET_NONE;
  channel_config.Offset = 0;
  if (HAL_ADC_ConfigChannel(&adc2_, &channel_config) != HAL_OK)
    return false;

  // Configure regular channel.
  channel_config.Channel = ADC_CHANNEL_19;
  channel_config.Rank = ADC_REGULAR_RANK_2;
  if (HAL_ADC_ConfigChannel(&adc2_, &channel_config) != HAL_OK)
    return false;

  // Configure regular channel.
  channel_config.Channel = ADC_CHANNEL_3;
  channel_config.Rank = ADC_REGULAR_RANK_3;
  if (HAL_ADC_ConfigChannel(&adc2_, &channel_config) != HAL_OK)
    return false;

  // Configure regular channel.
  channel_config.Channel = ADC_CHANNEL_7;
  channel_config.Rank = ADC_REGULAR_RANK_4;
  if (HAL_ADC_ConfigChannel(&adc2_, &channel_config) != HAL_OK)
    return false;

  // Configure regular channel.
  channel_config.Channel = ADC_CHANNEL_4;
  channel_config.Rank = ADC_REGULAR_RANK_5;
  if (HAL_ADC_ConfigChannel(&adc2_, &channel_config) != HAL_OK)
    return false;

  // ADC2 DMA Init
  dma_adc2_.Instance = GOHO_H743_DIRECT_POT_DMA_INSTANCE;
  dma_adc2_.Init.Request = GOHO_H743_DIRECT_POT_DMA_REQUEST;
  dma_adc2_.Init.Direction = DMA_PERIPH_TO_MEMORY;
  dma_adc2_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_adc2_.Init.MemInc = DMA_MINC_ENABLE;
  dma_adc2_.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
  dma_adc2_.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
  dma_adc2_.Init.Mode = DMA_CIRCULAR;
  dma_adc2_.Init.Priority = DMA_PRIORITY_LOW;
  dma_adc2_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&dma_adc2_) != HAL_OK)
    return false;

  __HAL_LINKDMA(&adc2_, DMA_Handle, dma_adc2_);

  // Calibrate the ADC with a bounded retry window.
  const uint32_t calibration_start_ms = HAL_GetTick();
  while (HAL_ADCEx_Calibration_Start(
             &adc2_, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED) != HAL_OK) {
    if (HAL_GetTick() - calibration_start_ms >= 100U) {
      return false;
    }
  }

  return true;
}

bool PotsAdc::InitializeADC3() {
  HAL_SYSCFG_AnalogSwitchConfig(SYSCFG_SWITCH_PC3, SYSCFG_SWITCH_PC3_OPEN);
  
  bool old_silicon = HAL_GetREVID() <= REV_ID_Y;
  
  adc3_ = {};
  dma_adc3_ = {};
  adc3_.Instance = GOHO_H743_MUX_ADC_INSTANCE;
  adc3_.Init.ClockPrescaler = old_silicon
      ? ADC_CLOCK_ASYNC_DIV8
      : ADC_CLOCK_ASYNC_DIV4;
  adc3_.Init.Resolution = ADC_RESOLUTION_16B;
  adc3_.Init.ScanConvMode = ADC_SCAN_DISABLE;
  adc3_.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  adc3_.Init.LowPowerAutoWait = DISABLE;
  adc3_.Init.ContinuousConvMode = DISABLE;
  adc3_.Init.NbrOfConversion = 1;
  adc3_.Init.DiscontinuousConvMode = ENABLE;
  adc3_.Init.NbrOfDiscConversion = 1;
  adc3_.Init.ExternalTrigConv = ADC_EXTERNALTRIG_T8_TRGO;
  adc3_.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  adc3_.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DMA_CIRCULAR;
  adc3_.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  adc3_.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
  adc3_.Init.OversamplingMode = ENABLE;
  adc3_.Init.Oversampling.Ratio = 4;
  adc3_.Init.Oversampling.RightBitShift = ADC_RIGHTBITSHIFT_2;
  adc3_.Init.Oversampling.TriggeredMode = ADC_TRIGGEREDMODE_SINGLE_TRIGGER;
  adc3_.Init.Oversampling.OversamplingStopReset = ADC_REGOVERSAMPLING_CONTINUED_MODE;
  if (HAL_ADC_Init(&adc3_) != HAL_OK)
    return false;

  // Configure Regular Channel
  ADC_ChannelConfTypeDef channel_config;
  channel_config.Channel = ADC_CHANNEL_1;
  channel_config.Rank = ADC_REGULAR_RANK_1;
  channel_config.SamplingTime = ADC_SAMPLETIME_32CYCLES_5;
  channel_config.SingleDiff = ADC_SINGLE_ENDED;
  channel_config.OffsetNumber = ADC_OFFSET_NONE;
  channel_config.Offset = 0;
  if (HAL_ADC_ConfigChannel(&adc3_, &channel_config) != HAL_OK)
    return false;
  
  // ADC3 DMA Init
  dma_adc3_.Instance = GOHO_H743_MUX_ADC_DMA_INSTANCE;
  dma_adc3_.Init.Request = GOHO_H743_MUX_ADC_DMA_REQUEST;
  dma_adc3_.Init.Direction = DMA_PERIPH_TO_MEMORY;
  dma_adc3_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_adc3_.Init.MemInc = DMA_MINC_ENABLE;
  dma_adc3_.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
  dma_adc3_.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
  dma_adc3_.Init.Mode = DMA_CIRCULAR;
  dma_adc3_.Init.Priority = DMA_PRIORITY_LOW;
  dma_adc3_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&dma_adc3_) != HAL_OK)
    return false;

  __HAL_LINKDMA(&adc3_,DMA_Handle,dma_adc3_);

  // The mux DMA buffer is copied into the public pot values from the HAL
  // transfer-complete callback. Without this IRQ route, the ADC continues
  // writing mux_values_ while audio/UI consumers keep seeing stale values.
  HAL_NVIC_SetPriority(GOHO_H743_MUX_DMA_IRQ, 3, 0);
  HAL_NVIC_EnableIRQ(GOHO_H743_MUX_DMA_IRQ);

  const uint32_t calibration_start_ms = HAL_GetTick();
  while (HAL_ADCEx_Calibration_Start(
             &adc3_, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED) != HAL_OK) {
    if (HAL_GetTick() - calibration_start_ms >= 100U) {
      return false;
    }
  }

  return true;
}

bool PotsAdc::InitializeTimer() {
  const uint32_t timer_period = ((HAL_RCC_GetPCLK2Freq() * 2) / 
      (kMuxedChannelCount * kMaximumScanFrequency)) - 1;
  GOHO_H743_ENABLE_MUX_TIMER_CLOCK();

  TIM_ClockConfigTypeDef clock_source_config = {};
  clock_source_config.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  
  TIM_MasterConfigTypeDef master_config = {};
  master_config.MasterOutputTrigger = TIM_TRGO_OC1;
  master_config.MasterOutputTrigger2 = TIM_TRGO2_RESET;
  master_config.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  
  TIM_BreakDeadTimeConfigTypeDef break_dead_time_config = {};
  break_dead_time_config.OffStateRunMode = TIM_OSSR_DISABLE;
  break_dead_time_config.OffStateIDLEMode = TIM_OSSI_DISABLE;
  break_dead_time_config.LockLevel = TIM_LOCKLEVEL_OFF;
  break_dead_time_config.DeadTime = 0;
  break_dead_time_config.BreakState = TIM_BREAK_DISABLE;
  break_dead_time_config.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  break_dead_time_config.BreakFilter = 0;
  break_dead_time_config.Break2State = TIM_BREAK2_DISABLE;
  break_dead_time_config.Break2Polarity = TIM_BREAK2POLARITY_HIGH;
  break_dead_time_config.Break2Filter = 0;
  break_dead_time_config.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  
  tim8_ = {};
  dma_tim8_ = {};
  tim8_.Instance = GOHO_H743_MUX_TIMER_INSTANCE;
  tim8_.Init.Prescaler = 0;
  tim8_.Init.CounterMode = TIM_COUNTERMODE_UP;
  tim8_.Init.Period = timer_period;
  tim8_.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  tim8_.Init.RepetitionCounter = 0;
  tim8_.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&tim8_) != HAL_OK)
    return false;

  if (HAL_TIM_ConfigClockSource(&tim8_, &clock_source_config) != HAL_OK)
    return false;

  if (HAL_TIMEx_MasterConfigSynchronization(&tim8_, &master_config) != HAL_OK)
    return false;
  
  if (HAL_TIMEx_ConfigBreakDeadTime(&tim8_, &break_dead_time_config) != HAL_OK)
    return false;

  HAL_NVIC_SetPriority(GOHO_H743_MUX_TIMER_IRQ, 0, 0);
  HAL_NVIC_EnableIRQ(GOHO_H743_MUX_TIMER_IRQ);

  memset(&dma_tim8_, 0, sizeof(DMA_HandleTypeDef));
  dma_tim8_.Instance = GOHO_H743_MUX_TIMER_DMA_INSTANCE;
  dma_tim8_.Init.Request = GOHO_H743_MUX_TIMER_DMA_REQUEST;
  dma_tim8_.Init.Direction = DMA_MEMORY_TO_PERIPH;
  dma_tim8_.Init.PeriphInc = DMA_PINC_DISABLE;
  dma_tim8_.Init.MemInc = DMA_MINC_ENABLE;
  dma_tim8_.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  dma_tim8_.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  dma_tim8_.Init.Mode = DMA_CIRCULAR;
  dma_tim8_.Init.Priority = DMA_PRIORITY_LOW;
  dma_tim8_.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
  if (HAL_DMA_Init(&dma_tim8_) != HAL_OK)
    return false;
  
  __HAL_LINKDMA(&tim8_, hdma[TIM_DMA_ID_UPDATE], dma_tim8_);
  __HAL_TIM_ENABLE_DMA(&tim8_, TIM_DMA_UPDATE);
  
  return true;
}

bool PotsAdc::StartMuxedPotsConversion() {
  if (HAL_ADC_Start_DMA(
          &adc3_,
          reinterpret_cast<uint32_t*>(&mux_values_[0]),
          static_cast<uint32_t>(kMuxDmaSampleCount)) != HAL_OK) {
    return false;
  }

  if (HAL_DMA_Start(
          &dma_tim8_,
          static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&mux_pin_map_[0])),
          (uint32_t)(&POT_MUX_S0_GPIO_PORT->BSRR),
          static_cast<uint32_t>(kMuxDmaSampleCount)) != HAL_OK) {
    HAL_ADC_Stop_DMA(&adc3_);
    return false;
  }
  return true;
}

bool PotsAdc::InitializeGPIO() {
  GPIO_InitTypeDef gpio_init = {};

  gpio_init.Pin = TIME_POT_GPIO_PIN | DENSITY_POT_GPIO_PIN | \
      PITCH_POT_GPIO_PIN | SIZE_POT_GPIO_PIN;
  gpio_init.Mode = GPIO_MODE_ANALOG;
  gpio_init.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(TIME_POT_GPIO_PORT, &gpio_init);

  gpio_init.Pin = SHAPE_POT_GPIO_PIN;
  gpio_init.Mode = GPIO_MODE_ANALOG;
  gpio_init.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(SHAPE_POT_GPIO_PORT, &gpio_init);

  gpio_init.Pin = POT_MUX_GPIO_PIN;
  gpio_init.Mode = GPIO_MODE_ANALOG;
  gpio_init.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(POT_MUX_GPIO_PORT, &gpio_init);

  gpio_init.Pin = POT_MUX_S0_GPIO_PIN | POT_MUX_S1_GPIO_PIN | \
      POT_MUX_S2_GPIO_PIN;
  gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
  gpio_init.Pull = GPIO_NOPULL;
  gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(POT_MUX_S0_GPIO_PORT, &gpio_init);

  return true;
}

void PotsAdc::DeInit() {
  muxed_channel_count_ = 0;
  HAL_ADC_Stop_DMA(&adc2_);
  HAL_ADC_Stop_DMA(&adc3_);
  HAL_TIM_Base_Stop_IT(&tim8_);
}

void PotsAdc::Convert() {
  HAL_ADC_Start_DMA(
      &adc2_,
      (uint32_t*)(&values_[kFirstDirectChannel]),
      kDirectChannelCount);
  
  // One timer update is used to discard the post-switch conversion and the
  // next update is copied as the accepted value for each mux channel.
  muxed_channel_count_ = static_cast<int>(kMuxDmaSampleCount - 1U);
  HAL_TIM_Base_Start_IT(&tim8_);
}

void PotsAdc::AcceptMuxSamples() {
  std::uint16_t accepted[kFirstDirectChannel] = {};
  if (goho::driver::SelectMuxSamples(
          kPotMuxScanPlan,
          mux_values_,
          kMuxDmaSampleCount,
          accepted,
          kMuxedChannelCount)) {
    for (std::size_t channel = 0U; channel < kMuxedChannelCount; ++channel) {
      values_[channel] = accepted[channel];
    }
  }
}

void PotsAdc::OnAdcConversionComplete(ADC_HandleTypeDef* hadc) {
  if (hadc == &adc3_) {
    AcceptMuxSamples();
  }
}

void PotsAdc::Adc3DmaIrqHandler() {
  HAL_DMA_IRQHandler(&dma_adc3_);
}

void PotsAdc::Cycle() {
  if (__HAL_TIM_GET_FLAG(&tim8_, TIM_FLAG_UPDATE) != RESET) {
    __HAL_TIM_CLEAR_IT(&tim8_, TIM_IT_UPDATE);
    if (!muxed_channel_count_) {
      HAL_TIM_Base_Stop_IT(&tim8_);
    } else {
      --muxed_channel_count_;
    }
  }
}

}  // namespace h743
}  // namespace board
}  // namespace goho

extern "C" {

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc) {
  goho::board::h743::PotsAdc* pots_adc = goho::board::h743::PotsAdc::GetInstance();
  if (pots_adc) {
    pots_adc->OnAdcConversionComplete(hadc);
  }
}

void GOHO_H743_MUX_DMA_IRQ_HANDLER() {
  goho::board::h743::PotsAdc* pots_adc = goho::board::h743::PotsAdc::GetInstance();
  if (pots_adc) {
    pots_adc->Adc3DmaIrqHandler();
  }
}

void GOHO_H743_MUX_TIMER_IRQ_HANDLER() {
  goho::board::h743::PotsAdc* pots_adc = goho::board::h743::PotsAdc::GetInstance();
  if (pots_adc) {
    pots_adc->Cycle();
  }
}

}
