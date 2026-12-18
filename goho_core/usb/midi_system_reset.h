#ifndef GOHO_CORE_USB_MIDI_SYSTEM_RESET_H_
#define GOHO_CORE_USB_MIDI_SYSTEM_RESET_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace usb {

/** Detects MIDI 1.0 System Reset in complete USB-MIDI event packets. */
inline bool ContainsMidiSystemReset(const std::uint8_t* data,
                                    std::size_t length) noexcept {
  if (data == nullptr || length < 4U || (length & 3U) != 0U) {
    return false;
  }
  for (std::size_t offset = 0U; offset < length; offset += 4U) {
    if ((data[offset] & 0x0fU) == 0x0fU && data[offset + 1U] == 0xffU) {
      return true;
    }
  }
  return false;
}

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_MIDI_SYSTEM_RESET_H_
