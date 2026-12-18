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
// Original BEADS two-point fit and the coordinate adapter used by Bennu.

#ifndef GOHO_BENNU_PANEL_CALIBRATION_FIT_H_
#define GOHO_BENNU_PANEL_CALIBRATION_FIT_H_

#include <cmath>

#include "stmlib/stmlib.h"

namespace beads {
namespace panel_calibration {

class CalibratorChannel {
 public:
  CalibratorChannel() { }
  ~CalibratorChannel() { }

  void Init() {
    measurement_[0] = measurement_[1] = 0.0f;
    expected_value_[0] = expected_value_[1] = 0.0f;
  }

  void Acquire(int step, float measurement, float expected_value) {
    measurement_[step] = measurement;
    expected_value_[step] = expected_value;
  }

  inline float scale() const {
    float d = measurement_[1] - measurement_[0];
    if (d == 0.0f) {
      return 0.0f;
    }
    return (expected_value_[1] - expected_value_[0]) / d;
  }

  inline float offset() const {
    return expected_value_[0] - scale() * measurement_[0];
  }

 private:
  float measurement_[2];
  float expected_value_[2];

  DISALLOW_COPY_AND_ASSIGN(CalibratorChannel);
};

// GOHO's corrected hardware coordinate is the inverse of the original BEADS
// normalized ADC coordinate for Bennu's reverse-polarity CV inputs.
inline float ToBeadsCoordinate(float goho_hardware_normalized) noexcept {
  return 1.0f - goho_hardware_normalized;
}

// Convert the unchanged BEADS affine fit f(r)=scale*r+offset to GOHO's
// corrected coordinate x=1-r: f(x)=(-scale)*x+(scale+offset).
inline bool ConvertBeadsFitToGohoRuntime(
    const CalibratorChannel& channel,
    float expected_beads_scale,
    float* runtime_scale,
    float* runtime_offset) noexcept {
  if (runtime_scale == nullptr || runtime_offset == nullptr ||
      !std::isfinite(expected_beads_scale) || expected_beads_scale == 0.0f) {
    return false;
  }

  const float beads_scale = channel.scale();
  const float beads_offset = channel.offset();
  if (!std::isfinite(beads_scale) || !std::isfinite(beads_offset) ||
      std::fabs((beads_scale - expected_beads_scale) /
                expected_beads_scale) > 0.1f) {
    return false;
  }

  const float converted_scale = -beads_scale;
  const float converted_offset = beads_scale + beads_offset;
  if (!std::isfinite(converted_scale) || !std::isfinite(converted_offset)) {
    return false;
  }

  *runtime_scale = converted_scale;
  *runtime_offset = converted_offset;
  return true;
}

}  // namespace panel_calibration
}  // namespace beads

#endif  // GOHO_BENNU_PANEL_CALIBRATION_FIT_H_
