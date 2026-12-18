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
// Scale/offset computation for channel calibration.

#ifndef BEADS_CALIBRATOR_H_
#define BEADS_CALIBRATOR_H_

#include <cmath>

#include "stmlib/stmlib.h"

#include "bennu/cv_reader.h"
#include "bennu/normalization_detector.h"
#include "bennu/panel_calibration_fit.h"
#include "bennu/settings.h"

namespace beads {

class Calibrator {
 public:
  Calibrator() { }
  ~Calibrator() { }
  
  void Init(
      Settings* settings,
      CvReader* cv_reader,
      NormalizationDetector* normalization_detector) {
    calibration_data_ = settings->mutable_user_data()->cv_input;
    cv_reader_ = cv_reader;
    normalization_detector_ = normalization_detector;
    calibrator_[0].Init();
    calibrator_[1].Init();
    settings_ = settings;
  }
  
  inline void Start() {
    normalization_detector_->Stop();
  }
  
  inline void CalibrateOffsets() {
    for (int i = 0; i < CV_ADC_CHANNEL_LAST; ++i) {
      if (i != CV_ADC_CHANNEL_PITCH && i != CV_ADC_CHANNEL_DENSITY) {
        calibration_data_[i].runtime.offset =
            -calibration_data_[i].runtime.scale *
            cv_reader_->hardware_calibrated_unscaled_cv(CvAdcChannel(i));
      }
    }
    normalization_detector_->Start();
  }
  
  inline bool Calibrate(CvAdcChannel channel, int step, float expected_value) {
    panel_calibration::CalibratorChannel* c = \
        &calibrator_[channel == CV_ADC_CHANNEL_PITCH ? 0 : 1];
    const float goho_measurement =
        cv_reader_->hardware_calibrated_unscaled_cv(channel);
    const float beads_measurement =
        panel_calibration::ToBeadsCoordinate(goho_measurement);
    if (!std::isfinite(beads_measurement) || !std::isfinite(expected_value)) {
      return false;
    }
    c->Acquire(step, beads_measurement, expected_value);
    if (step == 1) {
      const float expected_scale =
          channel == CV_ADC_CHANNEL_PITCH ? -120.0f : -2.0f;
      float runtime_scale = 0.0f;
      float runtime_offset = 0.0f;
      if (!panel_calibration::ConvertBeadsFitToGohoRuntime(
              *c, expected_scale, &runtime_scale, &runtime_offset)) {
        return false;
      }
      calibration_data_[channel].runtime.scale = runtime_scale;
      calibration_data_[channel].runtime.offset = runtime_offset;
    }
    return true;
  }
  
  inline void Save() {
    settings_->SavePersistentData();
  }
  
 private:
  panel_calibration::CalibratorChannel calibrator_[2];
  
  goho::platform::CalibrationProfile* calibration_data_;
  CvReader* cv_reader_;
  NormalizationDetector* normalization_detector_;
  Settings* settings_;
  
  DISALLOW_COPY_AND_ASSIGN(Calibrator);
};

}  // namespace beads

#endif  // BEADS_CALIBRATOR_H_
