#ifndef BEADS_OPERATING_STATE_LED_H_
#define BEADS_OPERATING_STATE_LED_H_

#include <cstdint>

namespace beads {

/** Maps the currently selected audio source to the idle WS2812 ring slot. */
enum class OperatingStateLedSlot : std::uint8_t {
  kAuto = 0U,
  kUsb = 1U,
  kLine = 2U,
  kSynth = 3U,
};

/**
 * Selects the visible source using the same LINE > USB > SYNTH priority as
 * automatic audio routing. Explicit source modes are passed as one active
 * flag, so a selected but silent USB input still remains visible as USB.
 */
inline OperatingStateLedSlot ResolveOperatingStateLedSlot(
    bool line_selected, bool usb_selected, bool synth_selected) noexcept {
  if (line_selected) {
    return OperatingStateLedSlot::kLine;
  }
  if (usb_selected) {
    return OperatingStateLedSlot::kUsb;
  }
  if (synth_selected) {
    return OperatingStateLedSlot::kSynth;
  }
  return OperatingStateLedSlot::kAuto;
}

}  // namespace beads

#endif  // BEADS_OPERATING_STATE_LED_H_
