#include "bennu/drivers/codec.h"
#include "bennu/drivers/usb_audio_diag.h"
#ifdef GOHO_BENNU_CAPTURE_SYNC
#include "bennu/drivers/usb_audio.h"
#endif

#include "goho_core/board/goho_h743/gate_input.h"

namespace beads {

Codec* Codec::instance_ = NULL;

bool Codec::Init() noexcept {
  callback_ = NULL;
  if (!runtime_.Init()) {
    instance_ = NULL;
    return false;
  }
  instance_ = this;
  return true;
}

bool Codec::Start(std::int32_t sample_rate_hz,
                  std::size_t block_size,
                  FillBufferCallback callback) noexcept {
  if (callback == NULL) return false;
#ifdef GOHO_BENNU_CAPTURE_SYNC
  UsbAudio::CaptureCodecRate(0);
#endif
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  usb_diag::CodecStarting();
#endif
  callback_ = callback;
  if (!runtime_.Start(static_cast<std::uint32_t>(sample_rate_hz),
                      block_size,
                      ProcessBlock,
                      this)) {
    callback_ = NULL;
    return false;
  }
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  usb_diag::CodecStarted(static_cast<std::uint32_t>(sample_rate_hz));
#endif
#ifdef GOHO_BENNU_CAPTURE_SYNC
  UsbAudio::CaptureCodecRate(static_cast<std::uint32_t>(sample_rate_hz));
#endif
  return true;
}

void Codec::Stop() noexcept {
#ifdef GOHO_BENNU_CAPTURE_SYNC
  UsbAudio::CaptureCodecRate(0);
#endif
  callback_ = NULL;
  runtime_.Stop();
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  usb_diag::CodecStopped();
#endif
}

void Codec::ProcessBlock(void* context,
                         const std::uint32_t* gpio_samples,
                         const Frame* input,
                         Frame* output,
                         std::size_t frames) noexcept {
  Codec* codec = static_cast<Codec*>(context);
  if (codec == NULL || codec->callback_ == NULL || gpio_samples == NULL ||
      frames > kMaxCodecBlockSize) {
    return;
  }
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  const auto cycle = usb_diag::AudioBegin();
#endif

  for (std::size_t i = 0U; i < frames; ++i) {
    const std::uint32_t pins = gpio_samples[i];
    const bool seed_active = goho::board::h743::GateActiveFromActiveLow(
        (pins & SEED_GPIO_PIN) != 0U, true);
    const bool freeze_active = goho::board::h743::GateActiveFromActiveLow(
        (pins & FREEZE_GPIO_PIN) != 0U, true);
    std::uint8_t event = seed_active ? EVENT_SEED : 0U;
    if (freeze_active) event |= EVENT_FREEZE;
    codec->events_[i] = static_cast<Event>(event);
  }
  codec->callback_(codec->events_, input, output, frames);
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  usb_diag::AudioEnd(cycle, static_cast<std::uint32_t>(frames));
#endif
}

}  // namespace beads
