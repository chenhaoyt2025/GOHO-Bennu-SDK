#ifndef GOHO_CORE_USB_USB_MIDI_H_
#define GOHO_CORE_USB_USB_MIDI_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace usb {

using MidiReceiveHandler = void (*)(void* context, std::uint8_t* events,
                                    std::uint32_t byte_count);

/** Install the product's USB MIDI 1.0 event handler before USB initialization. */
void SetMidiReceiveHandler(void* context, MidiReceiveHandler handler) noexcept;

/** True when the selected USB backend has mounted the MIDI function. */
bool MidiConfigured() noexcept;

/** Transmit exactly one four-byte USB MIDI event packet. */
bool MidiTransmit(const std::uint8_t* events, std::size_t byte_count) noexcept;

/** Backend receive bridge; product code should register a handler instead. */
void DispatchMidiReceive(std::uint8_t* events,
                         std::uint32_t byte_count) noexcept;

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_USB_MIDI_H_
