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
// CV reader.

#ifndef BEADS_CV_READER_H_
#define BEADS_CV_READER_H_

#include "stmlib/stmlib.h"
#include "stmlib/dsp/dsp.h"
#include "stmlib/dsp/hysteresis_filter.h"
#include "goho_dsp/math/math.h"
#include "goho_lib/platform/cv_calibration.h"
#include "bennu/pitch_mapping.h"

#include "bennu/drivers/cv_adc.h"
#include "bennu/drivers/pots_adc.h"
#include "bennu/settings.h"

namespace beads {

class CvChannel {
 public:
  CvChannel();
  ~CvChannel();
  
  void Init(
      float lp_coefficient,
      float min,
      float max,
      const goho::platform::CalibrationProfile* calibration) {
    lp_coefficient_ = lp_coefficient;
    lp_ = 0.5f;
    value_ = (min + max) * 0.5f;
    min_ = min;
    max_ = max;
    calibration_ = calibration;
  }
  
  void Process(float corrected_normalized) {
    float v = corrected_normalized;
    ONE_POLE(lp_, v, lp_coefficient_);
    
    v = lp_;
    v = goho::platform::ApplyInputCalibration(*calibration_, v);
    CONSTRAIN(v, min_, max_)
    value_ = v;
  }
  
  inline float value() const { return value_; }
  inline float unscaled_value() const { return lp_; }
  inline float hardware_calibrated_unscaled_value() const {
    return calibration_->hardware.scale * lp_ +
        calibration_->hardware.offset;
  }
  inline float hardware_calibrate(float board_normalized) const {
    return calibration_->hardware.scale * board_normalized +
        calibration_->hardware.offset;
  }
  
 private:
  float value_;
  float lp_;
  float lp_coefficient_;
  float min_;
  float max_;
  const goho::platform::CalibrationProfile* calibration_;
  
  DISALLOW_COPY_AND_ASSIGN(CvChannel);
};

class PotChannel {
 public:
  PotChannel();
  ~PotChannel();
  
  enum Law {
    LAW_NORMAL,
    LAW_ATTENUVERTER,
    LAW_DETUNE
  };
  
  void Init(Law law, float lp_coefficient, float hysteresis) {
    law_ = law;

    lp_coefficient_ = lp_coefficient;
    lp_ = 0.0f;

    hysteresis_filter_.Init(hysteresis);
  }

  // This is the original BEADS Pitch law. Keep Pitch Bend as a separate
  // semitone offset so it does not replace this musical, non-linear response.
  static float DetuneValueFromNormalized(float normalized) {
    return OriginalBeadsDetuneValue(normalized);
  }
  
  void Process(uint16_t raw_value) {
    float v = float(raw_value) / 65536.0f;
    if (law_ == LAW_ATTENUVERTER) {
      v -= 0.5f;
      v = (2.0f / 0.47f) * v * std::max(fabsf(v) - 0.03f, 0.0f);
      // v = v * v * v * 8.0f;
    } else if (law_ == LAW_DETUNE) {
      v = DetuneValueFromNormalized(v);
    }
    ONE_POLE(lp_, v, lp_coefficient_);
    hysteresis_filter_.Process(lp_);
  }
  
  inline float value() const { return hysteresis_filter_.value(); }
  
 private:
  float lp_;
  float lp_coefficient_;
  stmlib::HysteresisFilter hysteresis_filter_;
  Law law_;
  
  DISALLOW_COPY_AND_ASSIGN(PotChannel);
};

class CvReader {
 public:
  CvReader() : initialized_(false) { }
  ~CvReader() { }
  
  bool Init(const Settings* settings);
  void Read();
  bool initialized() const { return initialized_; }
  
  inline const uint16_t* cv_values() const { return cv_.values(); }
  
  inline float cv(CvAdcChannel channel) const {
    return cv_channel_[channel].value();
  }

  inline float unscaled_cv(CvAdcChannel channel) const {
    return cv_channel_[channel].unscaled_value();
  }

  inline float hardware_calibrated_unscaled_cv(CvAdcChannel channel) const {
    return cv_channel_[channel].hardware_calibrated_unscaled_value();
  }

  inline float hardware_calibrate_cv(CvAdcChannel channel,
                                     float board_normalized) const {
    return cv_channel_[channel].hardware_calibrate(board_normalized);
  }

  inline float pot(PotsAdcChannel channel) const {
    return pot_channel_[channel].value();
  }

  inline float raw_pot(PotsAdcChannel channel) const {
    return pots_.float_value(channel);
  }

  inline uint16_t raw_pot_value(PotsAdcChannel channel) const {
    return pots_.value(channel);
  }

  inline float raw_cv(CvAdcChannel channel) const {
    return cv_.float_value(channel);
  }
  
 private:
  CvAdc cv_;
  PotsAdc pots_;
  bool initialized_;
  
  PotChannel pot_channel_[POTS_ADC_CHANNEL_LAST];
  
  CvChannel cv_channel_[CV_ADC_CHANNEL_LAST];
  
  DISALLOW_COPY_AND_ASSIGN(CvReader);
};

}  // namespace beads

#endif  // BEADS_CV_READER_H_
