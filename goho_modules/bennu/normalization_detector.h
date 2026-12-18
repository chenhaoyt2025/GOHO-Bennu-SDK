// Copyright 2019 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Detection of normalization for the SEED, CV, and audio inputs.

#ifndef BEADS_NORMALIZATION_DETECTOR_H_
#define BEADS_NORMALIZATION_DETECTOR_H_

#include "stmlib/stmlib.h"

#include "bennu/drivers/codec.h"
#include "bennu/drivers/cv_adc.h"
#include "goho_core/board/goho_h743/jack_probe.h"

namespace beads {
  
enum NormalizationDetectorChannel {
  NORMALIZATION_DETECTOR_CHANNEL_SEED,
  NORMALIZATION_DETECTOR_CHANNEL_TIME_CV,
  NORMALIZATION_DETECTOR_CHANNEL_SIZE_CV,
  NORMALIZATION_DETECTOR_CHANNEL_SHAPE_CV,
  NORMALIZATION_DETECTOR_CHANNEL_PITCH_CV,
  NORMALIZATION_DETECTOR_CHANNEL_DENSITY_CV,
  NORMALIZATION_DETECTOR_CHANNEL_AUDIO_LEFT,
  NORMALIZATION_DETECTOR_CHANNEL_AUDIO_RIGHT,
  NORMALIZATION_DETECTOR_CHANNEL_LAST
};

class NormalizationDetector {
 public:
  NormalizationDetector() { }
  ~NormalizationDetector() { }

  void Init(int prescaler);
  void Process(
      const Codec::Event& codec_event,
      const Codec::Frame& codec_in,
      const uint16_t* cv_values);

  inline bool normalized(NormalizationDetectorChannel channel) const {
    return !probe_.connected(
        static_cast<goho::board::h743::JackProbeChannel>(channel));
  }

  inline bool decision_ready() const {
    return probe_.decision_ready();
  }
  
  inline bool mono() {
    return probe_.mono();
  }
  
  inline bool no_input() {
    return probe_.no_input();
  }
  
  inline void Stop() {
    probe_.Stop();
  }

  inline void Start() {
    probe_.Start();
  }

 private:
  goho::board::h743::JackProbe probe_;

  DISALLOW_COPY_AND_ASSIGN(NormalizationDetector);
};

}  // namespace beads

#endif  // BEADS_NORMALIZATION_DETECTOR_H_
