#ifndef GOHO_DSP_EFFECTS_REVERB_CONTROL_H_
#define GOHO_DSP_EFFECTS_REVERB_CONTROL_H_

namespace goho {
namespace dsp {
namespace effects {

constexpr float kOriginalReverbMaxPosition = 0.8f;
constexpr float kOriginalReverbDiffusion = 0.625f;
constexpr float kExtendedReverbDensity = 0.70f;
constexpr float kExtendedReverbDiffusion = 0.72f;
constexpr float kExtendedReverbFeedbackLimit = 0.98f;

struct ReverbControlRange {
  float original_amount;
  float extension;
};

/** Maps the panel's first 80 percent to the full original effect range. */
inline ReverbControlRange MapReverbControl(float position) noexcept {
  if (!(position >= 0.0f)) {
    position = 0.0f;
  } else if (position > 1.0f) {
    position = 1.0f;
  }

  if (position <= kOriginalReverbMaxPosition) {
    return {position / kOriginalReverbMaxPosition, 0.0f};
  }

  return {1.0f, (position - kOriginalReverbMaxPosition) /
                    (1.0f - kOriginalReverbMaxPosition)};
}

inline float ReverbExtensionAmount(float extension) noexcept {
  if (!(extension >= 0.0f)) return 0.0f;
  return extension > 1.0f ? 1.0f : extension;
}

inline float ExtendedReverbFeedback(float original_feedback,
                                    float extension) noexcept {
  const float amount = ReverbExtensionAmount(extension);
  return original_feedback + amount *
      (kExtendedReverbFeedbackLimit - original_feedback);
}

inline float ExtendedReverbDiffusion(float extension) noexcept {
  const float amount = ReverbExtensionAmount(extension);
  return kOriginalReverbDiffusion + amount *
      (kExtendedReverbDiffusion - kOriginalReverbDiffusion);
}

inline float ExtendedReverbDensity(float extension) noexcept {
  const float amount = ReverbExtensionAmount(extension);
  return kOriginalReverbDiffusion + amount *
      (kExtendedReverbDensity - kOriginalReverbDiffusion);
}

enum class ReverbFilterProfile {
  kCaveman,
  kDigital,
  kVintageDigital,
};

/** Return feedback-loop coefficients for the shared dark-tail extension. */
inline float ReverbDarkTailCoefficient(ReverbFilterProfile profile) noexcept {
  switch (profile) {
    case ReverbFilterProfile::kCaveman: return 0.19113087f;
    case ReverbFilterProfile::kDigital: return 0.25331442f;
    case ReverbFilterProfile::kVintageDigital: return 0.28260758f;
  }
  return 0.25331442f;
}

inline float ExtendedReverbLowPass(float original_coefficient,
                                   ReverbFilterProfile profile,
                                   float extension) noexcept {
  const float amount = ReverbExtensionAmount(extension);
  const float target = ReverbDarkTailCoefficient(profile);
  return original_coefficient + amount * (target - original_coefficient);
}

}  // namespace effects
}  // namespace dsp
}  // namespace goho

#endif  // GOHO_DSP_EFFECTS_REVERB_CONTROL_H_
