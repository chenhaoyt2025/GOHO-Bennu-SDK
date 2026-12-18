#ifndef GOHO_CORE_CONTROL_PITCH_CONTROL_ARBITER_H_
#define GOHO_CORE_CONTROL_PITCH_CONTROL_ARBITER_H_

#include <cmath>
#include <atomic>
#include <cstdint>

namespace goho {
namespace control {

/** Resolves physical Pitch-knob and MIDI Pitch Bend ownership in semitones. */
class PitchControlArbiter final {
 public:
  static constexpr float kKnobTakeoverThresholdSemitones = 0.5f;

  PitchControlArbiter() noexcept { Reset(); }

  /** Returns the panel pitch unless MIDI Bend owns it. */
  float Process(float panel_pitch_semitones,
                bool pitch_bend_received,
                std::uint16_t pitch_bend_value) noexcept {
    if (!std::isfinite(panel_pitch_semitones)) {
      panel_pitch_semitones = 0.0f;
    }
    if (!initialized_) {
      panel_anchor_semitones_ = panel_pitch_semitones;
      initialized_ = true;
    }

    // An incoming MIDI event wins this update. Capturing the current panel
    // value gives Bend its usual +/-2-semitone range around the current pitch.
    if (pitch_bend_received) {
      panel_anchor_semitones_ = panel_pitch_semitones;
      bend_semitones_ = BendToSemitones(pitch_bend_value);
      midi_owns_control_ = true;
    } else if (midi_owns_control_.load(std::memory_order_acquire) &&
               std::fabs(panel_pitch_semitones - panel_anchor_semitones_) >=
                   kKnobTakeoverThresholdSemitones) {
      midi_owns_control_.store(false, std::memory_order_release);
      bend_semitones_ = 0.0f;
    }

    return midi_owns_control_.load(std::memory_order_acquire)
        ? panel_anchor_semitones_ + bend_semitones_
        : panel_pitch_semitones;
  }

  /** Clears MIDI ownership and restores panel control. */
  void Reset() noexcept {
    panel_anchor_semitones_ = 0.0f;
    bend_semitones_ = 0.0f;
    midi_owns_control_.store(false, std::memory_order_release);
    initialized_ = false;
  }

  bool midi_owns_control() const noexcept {
    return midi_owns_control_.load(std::memory_order_acquire);
  }
  float pitch_bend_semitones() const noexcept { return bend_semitones_; }

  static float BendToSemitones(std::uint16_t value) noexcept {
    if (value > 16383U) {
      value = 16383U;
    }
    if (value < 8192U) {
      return (static_cast<float>(value) - 8192.0f) * (2.0f / 8192.0f);
    }
    return (static_cast<float>(value) - 8192.0f) * (2.0f / 8191.0f);
  }

 private:
  float panel_anchor_semitones_;
  float bend_semitones_;
  std::atomic<bool> midi_owns_control_;
  bool initialized_;
};

}  // namespace control
}  // namespace goho

#endif  // GOHO_CORE_CONTROL_PITCH_CONTROL_ARBITER_H_
