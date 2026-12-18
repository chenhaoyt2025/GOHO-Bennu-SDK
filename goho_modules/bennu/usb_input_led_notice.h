#ifndef GOHO_BENNU_USB_INPUT_LED_NOTICE_H_
#define GOHO_BENNU_USB_INPUT_LED_NOTICE_H_

#include <cstdint>

#include "goho_core/usb/tinyusb/stream_observation.h"

namespace goho {
namespace bennu {

// Foreground only. Evaluate the first observed valid PCM once per real
// Playback session. A short dropout/invalid clock does not undo that decision.
class UsbInputLedRequest {
 public:
  std::uint32_t Update(usb::StreamObservation streams, bool pcm,
                       bool auto_mode, bool usb_selected,
                       bool line_selected) noexcept {
    const auto session = streams.session();
    if (session != session_) {
      session_ = session;
      examined_ = false;
      requested_ = false;
    }
    if (!streams.playback_open()) {
      requested_ = false;
      return 0U;
    }
    if (!examined_ && pcm) {
      examined_ = true;
      requested_ = streams.capture_preceded() && auto_mode &&
                   usb_selected && !line_selected;
    }
    if (!streams.capture_preceded() || !auto_mode || line_selected)
      requested_ = false;
    return requested_ ? session_ : 0U;
  }

 private:
  std::uint32_t session_ = 0U;
  bool examined_ = false;
  bool requested_ = false;
};

enum class InputLedFrame { kNormal, kDark, kBright };

// UI heartbeat only. Absolute millisecond phases avoid cumulative drift or
// replaying pulses after a late tick.
class UsbInputLedNotice {
 public:
  InputLedFrame Tick(std::uint32_t now, std::uint32_t request,
                     usb::StreamObservation streams, bool normal_ui) noexcept {
    if (request != 0U && request != seen_) {
      seen_ = request;
      start_ = now;
      running_ = true;
    }
    if (request == 0U || streams.session() != request ||
        !streams.playback_open() || !streams.capture_preceded() ||
        !normal_ui || !running_) {
      running_ = false;
      return InputLedFrame::kNormal;
    }
    const std::uint32_t elapsed = now - start_;
    if (elapsed >= 1500U) {
      running_ = false;
      return InputLedFrame::kNormal;
    }
#if defined(GOHO_BENNU_LED_FAST_NOTICE) && GOHO_BENNU_LED_FAST_NOTICE
    return elapsed % 150U < 50U ? InputLedFrame::kBright : InputLedFrame::kDark;
#else
    constexpr std::uint32_t pulses[] = {0U, 400U, 700U, 900U, 1000U,
                                       1100U, 1200U, 1300U, 1400U};
    for (const auto start : pulses)
      if (elapsed >= start && elapsed - start < 50U)
        return InputLedFrame::kBright;
    return InputLedFrame::kDark;
#endif
  }

 private:
  std::uint32_t seen_ = 0U;
  std::uint32_t start_ = 0U;
  bool running_ = false;
};

}  // namespace bennu
}  // namespace goho

#endif  // GOHO_BENNU_USB_INPUT_LED_NOTICE_H_
