#ifndef GOHO_CORE_BOARD_H743_CV_HARDWARE_PROFILE_H_
#define GOHO_CORE_BOARD_H743_CV_HARDWARE_PROFILE_H_

#include <cmath>
#include <cstddef>

#include "goho_core/board/goho_h743/jack_probe_tracker.h"

namespace goho {
namespace board {
namespace h743 {

/** Physical CV jack order and GOHO board input ranges. */
enum CvInputChannel {
  kCvAssign = 0,
  kCvDensity,
  kCvPitch,
  kCvTime,
  kCvSize,
  kCvShape,
  kCvInputCount
};

struct CvInputHardwareSpec {
  float range_volts;
  bool has_probe;
};

static const CvInputHardwareSpec kCvInputHardwareSpecs[kCvInputCount] = {
    {5.0f, false}, {5.0f, true}, {5.0f, true},
    {8.0f, true}, {8.0f, true}, {8.0f, true}};

/** Returns the physical probe assigned to a CV input, or the count sentinel. */
inline JackProbeChannel CvProbeChannel(std::size_t channel) noexcept {
  static const JackProbeChannel kCvProbeChannels[kCvInputCount] = {
      kJackProbeChannelCount, kProbeCvDensity, kProbeCvPitch,
      kProbeCvTime, kProbeCvSize, kProbeCvShape};
  return channel < kCvInputCount ? kCvProbeChannels[channel]
                                 : kJackProbeChannelCount;
}

/** Converts normalized ADC data to the board's reverse-polarity jack value. */
inline float CorrectedCvNormalized(std::size_t channel,
                                   float raw_normalized) noexcept {
  if (channel >= kCvInputCount || !std::isfinite(raw_normalized)) {
    return 0.5f;
  }
  if (raw_normalized < 0.0f) raw_normalized = 0.0f;
  if (raw_normalized > 1.0f) raw_normalized = 1.0f;
  return 1.0f - raw_normalized;
}

/** Returns the corrected bipolar value, with zero volts at the ADC midpoint. */
inline float CorrectedCvBipolar(std::size_t channel,
                               float raw_normalized) noexcept {
  return 2.0f * CorrectedCvNormalized(channel, raw_normalized) - 1.0f;
}

/** Converts raw normalized ADC data to the user-confirmed jack voltage range. */
inline float CvVoltage(std::size_t channel,
                       float raw_normalized) noexcept {
  if (channel >= kCvInputCount) return 0.0f;
  return CorrectedCvBipolar(channel, raw_normalized) *
      kCvInputHardwareSpecs[channel].range_volts;
}

/** Rebases a stored affine map from raw ADC to corrected normalized input. */
inline bool RebaseRawToCorrectedCv(float* scale, float* offset) noexcept {
  if (scale == nullptr || offset == nullptr || !std::isfinite(*scale) ||
      !std::isfinite(*offset)) {
    return false;
  }
  const float old_scale = *scale;
  const float new_offset = *offset + old_scale;
  if (!std::isfinite(new_offset)) return false;
  *scale = -old_scale;
  *offset = new_offset;
  return true;
}

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_CV_HARDWARE_PROFILE_H_
