#ifndef GOHO_CORE_USB_MIDI_DESCRIPTOR_ADAPTER_H_
#define GOHO_CORE_USB_MIDI_DESCRIPTOR_ADAPTER_H_

namespace goho {
namespace usb {

/** Installs bounded MIDI descriptor repair around the composite builder. */
bool InstallMidiDescriptorAdapter() noexcept;

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_MIDI_DESCRIPTOR_ADAPTER_H_
