#ifndef BEADS_PITCH_MAPPING_H_
#define BEADS_PITCH_MAPPING_H_

#include <algorithm>
#include <cstdint>

#include "goho_dsp/math/math.h"

namespace beads {

/**
 * Applies the original BEADS Pitch potentiometer law to a normalized value.
 * The stepped interval table and smooth fractional transition are part of the
 * musical response and are intentionally shared by physical and MIDI control.
 */
inline float OriginalBeadsDetuneValue(float normalized) {
  normalized = std::max(0.0f, std::min(1.0f, normalized));
  float detune = 2.0f * normalized - 1.0f;
  const float sign = detune < 0.0f ? -1.0f : 1.0f;
  detune = detune * sign * 6.0f;
  const int32_t integral = static_cast<int32_t>(detune);
  float fractional = detune - static_cast<float>(integral);

  const float intervals[8] = {
      0.0f, 1.0f, 3.0f, 4.0f, 7.0f, 12.0f, 24.0f, 24.0f};
  fractional = std::max((fractional - 0.33333333f) * 1.5f, 0.0f);
  const float a = intervals[integral];
  const float b = intervals[integral + 1];
  return goho::dsp::math::Lerp(
             a, b, goho::dsp::math::SmoothStep(fractional)) *
         sign;
}

}  // namespace beads

#endif  // BEADS_PITCH_MAPPING_H_
