#ifndef GOHO_DSP_EFFECTS_REVERB_H_
#define GOHO_DSP_EFFECTS_REVERB_H_

#include <cstddef>

#include "bennu/dsp/frame.h"
#include "bennu/dsp/fx/reverb.h"

namespace goho {
namespace dsp {
namespace effects {

// Shared public entry point for the mature GOHO stereo reverb. The alias keeps
// the established algorithm, state layout, and parameter behavior exact.
using Reverb = ::beads::Reverb;

constexpr std::size_t kReverbBufferSamples = 32768U;

}  // namespace effects
}  // namespace dsp
}  // namespace goho

#endif  // GOHO_DSP_EFFECTS_REVERB_H_
