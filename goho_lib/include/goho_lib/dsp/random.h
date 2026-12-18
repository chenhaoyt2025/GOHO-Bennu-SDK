// Copyright 2012 Emilie Gillet.
//
// Adapted for the GOHO library from the original stmlib random generator.
// The original MIT license text is retained below.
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

#ifndef GOHO_LIB_DSP_RANDOM_H_
#define GOHO_LIB_DSP_RANDOM_H_

#include <cstdint>

namespace goho {
namespace dsp {

/**
 * Fast deterministic 32-bit pseudo-random generator used by BEADS.
 *
 * This implementation intentionally preserves the original stmlib linear
 * congruential sequence so that the port does not change randomized DSP
 * behavior. The state is process-global, matching the original API and its
 * reset semantics. Calls are not thread-safe and must remain outside any
 * concurrent host access to the audio state.
 */
class Random {
 public:
  /** Returns the current generator state without advancing it. */
  static std::uint32_t state() noexcept;

  /** Sets the generator state exactly, including a zero seed. */
  static void Seed(std::uint32_t seed) noexcept;

  /** Advances the generator and returns the full 32-bit word. */
  static std::uint32_t GetWord() noexcept;

  /** Advances the generator and returns the high 16 bits as a signed sample. */
  static std::int16_t GetSample() noexcept;

  /** Advances the generator and returns a float in [0, 1). */
  static float GetFloat() noexcept;

 private:
  static std::uint32_t rng_state_;
};

}  // namespace dsp
}  // namespace goho

#endif  // GOHO_LIB_DSP_RANDOM_H_
