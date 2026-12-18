#include "goho_core/board/goho_h743/jack_probe_tracker.h"

#include <algorithm>

namespace goho {
namespace board {
namespace h743 {
namespace {

const std::uint16_t kCvThreshold =
    static_cast<std::uint16_t>(1.65f / -16.0f * 65536.0f + 32768.0f);
const std::uint16_t kPitchCvThreshold =
    static_cast<std::uint16_t>(1.65f / -10.0f * 65536.0f + 32768.0f);

}  // namespace

JackProbeTracker::JackProbeTracker() noexcept
    : normalized_{}, mismatch_count_{}, mismatch_streak_count_{},
      decision_count_(0U), decision_cycles_(0U), rng_state_(0U), prescaler_count_(1U),
      prescaler_(1U), decision_ready_(false), probe_value_(false) {}

void JackProbeTracker::Init(std::uint32_t prescaler) noexcept {
  rng_state_ = 0U;
  decision_count_ = 0U;
  decision_cycles_ = 0U;
  prescaler_ = prescaler == 0U ? 1U : prescaler;
  prescaler_count_ = prescaler_;
  decision_ready_ = false;
  probe_value_ = false;
  for (std::size_t i = 0U; i < kJackProbeChannelCount; ++i) {
    mismatch_count_[i] = kProbeSequenceDuration;
    mismatch_streak_count_[i] = kMismatchStreakCount;
    normalized_[i] = false;
  }
}

void JackProbeTracker::Start() noexcept {
  prescaler_count_ = prescaler_;
}

void JackProbeTracker::Stop() noexcept {
  prescaler_count_ = 0x7fffffffU;
  probe_value_ = false;
}

void JackProbeTracker::Process(bool seed_active,
                               std::int32_t audio_left,
                               std::int32_t audio_right,
                               const std::uint16_t* cv_adc) noexcept {
  if (cv_adc == nullptr) return;
  --prescaler_count_;
  if (prescaler_count_ != 0U) return;
  prescaler_count_ = prescaler_;

  ++decision_count_;
  if (decision_count_ >= kProbeSequenceDuration) {
    decision_count_ = 0U;
    if (decision_cycles_ < 2U) ++decision_cycles_;
    decision_ready_ = decision_cycles_ >= 2U;
    for (std::size_t i = 0U; i < kJackProbeChannelCount; ++i) {
      const bool is_normalized = mismatch_count_[i] <= 2U;
      mismatch_count_[i] = 0U;
      if (is_normalized) {
        mismatch_streak_count_[i] = 0U;
      } else if (mismatch_streak_count_[i] < kMismatchStreakCount) {
        ++mismatch_streak_count_[i];
      }
      normalized_[i] = mismatch_streak_count_[i] < kMismatchStreakCount;
    }
  }

  const bool expected = (rng_state_ >> 31U) != 0U;
  bool read[kJackProbeChannelCount] = {};
  read[kProbeSeed] = seed_active;
  read[kProbeCvTime] = cv_adc[3] < kCvThreshold;
  read[kProbeCvSize] = cv_adc[4] < kCvThreshold;
  read[kProbeCvShape] = cv_adc[5] < kCvThreshold;
  read[kProbeCvPitch] = cv_adc[2] < kPitchCvThreshold;
  read[kProbeCvDensity] = cv_adc[1] < kPitchCvThreshold;
  read[kProbeAudioLeft] = audio_left > 0;
  read[kProbeAudioRight] = audio_right > 0;
  for (std::size_t i = 0U; i < kJackProbeChannelCount; ++i) {
    if (read[i] != expected) ++mismatch_count_[i];
  }

  rng_state_ = 1103515245U * rng_state_ + 12345U;
  probe_value_ = (rng_state_ >> 31U) != 0U;
}

bool JackProbeTracker::normalized(JackProbeChannel channel) const noexcept {
  return channel < kJackProbeChannelCount && normalized_[channel];
}

bool JackProbeTracker::connected(JackProbeChannel channel) const noexcept {
  return decision_ready_ && channel < kJackProbeChannelCount &&
      !normalized_[channel];
}

bool JackProbeTracker::mono() const noexcept {
  return normalized(kProbeAudioLeft) || normalized(kProbeAudioRight);
}

bool JackProbeTracker::no_input() const noexcept {
  return !decision_ready_ ||
      (normalized(kProbeAudioLeft) && normalized(kProbeAudioRight));
}

}  // namespace h743
}  // namespace board
}  // namespace goho
