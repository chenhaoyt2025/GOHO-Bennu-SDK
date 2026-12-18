#include "goho_lib/platform/cv_calibration.h"

#include <cmath>

namespace goho::platform {
namespace {

constexpr float kMinimumSpan = 1.0e-9f;
constexpr float kMinimumScale = 1.0e-9f;
constexpr float kSemitonesPerVolt = 12.0f;

bool IsFinite(float value) noexcept {
  return std::isfinite(value);
}

CalibrationPair Compose(const CalibrationPair& first,
                        const CalibrationPair& second) noexcept {
  return {second.scale * first.scale,
          second.scale * first.offset + second.offset};
}

}  // namespace

bool FitCalibration(const CalibrationPoint& first,
                    const CalibrationPoint& second,
                    CalibrationPair* result) noexcept {
  if (result == nullptr || !IsFinite(first.raw) ||
      !IsFinite(first.physical) || !IsFinite(second.raw) ||
      !IsFinite(second.physical)) {
    return false;
  }
  const float raw_span = second.raw - first.raw;
  if (!IsFinite(raw_span) || std::fabs(raw_span) <= kMinimumSpan) {
    return false;
  }
  const float scale = (second.physical - first.physical) / raw_span;
  const float offset = first.physical - scale * first.raw;
  CalibrationPair fitted{scale, offset};
  if (!IsValidCalibrationPair(fitted)) {
    return false;
  }
  *result = fitted;
  return true;
}

bool IsValidCalibrationPair(const CalibrationPair& pair) noexcept {
  return IsFinite(pair.scale) && IsFinite(pair.offset) &&
         std::fabs(pair.scale) > kMinimumScale;
}

bool IsValidCalibrationProfile(const CalibrationProfile& profile) noexcept {
  return profile.valid != 0U && IsValidCalibrationPair(profile.hardware) &&
         IsValidCalibrationPair(profile.runtime);
}

float ApplyInputCalibration(const CalibrationProfile& profile,
                            float raw_value) noexcept {
  if (!IsFinite(raw_value) || !IsValidCalibrationProfile(profile)) {
    return 0.0f;
  }
  const CalibrationPair composed = Compose(profile.hardware, profile.runtime);
  return composed.scale * raw_value + composed.offset;
}

bool CompensateOutputCalibration(const CalibrationProfile& profile,
                                 float desired_physical,
                                 float* converter_value) noexcept {
  if (converter_value == nullptr || !IsFinite(desired_physical) ||
      !IsValidCalibrationProfile(profile)) {
    return false;
  }
  const CalibrationPair composed = Compose(profile.hardware, profile.runtime);
  if (std::fabs(composed.scale) <= kMinimumScale) {
    return false;
  }
  *converter_value = (desired_physical - composed.offset) / composed.scale;
  return IsFinite(*converter_value);
}

float VoltsToSemitones(float volts) noexcept {
  return IsFinite(volts) ? volts * kSemitonesPerVolt : 0.0f;
}

float SemitonesToVolts(float semitones) noexcept {
  return IsFinite(semitones) ? semitones / kSemitonesPerVolt : 0.0f;
}

}  // namespace goho::platform
