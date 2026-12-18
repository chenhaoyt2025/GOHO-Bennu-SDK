// Fixed-point, fixed-memory rational polyphase FIR converters for GOHO USB audio.
#ifndef GOHO_CORE_USB_TINYUSB_AUDIO_SRC_H_
#define GOHO_CORE_USB_TINYUSB_AUDIO_SRC_H_

#include <cstddef>
#include <cstdint>

#include "goho_core/audio/pcm_frame.h"

namespace goho {
namespace usb {
namespace detail {

constexpr unsigned kAudioSrcQ = 28U;
constexpr std::size_t kAudioSrcMaxTaps = 95U;
constexpr std::size_t kAudioSrcMaxHistoryFrames = 63U;

// Kaiser-window FIR prototypes. Generated with scipy.signal.firwin using beta=5:
// 63 taps, Fs=48 kHz, pass edge 9.6 kHz, stop edge 12 kHz;
// 95 taps, Fs=96 kHz, pass edge 12.8 kHz, stop edge 16 kHz.
// Coefficients are Q28 and normalized to unity DC gain. The converter applies
// the interpolation factor, as required by rational upsampling.
static const std::int32_t kAudioSrcFir24Q28[63] = {
    -15836, -150407, -32952, 269464, 167955, -381940,
    -418254, 429087, 792689, -331482, -1265869, 0,
    1767096, 647329, -2174956, -1665421, 2318553, 3063389,
    -1982956, -4791572, 910214, 6738289, 1226468, -8738459,
    -4940952, 10593758, 11402973, -12101283, -24862117, 13085565,
    84234791, 120849131, 84234791, 13085565, -24862117, -12101283,
    11402973, 10593758, -4940952, -8738459, 1226468, 6738289,
    910214, -4791572, -1982956, 3063389, 2318553, -1665421,
    -2174956, 647329, 1767096, 0, -1265869, -331482,
    792689, 429087, -418254, -381940, 167955, 269464,
    -32952, -150407, -15836,
};

static const std::int32_t kAudioSrcFir32Q28[95] = {
    20632, -51364, -111047, -81117, 52077, 192955,
    195275, 0, -268572, -365909, -136880, 297998,
    577240, 384498, -228106, -789182, -752045, 0,
    935270, 1221293, 439792, -925262, -1738070, -1126304,
    652000, 2207354, 2064017, 0, -2491565, -3218645,
    -1149913, 2407515, 4515305, 2932022, -1707743, -5844421,
    -5554634, 0, 7075063, 9521498, 3590330, -8073730,
    -16668489, -12359272, 8725225, 40484631, 69085907, 80564199,
    69085907, 40484631, 8725225, -12359272, -16668489, -8073730,
    3590330, 9521498, 7075063, 0, -5554634, -5844421,
    -1707743, 2932022, 4515305, 2407515, -1149913, -3218645,
    -2491565, 0, 2064017, 2207354, 652000, -1126304,
    -1738070, -925262, 439792, 1221293, 935270, 0,
    -752045, -789182, -228106, 384498, 577240, 297998,
    -136880, -365909, -268572, 0, 195275, 192955,
    52077, -81117, -111047, -51364, 20632,
};

class RationalFir final {
 public:
  RationalFir() noexcept { Reset(); }

  bool Configure(std::uint32_t input_rate,
                 std::uint32_t output_rate) noexcept {
    std::uint8_t interpolation = 0U;
    std::uint8_t decimation = 0U;
    const std::int32_t* coefficients = nullptr;
    std::size_t taps = 0U;
    if (input_rate == 48000U && output_rate == 24000U) {
      interpolation = 1U;
      decimation = 2U;
      coefficients = kAudioSrcFir24Q28;
      taps = 63U;
    } else if (input_rate == 24000U && output_rate == 48000U) {
      interpolation = 2U;
      decimation = 1U;
      coefficients = kAudioSrcFir24Q28;
      taps = 63U;
    } else if (input_rate == 48000U && output_rate == 32000U) {
      interpolation = 2U;
      decimation = 3U;
      coefficients = kAudioSrcFir32Q28;
      taps = 95U;
    } else if (input_rate == 32000U && output_rate == 48000U) {
      interpolation = 3U;
      decimation = 2U;
      coefficients = kAudioSrcFir32Q28;
      taps = 95U;
    } else {
      configured_ = false;
      return false;
    }

    interpolation_ = interpolation;
    decimation_ = decimation;
    coefficients_ = coefficients;
    tap_count_ = static_cast<std::uint8_t>(taps);
    history_frames_ = static_cast<std::uint8_t>(
        (taps + interpolation - 1U) / interpolation);
    configured_ = true;
    Reset();
    return true;
  }

  void Reset() noexcept {
    history_write_ = 0U;
    history_valid_ = 0U;
    phase_ = 0U;
    next_anchor_delta_ = 1;
  }

  bool configured() const noexcept { return configured_; }

  std::size_t PredictOutputFrames(std::size_t input_frames) const noexcept {
    if (!configured_) return 0U;
    std::int32_t delta = next_anchor_delta_;
    std::uint32_t phase = phase_;
    std::size_t outputs = 0U;
    for (std::size_t i = 0U; i < input_frames; ++i) {
      --delta;
      while (delta <= 0) {
        ++outputs;
        const std::uint32_t next = phase + decimation_;
        delta += static_cast<std::int32_t>(next / interpolation_);
        phase = next % interpolation_;
      }
    }
    return outputs;
  }

  bool Process(const goho::audio::PcmFrame* input,
               std::size_t input_frames,
               goho::audio::PcmFrame* output,
               std::size_t output_capacity,
               std::size_t* output_frames) noexcept {
    if (output_frames == nullptr) return false;
    *output_frames = 0U;
    if (!configured_ || (input_frames != 0U && (input == nullptr || output == nullptr)))
      return false;
    const std::size_t expected = PredictOutputFrames(input_frames);
    if (expected > output_capacity) return false;

    std::size_t produced = 0U;
    for (std::size_t i = 0U; i < input_frames; ++i) {
      history_[history_write_] = input[i];
      history_write_ = (history_write_ + 1U == history_frames_)
          ? 0U : history_write_ + 1U;
      if (history_valid_ < history_frames_) ++history_valid_;

      --next_anchor_delta_;
      while (next_anchor_delta_ <= 0) {
        output[produced++] = FilterAtCurrentAnchor();
        const std::uint32_t next = phase_ + decimation_;
        next_anchor_delta_ += static_cast<std::int32_t>(next / interpolation_);
        phase_ = next % interpolation_;
      }
    }
    *output_frames = produced;
    return produced == expected;
  }

 private:
  static std::int32_t RoundAndSaturate(std::int64_t value) noexcept {
    constexpr std::int64_t kHalf = std::int64_t{1} << (kAudioSrcQ - 1U);
    const bool negative = value < 0;
    const std::uint64_t magnitude = static_cast<std::uint64_t>(
        negative ? -value : value);
    std::int64_t rounded = static_cast<std::int64_t>(
        (magnitude + static_cast<std::uint64_t>(kHalf)) >> kAudioSrcQ);
    if (negative) rounded = -rounded;
    if (rounded > INT32_MAX) return INT32_MAX;
    if (rounded < INT32_MIN) return INT32_MIN;
    return static_cast<std::int32_t>(rounded);
  }

  goho::audio::PcmFrame FilterAtCurrentAnchor() const noexcept {
    const std::size_t anchor_lag = static_cast<std::size_t>(-next_anchor_delta_);
    std::size_t history_index = history_write_ == 0U
        ? history_frames_ - 1U : history_write_ - 1U;
    for (std::size_t i = 0U; i < anchor_lag; ++i)
      history_index = history_index == 0U ? history_frames_ - 1U : history_index - 1U;

    std::int64_t left = 0;
    std::int64_t right = 0;
    std::size_t history_samples = anchor_lag < history_valid_
        ? history_valid_ - anchor_lag : 0U;
    std::size_t coefficient_index = phase_;
    for (std::size_t j = 0U;
         coefficient_index < tap_count_ && j < history_samples;
         ++j, coefficient_index += interpolation_) {
      left += static_cast<std::int64_t>(history_[history_index].l) *
              coefficients_[coefficient_index];
      right += static_cast<std::int64_t>(history_[history_index].r) *
               coefficients_[coefficient_index];
      history_index = history_index == 0U ? history_frames_ - 1U : history_index - 1U;
    }
    left *= interpolation_;
    right *= interpolation_;
    return {RoundAndSaturate(left), RoundAndSaturate(right)};
  }

  goho::audio::PcmFrame history_[kAudioSrcMaxHistoryFrames]{};
  const std::int32_t* coefficients_ = nullptr;
  std::size_t history_frames_ = 0U;
  std::uint8_t interpolation_ = 0U;
  std::uint8_t decimation_ = 0U;
  std::uint8_t tap_count_ = 0U;
  std::uint8_t history_write_ = 0U;
  std::uint8_t history_valid_ = 0U;
  std::uint8_t phase_ = 0U;
  std::int32_t next_anchor_delta_ = 1;
  bool configured_ = false;
};

}  // namespace detail
}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_TINYUSB_AUDIO_SRC_H_
