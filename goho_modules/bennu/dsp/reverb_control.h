// Compatibility names for the shared GOHO Reverb control mapping.

#ifndef BEADS_DSP_REVERB_CONTROL_H_
#define BEADS_DSP_REVERB_CONTROL_H_

#include "goho_dsp/effects/reverb_control.h"

namespace beads {

using goho::dsp::effects::ExtendedReverbDensity;
using goho::dsp::effects::ExtendedReverbDiffusion;
using goho::dsp::effects::ExtendedReverbFeedback;
using goho::dsp::effects::ExtendedReverbLowPass;
using goho::dsp::effects::kExtendedReverbDensity;
using goho::dsp::effects::kExtendedReverbDiffusion;
using goho::dsp::effects::kExtendedReverbFeedbackLimit;
using goho::dsp::effects::kOriginalReverbDiffusion;
using goho::dsp::effects::kOriginalReverbMaxPosition;
using goho::dsp::effects::MapReverbControl;
using goho::dsp::effects::ReverbControlRange;
using goho::dsp::effects::ReverbDarkTailCoefficient;
using goho::dsp::effects::ReverbExtensionAmount;
using goho::dsp::effects::ReverbFilterProfile;

}  // namespace beads

#endif  // BEADS_DSP_REVERB_CONTROL_H_
