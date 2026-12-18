#ifndef GOHO_CORE_USB_MIDI_DESCRIPTOR_H_
#define GOHO_CORE_USB_MIDI_DESCRIPTOR_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace usb {

/**
 * Repairs the MIDIStreaming tail emitted by the current composite descriptor
 * builder without changing the shared USB middleware.
 *
 * The source must be a full-speed CDC + Audio + MIDI configuration containing
 * one AudioControl header and one MIDIStreaming interface as its final
 * function. The MIDI interface must already expose exactly one bulk IN and
 * one bulk OUT endpoint, which this function reuses. It also adds the MIDI
 * interface to the Audio Interface Collection. The function fails closed on
 * malformed or unexpected input.
 *
 * @param source Original configuration descriptor bytes.
 * @param source_size Number of valid bytes in source.
 * @param destination Output buffer; it must not overlap source.
 * @param destination_capacity Capacity of destination in bytes.
 * @param destination_size Receives the repaired descriptor length on success.
 * @return True when a complete, bounded MIDI 1.0 descriptor suffix was built.
 */
bool RepairMidiStreamingDescriptor(const uint8_t* source,
                                   size_t source_size,
                                   uint8_t* destination,
                                   size_t destination_capacity,
                                   size_t* destination_size) noexcept;

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_MIDI_DESCRIPTOR_H_
