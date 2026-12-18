#ifndef GOHO_DSP_FILTER_DJ_FILTER_H_
#define GOHO_DSP_FILTER_DJ_FILTER_H_

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace goho {
namespace dsp {

/// A stereo, bipolar DJ filter: left = low-pass, center = dry,
/// right = high-pass. Run after dry/wet or oscillator mixing, before reverb.
/// No heap or long buffers; the two channels do not share filter memory.
class DjFilter final {
 public:
  void Reset(float sample_rate) noexcept {
    rate_ = std::isfinite(sample_rate) && sample_rate >= 8000.0f
        ? sample_rate : 48000.0f;
    for (auto& ch : state_) ch = {};
    const float neutral_pole = PoleAt(1000.0f);
    low_coeff_ = low_target_ = high_coeff_ = high_target_ = neutral_pole;
    low_mix_ = low_mix_target_ = high_mix_ = high_mix_target_ = 0.0f;
    previous_position_ = 0.0f;
  }

  /// Use any control whose position is normalized to 0..1.
  void SetPosition(float position) noexcept {
    const float bipolar = std::isfinite(position)
        ? std::max(-1.0f, std::min(1.0f, position * 2.0f - 1.0f)) : 0.0f;
    if (bipolar == previous_position_) return;
    previous_position_ = bipolar;
    const float amount = std::max(0.0f, (std::fabs(bipolar) - 0.03f) / 0.97f);
    // Sweep exponentially so equal travel means equal frequency ratios.
    const float limit = std::min(16000.0f, 0.32f * rate_);
    const float span = limit / 40.0f;
    if (bipolar < 0.0f) low_target_ = PoleAt(limit * std::pow(span, -amount));
    if (bipolar > 0.0f) high_target_ = PoleAt(40.0f * std::pow(span, amount));
    const float blend = std::min(1.0f, amount * 8.0f);
    low_mix_target_ = bipolar < 0.0f ? blend : 0.0f;
    high_mix_target_ = bipolar > 0.0f ? blend : 0.0f;
  }

  /// Frame must expose writable float l/r. The untouched center path copies
  /// neither channel; state continues tracking the input for the next turn.
  template <typename Frame>
  void Process(Frame* frames, std::size_t size) noexcept {
    if (!frames || !size) return;
    const float inv_size = 1.0f / static_cast<float>(size);
    const float dlc = (low_target_ - low_coeff_) * inv_size;
    const float dhc = (high_target_ - high_coeff_) * inv_size;
    const float dlm = (low_mix_target_ - low_mix_) * inv_size;
    const float dhm = (high_mix_target_ - high_mix_) * inv_size;
    for (std::size_t i = 0; i < size; ++i) {
      low_coeff_ += dlc;
      high_coeff_ += dhc;
      low_mix_ += dlm;
      high_mix_ += dhm;
      DoChannel(state_[0], frames[i].l);
      DoChannel(state_[1], frames[i].r);
    }
    low_coeff_ = low_target_;
    high_coeff_ = high_target_;
    low_mix_ = low_mix_target_;
    high_mix_ = high_mix_target_;
  }

 private:
  struct Channel {
    float low1, low2, high1, high2;
  };

  float PoleAt(float hz) const noexcept {
    const float g = std::tan(3.141592653589793f * hz / rate_);
    return g / (1.0f + g);
  }

  // Trapezoidal integrator: x-low is a proper high-pass, including near
  // Nyquist where subtracting an exponential smoother attenuates the passband.
  static float Low(float x, float coefficient, float& state) noexcept {
    const float v = (x - state) * coefficient;
    const float low = v + state;
    state = low + v;
    return low;
  }

  void DoChannel(Channel& state, float& sample) noexcept {
    const float lp1 = Low(sample, low_coeff_, state.low1);
    const float lp2 = Low(lp1, low_coeff_, state.low2);
    const float hp1 = sample - Low(sample, high_coeff_, state.high1);
    const float hp2 = hp1 - Low(hp1, high_coeff_, state.high2);
    if (low_mix_ != 0.0f || high_mix_ != 0.0f)
      sample += (lp2 - sample) * low_mix_ + (hp2 - sample) * high_mix_;
  }

  Channel state_[2] = {};
  float rate_ = 48000.0f;
  float previous_position_ = 0.0f;
  float low_coeff_ = 0.061512f;
  float high_coeff_ = 0.061512f;
  float low_target_ = 0.061512f;
  float high_target_ = 0.061512f;
  float low_mix_ = 0.0f;
  float high_mix_ = 0.0f;
  float low_mix_target_ = 0.0f;
  float high_mix_target_ = 0.0f;
};

}  // namespace dsp
}  // namespace goho

#endif  // GOHO_DSP_FILTER_DJ_FILTER_H_
