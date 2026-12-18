#include "bennu/midi_pitch_control.h"

namespace beads {

MidiPitchControl::MidiPitchControl() noexcept
    : pending_bend_event_(0U), arbiter_() {
}

void MidiPitchControl::Reset() noexcept {
  pending_bend_event_.store(0U, std::memory_order_release);
  arbiter_.Reset();
}

void MidiPitchControl::OnPitchBend(uint16_t value) noexcept {
  if (value > 16383U) {
    value = 16383U;
  }
  pending_bend_event_.store(0x80000000U | value,
                            std::memory_order_release);
}

float MidiPitchControl::Apply(float physical_value) noexcept {
  const uint32_t event = pending_bend_event_.exchange(
      0U, std::memory_order_acq_rel);
  return arbiter_.Process(
      physical_value, (event & 0x80000000U) != 0U,
      static_cast<uint16_t>(event & 0x3fffU));
}

float MidiPitchControl::pitch_bend_semitones() const noexcept {
  return arbiter_.pitch_bend_semitones();
}

}  // namespace beads
