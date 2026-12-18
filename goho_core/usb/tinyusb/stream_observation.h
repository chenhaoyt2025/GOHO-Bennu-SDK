#ifndef GOHO_CORE_USB_TINYUSB_STREAM_OBSERVATION_H_
#define GOHO_CORE_USB_TINYUSB_STREAM_OBSERVATION_H_

#include <cstdint>

namespace goho {
namespace usb {

// A single coherent word for UI observation only. It neither gates audio
// traffic nor represents clock validity or SRC generation.
struct StreamObservation {
  std::uint32_t bits;
  enum : std::uint32_t {
    kCapture = 1U,
    kPlayback = 2U,
    kCapturePreceded = 4U,
    kSessionUnit = 8U,
    kFlags = 7U,
  };

  bool capture_open() const noexcept { return (bits & kCapture) != 0U; }
  bool playback_open() const noexcept { return (bits & kPlayback) != 0U; }
  bool capture_preceded() const noexcept {
    return (bits & kCapturePreceded) != 0U;
  }
  std::uint32_t session() const noexcept { return bits & ~kFlags; }

  StreamObservation WithCapture(bool open) const noexcept {
    return {open ? bits | kCapture : bits & ~(kCapture | kCapturePreceded)};
  }

  StreamObservation WithPlayback(bool open) const noexcept {
    if (!open) return {bits & ~(kPlayback | kCapturePreceded)};
    if (playback_open()) return *this;
    std::uint32_t next = session() + kSessionUnit;
    if (next == 0U) next = kSessionUnit;  // Zero is the no-request sentinel.
    return {next | kPlayback |
            (capture_open() ? kCapture | kCapturePreceded : 0U)};
  }
};

StreamObservation ObserveTinyUsbStreams() noexcept;

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_TINYUSB_STREAM_OBSERVATION_H_
