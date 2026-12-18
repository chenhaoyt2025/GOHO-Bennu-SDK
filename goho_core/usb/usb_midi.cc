#include "goho_core/usb/usb_midi.h"

namespace {
void* receive_context = nullptr;
goho::usb::MidiReceiveHandler receive_handler = nullptr;
}

extern "C" {
std::uint8_t GohoUsb_MidiIsConfigured(void);
std::uint8_t GohoUsb_MidiTransmit(const std::uint8_t* data,
                                  std::uint32_t length);
}

namespace goho {
namespace usb {

void SetMidiReceiveHandler(void* context,
                           MidiReceiveHandler handler) noexcept {
  receive_context = context;
  receive_handler = handler;
}

bool MidiConfigured() noexcept {
  return GohoUsb_MidiIsConfigured() != 0U;
}

bool MidiTransmit(const std::uint8_t* events,
                  std::size_t byte_count) noexcept {
  return events != nullptr && byte_count == 4U &&
      GohoUsb_MidiTransmit(events, static_cast<std::uint32_t>(byte_count)) != 0U;
}

void DispatchMidiReceive(std::uint8_t* events,
                         std::uint32_t byte_count) noexcept {
  MidiReceiveHandler handler = receive_handler;
  if (handler != nullptr && events != nullptr && byte_count != 0U &&
      (byte_count % 4U) == 0U) {
    handler(receive_context, events, byte_count);
  }
}

}  // namespace usb
}  // namespace goho

extern "C" void GohoUsb_MidiReceive(std::uint8_t* events,
                                    std::uint32_t byte_count) {
  goho::usb::DispatchMidiReceive(events, byte_count);
}
