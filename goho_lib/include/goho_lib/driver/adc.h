#ifndef GOHO_LIB_DRIVER_ADC_H_
#define GOHO_LIB_DRIVER_ADC_H_

#include <cstddef>
#include <cstdint>

namespace goho::driver {

/**
 * Hardware-neutral description of one DMA-backed ADC scan.
 *
 * `channel_count` is the number of logical results written per trigger,
 * `resolution_bits` is the ADC result width, and `oversampling_ratio` is the
 * number of hardware conversions folded into one result. The description is
 * validation metadata; it does not own a DMA buffer or touch registers.
 */
struct AdcScanPlan {
  std::size_t channel_count;
  std::uint8_t resolution_bits;
  std::uint16_t oversampling_ratio;
  bool dma_circular;
  bool software_triggered;
};

/** Validates a scan plan without requiring an MCU or HAL. */
inline bool ValidateAdcScanPlan(const AdcScanPlan& plan) noexcept {
  if (plan.channel_count == 0U || plan.channel_count > 32U) {
    return false;
  }
  if (plan.resolution_bits != 8U && plan.resolution_bits != 10U &&
      plan.resolution_bits != 12U && plan.resolution_bits != 14U &&
      plan.resolution_bits != 16U) {
    return false;
  }
  if (plan.oversampling_ratio == 0U || plan.oversampling_ratio > 256U) {
    return false;
  }
  return plan.dma_circular && plan.software_triggered;
}

/**
 * Hardware-neutral description of an analog 4051 scan.
 *
 * `settle_scans` documents how many timer/ADC opportunities are left between
 * address changes and the accepted sample. `discard_first_sample` prevents a
 * previous address from leaking into a newly selected channel.
 */
struct MuxScanPlan {
  std::size_t channel_count;
  std::uint8_t address_bits;
  std::uint8_t settle_scans;
  bool discard_first_sample;
};

/** Validates the timing and address width required by a 4051 scan. */
inline bool ValidateMuxScanPlan(const MuxScanPlan& plan) noexcept {
  if (plan.channel_count == 0U || plan.channel_count > 8U ||
      plan.address_bits == 0U || plan.address_bits > 3U) {
    return false;
  }
  if (plan.channel_count > (static_cast<std::size_t>(1U) << plan.address_bits)) {
    return false;
  }
  // A discarded first conversion consumes one timer/ADC opportunity before
  // the accepted conversion. Reject a plan that cannot represent that gap.
  if (plan.discard_first_sample && plan.settle_scans < 2U) {
    return false;
  }
  return plan.settle_scans > 0U;
}

/** Returns the number of DMA samples required for one complete mux scan. */
inline std::size_t MuxDmaSampleCount(const MuxScanPlan& plan) noexcept {
  if (!ValidateMuxScanPlan(plan)) {
    return 0U;
  }
  const std::size_t samples_per_channel =
      plan.discard_first_sample ? 2U : 1U;
  return plan.channel_count * samples_per_channel;
}

/** Returns the raw-sample index selected for one logical mux channel. */
inline std::size_t MuxAcceptedSampleIndex(
    const MuxScanPlan& plan,
    std::size_t channel) noexcept {
  if (!ValidateMuxScanPlan(plan) || channel >= plan.channel_count) {
    return 0U;
  }
  return channel * (plan.discard_first_sample ? 2U : 1U) +
      (plan.discard_first_sample ? 1U : 0U);
}

/**
 * Selects accepted samples from a raw mux DMA scan.
 *
 * This is the same index policy used by the target ADC path, allowing host
 * tests to prove that stale first conversions cannot be exposed as channel
 * values. The caller owns both buffers and supplies their capacities.
 */
inline bool SelectMuxSamples(const MuxScanPlan& plan,
                            const std::uint16_t* raw_samples,
                            std::size_t raw_sample_count,
                            std::uint16_t* accepted_samples,
                            std::size_t accepted_capacity) noexcept {
  const std::size_t required = MuxDmaSampleCount(plan);
  if (required == 0U || raw_samples == nullptr || accepted_samples == nullptr ||
      raw_sample_count < required || accepted_capacity < plan.channel_count) {
    return false;
  }
  for (std::size_t channel = 0U; channel < plan.channel_count; ++channel) {
    accepted_samples[channel] =
        raw_samples[MuxAcceptedSampleIndex(plan, channel)];
  }
  return true;
}

/**
 * Converts one 4051 address to a STM32 BSRR write.
 *
 * The three masks are the output bits for S0, S1, and S2. All selector lines
 * are reset first and the selected address bits are then set. The returned
 * value is suitable for a single write to the GPIO BSRR register.
 */
inline std::uint32_t BuildMuxBsrWord(std::uint8_t address,
                                     std::uint32_t s0_mask,
                                     std::uint32_t s1_mask,
                                     std::uint32_t s2_mask) noexcept {
  const std::uint32_t selector_mask = s0_mask | s1_mask | s2_mask;
  const std::uint32_t reset_mask = selector_mask << 16U;
  std::uint32_t set_mask = 0U;
  if ((address & 0x01U) != 0U) {
    set_mask |= s0_mask;
  }
  if ((address & 0x02U) != 0U) {
    set_mask |= s1_mask;
  }
  if ((address & 0x04U) != 0U) {
    set_mask |= s2_mask;
  }
  return reset_mask | set_mask;
}

/** Converts an unsigned ADC code to a normalized [0, 1] value. */
inline float NormalizeAdcCode(std::uint32_t raw_code,
                             std::uint8_t resolution_bits) noexcept {
  if (resolution_bits == 0U || resolution_bits > 16U) {
    return 0.0f;
  }
  const std::uint32_t maximum = (1UL << resolution_bits) - 1UL;
  if (raw_code > maximum) {
    raw_code = maximum;
  }
  return static_cast<float>(raw_code) / static_cast<float>(maximum);
}

/** Validates that a logical channel order is a permutation of [0, count). */
inline bool ValidateChannelOrder(const std::uint8_t* order,
                                 std::size_t count) noexcept {
  if (order == nullptr || count == 0U || count > 32U) {
    return false;
  }
  for (std::size_t i = 0U; i < count; ++i) {
    if (order[i] >= count) {
      return false;
    }
    for (std::size_t j = i + 1U; j < count; ++j) {
      if (order[i] == order[j]) {
        return false;
      }
    }
  }
  return true;
}

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_ADC_H_
