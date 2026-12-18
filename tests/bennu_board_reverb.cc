#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "goho_dsp/effects/bennu_board_reverb.h"

namespace fx = goho::dsp::effects;
using beads::FloatFrame;
using fx::BennuReverbDigitalPath;

namespace {
constexpr std::size_t kFrames = 12;
using StateMemory = std::array<uint16_t, fx::kReverbBufferSamples>;
using Block = std::array<FloatFrame, kFrames>;

// Reference: digital branch of Bennu Processor::Process / Synth::Render.
// This deliberately configures the shipped Reverb directly rather than
// sharing the port helper's math, to catch an implementation drift.
void StockDigital(fx::Reverb& stock, bool synth, float amount, Block& frames) {
  const auto control = fx::MapReverbControl(amount);
  const float level = control.original_amount;
  const float time = level * level * level;
  stock.set_mix(level * level * (synth ? 0.8f : 0.9f));
  stock.set_time(fx::ExtendedReverbFeedback(0.3f + 0.6f * time,
                                           control.extension));
  stock.set_lp(fx::ExtendedReverbLowPass(
      0.6f, fx::ReverbFilterProfile::kDigital, control.extension));
  stock.set_diffusion(fx::ExtendedReverbDiffusion(control.extension));
  stock.set_density(fx::ExtendedReverbDensity(control.extension));
  stock.Process(frames.data(), frames.size());
}

void ExpectExactReference(BennuReverbDigitalPath path) {
  StateMemory board_memory{}, reference_memory{};
  fx::Reverb board, reference;
  board.Init(board_memory.data(), 48000.0f);
  reference.Init(reference_memory.data(), 48000.0f);
  const float settings[] = {0.0f, 0.4f, 0.8f, 1.0f, 0.0f};
  for (float amount : settings) {
    double tail_energy = 0.0;
    for (unsigned block = 0; block < 1800U; ++block) {
      // Simulates a stereo post-mix buffer without selecting LINE/USB/SYNTH
      // inside the reverb. Any one source's final float block has this format.
      Block native_plus_dry{};
      if (block == 3U) native_plus_dry[0] = {0.625f, -0.125f};
      Block expected = native_plus_dry;
      StockDigital(reference, path == BennuReverbDigitalPath::kSynth,
                   amount, expected);
      fx::ProcessBennuBoardReverb(board, path, amount, native_plus_dry.data(),
                                 native_plus_dry.size());
      for (std::size_t i = 0; i < kFrames; ++i) {
        assert(std::isfinite(native_plus_dry[i].l));
        assert(std::isfinite(native_plus_dry[i].r));
        assert(native_plus_dry[i].l == expected[i].l);
        assert(native_plus_dry[i].r == expected[i].r);
        if (block > 3U) {
          tail_energy += std::fabs(native_plus_dry[i].l);
          tail_energy += std::fabs(native_plus_dry[i].r);
        }
      }
    }
    if (amount >= 0.4f) assert(tail_energy > 0.1);
  }
  assert(board_memory == reference_memory);  // One pass, including state.
}

void ExpectZeroHasNoNewSend() {
  StateMemory board_memory{};
  fx::Reverb board;
  board.Init(board_memory.data(), 48000.0f);
  Block block{};
  fx::ProcessBennuBoardReverb(board, BennuReverbDigitalPath::kEffect, 0.0f,
                             block.data(), block.size());  // Existing ramp.
  fx::ProcessBennuBoardReverb(board, BennuReverbDigitalPath::kEffect, 1.0f,
                             nullptr, 12U);  // No valid audio block.
  block[0] = {0.3125f, -0.75f};
  fx::ProcessBennuBoardReverb(board, BennuReverbDigitalPath::kEffect, 0.0f,
                             block.data(), block.size());
  // The stock block interpolator accumulates one-ULP rounding at unity.
  assert(std::fabs(block[0].l - 0.3125f) < 2.0e-6f);
  assert(std::fabs(block[0].r + 0.75f) < 2.0e-6f);
  for (std::size_t i = 1; i < kFrames; ++i)
    assert(block[i].l == 0.0f && block[i].r == 0.0f);
  assert(std::all_of(board_memory.begin(), board_memory.end(),
                     [](uint16_t sample) { return sample == 0; }));
}
// Stock REV 0 stops new sends but does not mute an existing return.
// Count samples still audible as signed 32-bit PCM with silent new input.
void ExpectExistingTailSurvivesZero() {
  StateMemory board_memory{};
  fx::Reverb board;
  board.Init(board_memory.data(), 48000.0f);
  Block block{};
  constexpr auto path = BennuReverbDigitalPath::kEffect;
  for (unsigned i = 0; i < 640U; ++i) {
    block = {};
    if (i == 3U) block[0] = {0.625f, -0.125f};
    fx::ProcessBennuBoardReverb(board, path, 1.0f, block.data(), block.size());
  }
  float peak = 0.0f;
  unsigned q31_nonzero = 0;
  // Skip the first transition block in the statistic. A surviving return
  // then cannot be explained by the control's first-block interpolation.
  for (unsigned i = 0; i < 1200U; ++i) {
    block = {};
    fx::ProcessBennuBoardReverb(board, path, 0.0f, block.data(), block.size());
    if (!i) continue;
    for (const auto& frame : block) {
      for (float sample : {frame.l, frame.r}) {
        assert(std::isfinite(sample) && std::fabs(sample) < 1.0f);
        peak = std::max(peak, std::fabs(sample));
        q31_nonzero += static_cast<int32_t>(sample * 2147483648.0f) != 0;
      }
    }
  }
  assert(peak > 0.001f && q31_nonzero > 100U);
  std::printf("Bennu REV 0 with active tail: peak=%g, nonzero PCM values=%u\n",
              static_cast<double>(peak), q31_nonzero);
}
}  // namespace

int main() {
  ExpectExactReference(BennuReverbDigitalPath::kEffect);
  ExpectExactReference(BennuReverbDigitalPath::kSynth);
  ExpectZeroHasNoNewSend();
  ExpectExistingTailSurvivesZero();
}
