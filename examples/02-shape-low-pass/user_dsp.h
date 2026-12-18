#pragma once
#include <cmath>
#include <cstddef>

namespace goho_example {
// State belongs only to this wet processor, not to input, reverb or routing.
struct StereoLowPass {
  float left = 0.0f;
  float right = 0.0f;

  template <class Frame>
  bool Process(const Frame* in, Frame* out, std::size_t n,
               float sample_rate, float shape) noexcept {
    if (!in || !out || in == out || !std::isfinite(sample_rate) ||
        sample_rate <= 0.0f) return false;
    if (!std::isfinite(shape) || shape < 0.0f) shape = 0.0f;
    if (shape > 1.0f) shape = 1.0f;
    float hz = 100.0f * std::pow(80.0f, shape);
    const float below_nyquist = 0.45f * sample_rate;
    if (hz > below_nyquist) hz = below_nyquist;
    const float a = 1.0f - std::exp(-6.28318530718f * hz / sample_rate);
    for (std::size_t i = 0; i < n; ++i) {
      left += a * (in[i].l - left);
      right += a * (in[i].r - right);
      out[i].l = left;
      out[i].r = right;
    }
    return true;
  }
};

template <class Frame>
inline bool LowPassWet(const Frame* in, Frame* out, std::size_t n,
                       float rate, float shape) noexcept {
  static StereoLowPass state;
  return state.Process(in, out, n, rate, shape);
}
}

// shape.base is the existing, normalized SHAPE pot. CV/amount is intentionally
// not included in this small example; dedicated dry/wet and reverb stay native.
#define GOHO_BENNU_CUSTOM_WET_PROCESS(IN, OUT, COUNT, RATE, MEDIA, SEED, TRIGGER, FREEZE, DENSITY, P, FEEDBACK, MONO) \
  ::goho_example::LowPassWet(IN, OUT, COUNT, RATE, (P).shape.base)
