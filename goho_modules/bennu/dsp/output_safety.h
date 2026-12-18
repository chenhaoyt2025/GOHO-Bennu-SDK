// GOHO output headroom protection for the BEADS audio path.

#ifndef BEADS_DSP_OUTPUT_SAFETY_H_
#define BEADS_DSP_OUTPUT_SAFETY_H_

#include <cstddef>

#include "bennu/dsp/frame.h"

namespace beads {

// Smoothly rounds rare peaks above the limiter's nominal ceiling. The curve
// is unity below 0.96 and asymptotically remains below full scale, avoiding a
// hard discontinuity in the PCM output path.
inline float ApplyOutputSafetyCeiling(float sample) {
  constexpr float kKnee = 0.96f;
  constexpr float kHeadroom = 0.035f;
  constexpr float kCeiling = kKnee + kHeadroom;
  const float magnitude = sample < 0.0f ? -sample : sample;
  if (magnitude <= kKnee) {
    return sample;
  }
  if (!(magnitude < kCeiling + 1.0f)) {
    return sample < 0.0f ? -kCeiling : kCeiling;
  }

  const float excess = magnitude - kKnee;
  const float shaped = kKnee + kHeadroom * excess / (kHeadroom + excess);
  return sample < 0.0f ? -shaped : shaped;
}

inline void ApplyOutputSafetyCeiling(FloatFrame* frames, size_t count) {
  if (frames == nullptr) {
    return;
  }
  for (size_t i = 0; i < count; ++i) {
    frames[i].l = ApplyOutputSafetyCeiling(frames[i].l);
    frames[i].r = ApplyOutputSafetyCeiling(frames[i].r);
  }
}

}  // namespace beads

#endif  // BEADS_DSP_OUTPUT_SAFETY_H_
