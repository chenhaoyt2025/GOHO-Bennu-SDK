#ifndef BEADS_MIDI_PITCH_CONTROL_H_
#define BEADS_MIDI_PITCH_CONTROL_H_

#include <stdint.h>
#include <atomic>

#include "goho_core/control/pitch_control_arbiter.h"
#include "stmlib/stmlib.h"

namespace beads {

/** Applies 14-bit USB MIDI Pitch Bend as a +/-2-semitone offset to Pitch. */
class MidiPitchControl {
 public:
  MidiPitchControl() noexcept;
  ~MidiPitchControl() noexcept { }

  /**
   * Resets the bend amount to its neutral MIDI center.
   */
  void Reset() noexcept;

  /**
   * Updates the semitone offset from a MIDI 1.0 Pitch Bend value.
   * @param value 14-bit bend value in [0, 16383], with 8192 as neutral.
   */
  void OnPitchBend(uint16_t value) noexcept;

  /**
   * Adds the current Pitch Bend offset to the physical Pitch value.
   * @param physical_value Original filtered/non-linear potentiometer value.
   * @return Pitch value in the original BEADS semitone domain.
   */
  float Apply(float physical_value) noexcept;

  float pitch_bend_semitones() const noexcept;
  bool midi_owns_control() const noexcept {
    return arbiter_.midi_owns_control();
  }

 private:
  std::atomic<uint32_t> pending_bend_event_;
  goho::control::PitchControlArbiter arbiter_;

  DISALLOW_COPY_AND_ASSIGN(MidiPitchControl);
};

}  // namespace beads

#endif  // BEADS_MIDI_PITCH_CONTROL_H_
