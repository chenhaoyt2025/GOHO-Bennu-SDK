#ifndef GOHO_BEADS_USB_MIDI_DESCRIPTOR_ADAPTER_H_
#define GOHO_BEADS_USB_MIDI_DESCRIPTOR_ADAPTER_H_

#include "goho_core/usb/midi_descriptor_adapter.h"

namespace beads {
using goho::usb::InstallMidiDescriptorAdapter;
inline bool InstallUsbMidiDescriptorAdapter() noexcept {
  return InstallMidiDescriptorAdapter();
}
}  // namespace beads

#endif  // GOHO_BEADS_USB_MIDI_DESCRIPTOR_ADAPTER_H_
