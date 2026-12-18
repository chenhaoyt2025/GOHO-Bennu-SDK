#ifndef GOHO_DSP_MATH_MATH_H_
#define GOHO_DSP_MATH_MATH_H_

#include <cmath>

namespace goho::dsp::math {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

/**
 * Clamps a value to an ordered inclusive interval.
 *
 * Callers must provide `lower <= upper`. This constexpr helper does not
 * validate the interval or finite inputs; NaN follows normal comparison
 * semantics and is returned unchanged.
 */
constexpr float Clamp(float value, float lower, float upper) {
  return value < lower ? lower : (value > upper ? upper : value);
}

/**
 * Linearly interpolates or extrapolates between two values.
 *
 * `amount` is not clamped to [0, 1]. This constexpr helper does not validate
 * finite inputs, and extreme values may propagate NaN or floating-point
 * overflow according to normal arithmetic rules.
 */
constexpr float Lerp(float a, float b, float amount) {
  return a + (b - a) * amount;
}

/**
 * Applies the cubic smooth-step curve used by the Mutable Instruments
 * utility helpers. The input is intentionally not clamped so callers can
 * preserve the original extrapolation behavior when required.
 */
constexpr float SmoothStep(float value) {
  return value * value * (3.0f - 2.0f * value);
}

float Wrap01(float phase);
float DbToLinear(float decibels);
float LinearToDb(float linear);

}  // namespace goho::dsp::math

#endif  // GOHO_DSP_MATH_MATH_H_
