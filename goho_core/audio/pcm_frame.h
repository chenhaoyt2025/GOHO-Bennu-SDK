#ifndef GOHO_CORE_AUDIO_PCM_FRAME_H_
#define GOHO_CORE_AUDIO_PCM_FRAME_H_

#include <cstdint>

namespace goho {
namespace audio {

/** Interleaved signed 32-bit left/right PCM frame shared across GOHO APIs. */
struct PcmFrame {
  std::int32_t l;
  std::int32_t r;
} __attribute__((packed, aligned(4)));

static_assert(sizeof(PcmFrame) == 8U, "GOHO stereo PCM frame must be 8 bytes");

}  // namespace audio
}  // namespace goho

#endif  // GOHO_CORE_AUDIO_PCM_FRAME_H_
