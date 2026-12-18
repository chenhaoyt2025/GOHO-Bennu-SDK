#ifndef GOHO_CORE_USB_USB_AUDIO_H_
#define GOHO_CORE_USB_USB_AUDIO_H_

#include <cstddef>
#include <cstdint>

#include "goho_core/audio/pcm_frame.h"

namespace goho {
namespace usb {

/**
 * Notify the USB backend of the internal audio-engine rate (24/32/48 kHz).
 * USB Audio remains fixed at 48 kHz; unsupported rates disable audio processing.
 */
void SetAudioClockRate(std::uint32_t rate_hz) noexcept;
bool AudioClockValid() noexcept;

/** True when the backend reports its Playback path as active; Capture alone is false. */
bool PlaybackEnabled() noexcept;

/** True while Playback PCM has arrived recently; valid digital silence counts. */
bool PlaybackInputSignal() noexcept;

/** Read one interleaved stereo playback frame. Returns false and writes silence if empty. */
bool ReadPlaybackFrame(audio::PcmFrame* frame) noexcept;

/** Submit interleaved stereo PCM frames for USB Capture. */
void WriteCaptureBlock(const audio::PcmFrame* frames, std::size_t frame_count) noexcept;

/** Backend counters; unsupported counters return zero. */
std::uint32_t PlaybackUnderruns() noexcept;
std::uint32_t PlaybackOverruns() noexcept;
std::uint32_t CaptureUnderruns() noexcept;
std::uint32_t CaptureOverruns() noexcept;

}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_USB_AUDIO_H_
