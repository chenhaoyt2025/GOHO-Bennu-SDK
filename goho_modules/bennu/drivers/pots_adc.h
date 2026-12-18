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
#ifndef BEADS_DRIVERS_POTS_ADC_H_
#define BEADS_DRIVERS_POTS_ADC_H_

#include "goho_core/board/goho_h743/pots_adc.h"

namespace beads {

enum PotsAdcChannel {
  POTS_ADC_CHANNEL_FEEDBACK,
  POTS_ADC_CHANNEL_DRY_WET,
  POTS_ADC_CHANNEL_REVERB,
  POTS_ADC_CHANNEL_TIME_AMOUNT,
  POTS_ADC_CHANNEL_SIZE_AMOUNT,
  POTS_ADC_CHANNEL_SHAPE_AMOUNT,
  POTS_ADC_CHANNEL_PITCH_AMOUNT,
  POTS_ADC_CHANNEL_FIRST_DIRECT_CHANNEL,
  POTS_ADC_CHANNEL_TIME = POTS_ADC_CHANNEL_FIRST_DIRECT_CHANNEL,
  POTS_ADC_CHANNEL_DENSITY,
  POTS_ADC_CHANNEL_PITCH,
  POTS_ADC_CHANNEL_SIZE,
  POTS_ADC_CHANNEL_SHAPE,
  POTS_ADC_CHANNEL_LAST
};

// Keep the original BEADS channel names while routing acquisition through the
// shared GOHO H743 Board implementation.
using PotsAdc = goho::board::h743::PotsAdc;

}  // namespace beads

#endif  // BEADS_DRIVERS_POTS_ADC_H_
