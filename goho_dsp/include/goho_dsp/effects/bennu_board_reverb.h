#ifndef GOHO_DSP_EFFECTS_BENNU_BOARD_REVERB_H_
#define GOHO_DSP_EFFECTS_BENNU_BOARD_REVERB_H_

#include "goho_dsp/effects/reverb.h"
#include "goho_dsp/effects/reverb_control.h"

namespace goho {
namespace dsp {
namespace effects {

enum class BennuReverbDigitalPath { kEffect, kSynth };

/// Stock Bennu digital post-mix reverb for a port replacing the full DSP path.
/// Provide a Reverb previously initialized with its own 32768-sample buffer
/// and the active callback sample rate. Pass the existing SDK board amount
/// after stock physical control, CV assignment and CDC REV precedence.
/// Call once after all native DSP, dry/wet and optional DJ filter, before
/// the final output safety and the shared DAC/USB capture block. Wet-only
/// plugins must not call this: Processor::Process already supplies it there.
inline void ProcessBennuBoardReverb(Reverb& board_reverb,
                                    BennuReverbDigitalPath path,
                                    float board_amount,
                                    ::beads::FloatFrame* frames,
                                    std::size_t count) noexcept {
  if (!frames || !count) return;
  const ReverbControlRange control = MapReverbControl(board_amount);
  const float reverb = control.original_amount;
  const float reverb_mix = reverb * reverb *
      (path == BennuReverbDigitalPath::kSynth ? 0.8f : 0.9f);
  const float reverb_time = reverb * reverb * reverb;
  board_reverb.set_mix(reverb_mix);
  board_reverb.set_time(ExtendedReverbFeedback(
      0.3f + 0.6f * reverb_time, control.extension));
  board_reverb.set_lp(ExtendedReverbLowPass(
      0.6f, ReverbFilterProfile::kDigital, control.extension));
  board_reverb.set_diffusion(ExtendedReverbDiffusion(control.extension));
  board_reverb.set_density(ExtendedReverbDensity(control.extension));
  board_reverb.Process(frames, count);
}

}  // namespace effects
}  // namespace dsp
}  // namespace goho

#endif  // GOHO_DSP_EFFECTS_BENNU_BOARD_REVERB_H_
