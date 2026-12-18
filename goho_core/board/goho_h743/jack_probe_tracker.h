#ifndef GOHO_CORE_BOARD_H743_JACK_PROBE_TRACKER_H_
#define GOHO_CORE_BOARD_H743_JACK_PROBE_TRACKER_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace board {
namespace h743 {

enum JackProbeChannel : std::uint8_t {
  kProbeSeed = 0U,
  kProbeCvTime,
  kProbeCvSize,
  kProbeCvShape,
  kProbeCvPitch,
  kProbeCvDensity,
  kProbeAudioLeft,
  kProbeAudioRight,
  kJackProbeChannelCount
};

/** Allocation-free normalization detector shared by GOHO H743 products. */
class JackProbeTracker final {
 public:
  JackProbeTracker() noexcept;
  void Init(std::uint32_t prescaler) noexcept;
  void Start() noexcept;
  void Stop() noexcept;
  void Process(bool seed_active,
               std::int32_t audio_left,
               std::int32_t audio_right,
               const std::uint16_t* cv_adc) noexcept;

  bool normalized(JackProbeChannel channel) const noexcept;
  bool connected(JackProbeChannel channel) const noexcept;
  bool decision_ready() const noexcept { return decision_ready_; }
  bool probe_value() const noexcept { return probe_value_; }
  bool mono() const noexcept;
  bool no_input() const noexcept;

 private:
  static const std::uint32_t kProbeSequenceDuration = 64U;
  static const std::uint32_t kMismatchStreakCount = 8U;

  bool normalized_[kJackProbeChannelCount];
  std::uint32_t mismatch_count_[kJackProbeChannelCount];
  std::uint32_t mismatch_streak_count_[kJackProbeChannelCount];
  std::uint32_t decision_count_;
  std::uint8_t decision_cycles_;
  std::uint32_t rng_state_;
  std::uint32_t prescaler_count_;
  std::uint32_t prescaler_;
  bool decision_ready_;
  bool probe_value_;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_JACK_PROBE_TRACKER_H_
