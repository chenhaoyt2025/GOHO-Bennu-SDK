// Copyright 2012 Emilie Gillet.
//
// Adapted for the GOHO library from the original stmlib random generator.
// See goho_lib/include/goho_lib/dsp/random.h for the retained MIT license.

#include "goho_lib/dsp/random.h"

namespace goho {
namespace dsp {

std::uint32_t Random::rng_state_ = 0x21U;

std::uint32_t Random::state() noexcept {
  return rng_state_;
}

void Random::Seed(std::uint32_t seed) noexcept {
  rng_state_ = seed;
}

std::uint32_t Random::GetWord() noexcept {
  rng_state_ = rng_state_ * 1664525U + 1013904223U;
  return rng_state_;
}

std::int16_t Random::GetSample() noexcept {
  return static_cast<std::int16_t>(GetWord() >> 16U);
}

float Random::GetFloat() noexcept {
  return static_cast<float>(GetWord()) / 4294967296.0f;
}

}  // namespace dsp
}  // namespace goho
