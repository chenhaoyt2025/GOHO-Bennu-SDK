// Copyright 2018 Fred's Lab and Mutable Instruments.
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
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
#ifndef BEADS_DRIVERS_CV_ADC_H_
#define BEADS_DRIVERS_CV_ADC_H_

#include "goho_core/board/goho_h743/cv_adc.h"

namespace beads {

enum CvAdcChannel {
  CV_ADC_CHANNEL_ASSIGN,
  CV_ADC_CHANNEL_DENSITY,
  CV_ADC_CHANNEL_PITCH,
  CV_ADC_CHANNEL_TIME,
  CV_ADC_CHANNEL_SIZE,
  CV_ADC_CHANNEL_SHAPE,
  CV_ADC_CHANNEL_LAST
};

using CvAdc = goho::board::h743::CvAdc;

}  // namespace beads

#endif  // BEADS_DRIVERS_CV_ADC_H_
