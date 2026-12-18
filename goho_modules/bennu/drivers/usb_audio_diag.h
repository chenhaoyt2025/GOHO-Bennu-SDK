#ifndef GOHO_BENNU_USB_AUDIO_DIAG_H_
#define GOHO_BENNU_USB_AUDIO_DIAG_H_

#ifdef GOHO_BENNU_USB_AUDIO_DIAG
#include <cstdint>
#include "goho_core/usb/usb_cdc.h"

namespace beads {
namespace usb_diag {

// These callbacks only collect observations. CDC formatting is foreground-only.
void CodecStarting();
void CodecStarted(std::uint32_t rate);
void CodecStopped();
std::uint32_t AudioBegin();
void AudioEnd(std::uint32_t cycle, std::uint32_t frames);
void RingStart();
void RingStop();
void PlaybackInput(std::uint32_t frames, std::uint32_t dropped);
void PlaybackPop(bool frame);
void CaptureInput(std::uint32_t frames, std::uint32_t dropped);
void CaptureOutput(std::uint32_t frames, std::uint32_t missing);
#ifdef GOHO_BENNU_CAPTURE_SYNC
void CaptureWait(bool starvation);
#endif
void UsbPacket(bool input, std::uint32_t bytes);
void UsbSubmit(bool input, std::uint32_t status, std::uint32_t bytes);
void UsbIncomplete(bool input);
void UsbAlt(bool input, bool enabled);
void UsbReset();
void UsbSuspend(bool suspended);
void Snapshot(std::uint32_t media, bool reset);
void Poll(goho::usb::Cdc& cdc);

}  // namespace usb_diag
}  // namespace beads
#endif
#endif
