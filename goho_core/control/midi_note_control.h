#ifndef GOHO_CORE_CONTROL_MIDI_NOTE_CONTROL_H_
#define GOHO_CORE_CONTROL_MIDI_NOTE_CONTROL_H_

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace goho {
namespace control {

/// A snapshot consumed once per audio block. Pitch ownership and Gate are
/// independent: Gate can remain high on multiple notes; Note Off never retunes
/// an already sounding resonator or overrides a move of the physical control.
struct MidiNoteState {
  uint8_t note;
  uint8_t velocity;
  float bend_semitones;
  bool owns_pitch;
  bool gate;
  bool trigger;

  float RelativeTo(float midi_reference) const noexcept {
    return static_cast<float>(note) - midi_reference + bend_semitones;
  }
};

/// USB MIDI monophonic latest-on pitch / held-key gate, with explicit physical
/// takeover. Receive() is producer-only (one MIDI callback); Poll() is consumer
/// only (one audio callback). Use Reset() only while both callbacks are stopped.
class MidiNoteControl final {
 public:
  static constexpr float kKnobChange = 0.005f;
  static constexpr float kCvChangeSemitones = 0.2f;

  /// MIDI channel is zero-based here, i.e. 0 corresponds to MIDI channel 1.
  // The selected channel and neutral bend must exist before the first
  // callbacks even on firmware that does not run dynamic initializers.
  explicit constexpr MidiNoteControl(uint8_t channel = 0) noexcept
      : channel_(channel) {}

  void Reset() noexcept {
    ResetHeld();
    note_ = 0;
    velocity_ = 0;
    event_serial_ = 0;
    producer_generation_ = 0;
    generation_.store(0, std::memory_order_relaxed);
    Publish();
    bend_.store(8192, std::memory_order_relaxed);
    observed_serial_ = 0;
    live_session_ = 0;
    was_connected_ = false;
    owns_pitch_ = false;
    knob_anchor_ = 0.0f;
    cv_anchor_ = 0.0f;
  }

  /// USB-MIDI 1.0 four-byte Event Packets; partial packets are ignored.
  void Receive(const uint8_t* packets, std::size_t bytes) noexcept {
    if (!packets) return;
    const auto observed_generation = generation_.load(std::memory_order_acquire);
    if (producer_generation_ != observed_generation) {
      producer_generation_ = observed_generation;
      ResetHeld();
      bend_.store(8192, std::memory_order_relaxed);
      Publish();
    }
    for (std::size_t i = 0; bytes - i >= 4U; i += 4U) {
      const uint8_t cin = packets[i] & 0x0f;
      const uint8_t status = packets[i + 1U];
      const uint8_t type = status >> 4;
      const uint8_t a = packets[i + 2U];
      const uint8_t b = packets[i + 3U];
      if ((status & 0x0f) != channel_ || cin != type || a > 127U || b > 127U)
        continue;
      if (type == 0x9U && b != 0U) {
        if (!IsHeld(a)) {
          held_[a / 32U] |= uint32_t{1} << (a % 32U);
          ++held_count_;
        }
        note_ = a;
        velocity_ = b;
        event_serial_ = (event_serial_ + 1U) & kSerialMask;
        Publish();
      } else if (type == 0x8U || type == 0x9U) {
        if (IsHeld(a)) {
          held_[a / 32U] &= ~(uint32_t{1} << (a % 32U));
          --held_count_;
          Publish();
        }
      } else if (type == 0xbU && (a == 120U || a == 123U)) {
        ResetHeld();
        Publish();
      } else if (type == 0xeU) {
        bend_.store(a | (uint32_t{b} << 7U), std::memory_order_release);
      }
    }
  }

  /// Resolve absolute note ownership against meaningful physical movement.
  /// Pass the raw (0..1) knob and calibrated CV in semitones. An unpatched
  /// input's ADC value is always ignored. A new Note On wins its update.
  MidiNoteState Poll(float knob, float cv_semitones, bool cv_patched,
                     bool connected = true) noexcept {
    const auto value = packed_.load(std::memory_order_acquire);
    const uint32_t serial = value >> kSerialShift;
    const float stable_knob = std::isfinite(knob) ? knob : knob_anchor_;
    const float effective_cv = !cv_patched ? 0.0f :
        (std::isfinite(cv_semitones) ? cv_semitones : cv_anchor_);
    const bool trigger = connected && serial != observed_serial_;
    if (!connected) {
      if (was_connected_)
        generation_.fetch_add(1U, std::memory_order_release);
      owns_pitch_ = false;
    } else if (trigger) {
      live_session_ = generation_.load(std::memory_order_relaxed);
      owns_pitch_ = true;
      knob_anchor_ = stable_knob;
      cv_anchor_ = effective_cv;
    } else if (owns_pitch_ &&
               (std::fabs(stable_knob - knob_anchor_) >= kKnobChange ||
                std::fabs(effective_cv - cv_anchor_) >= kCvChangeSemitones)) {
      owns_pitch_ = false;
    }
    observed_serial_ = serial;
    was_connected_ = connected;
    const int bend = static_cast<int>(bend_.load(std::memory_order_acquire)) - 8192;
    return {static_cast<uint8_t>(value & 127U),
            static_cast<uint8_t>((value >> 7U) & 127U),
            static_cast<float>(bend) * (bend < 0 ? 2.0f / 8192.0f :
                                                  2.0f / 8191.0f),
            owns_pitch_, connected && (value & kGateBit) &&
                (trigger || live_session_ == generation_.load(std::memory_order_relaxed)),
            trigger};
  }

 private:
  static_assert(ATOMIC_INT_LOCK_FREE == 2, "MIDI control needs lock-free words");
  static constexpr uint32_t kGateBit = 1U << 14U;
  static constexpr uint32_t kSerialShift = 15U;
  static constexpr uint32_t kSerialMask = 0x1ffffU;

  bool IsHeld(uint8_t note) const noexcept {
    return (held_[note / 32U] & (uint32_t{1} << (note % 32U))) != 0U;
  }

  void ResetHeld() noexcept {
    for (auto& word : held_) word = 0;
    held_count_ = 0;
  }

  void Publish() noexcept {
    packed_.store(uint32_t{note_} | (uint32_t{velocity_} << 7U) |
        (held_count_ ? kGateBit : 0U) | (event_serial_ << kSerialShift),
        std::memory_order_release);
  }

  const uint8_t channel_;
  uint32_t held_[4] = {};
  unsigned held_count_ = 0;
  uint8_t note_ = 0;
  uint8_t velocity_ = 0;
  uint32_t event_serial_ = 0;
  uint32_t producer_generation_ = 0;
  std::atomic<uint32_t> packed_{0};
  std::atomic<uint32_t> bend_{8192};
  std::atomic<uint32_t> generation_{0};
  uint32_t observed_serial_ = 0;
  uint32_t live_session_ = 0;
  bool was_connected_ = false;
  bool owns_pitch_ = false;
  float knob_anchor_ = 0.0f;
  float cv_anchor_ = 0.0f;
};

}  // namespace control
}  // namespace goho

#endif  // GOHO_CORE_CONTROL_MIDI_NOTE_CONTROL_H_
