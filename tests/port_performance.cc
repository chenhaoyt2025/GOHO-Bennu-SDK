#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#include "goho_core/control/engine_console.h"
#include "goho_core/control/midi_note_control.h"
#include "goho_dsp/filter/dj_filter.h"

using goho::control::EngineAction;
using goho::control::EngineSelection;
using goho::control::MidiNoteControl;
using goho::control::ParseEngineCommand;

static void Engine() {
  const char* const names[] = {"One", "Two", "Three"};
  EngineSelection state(names, 3, 2);
  state.Step(true);
  assert(state.index() == 0);
  state.Step(false);
  assert(state.index() == 2);
  assert(std::strcmp(state.Name(state.index()), "Three") == 0);
  state.StepWithin(0, 2, true);
  assert(state.index() == 0);
  state.StepWithin(0, 2, false);
  assert(state.index() == 1);
  assert(!state.StepWithin(1, 1, true));
  assert(!state.Select(3));
  assert(state.Select(2));
  assert(state.Name(3) == nullptr);
  assert(ParseEngineCommand("9", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("0", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("+", false, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("-", false, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("M00", false, 3).index == 0);
  assert(ParseEngineCommand("e02", true, 3).index == 2);
  assert(ParseEngineCommand("m1\t  ", false, 3).index == 1);
  assert(ParseEngineCommand("E2", false, 3).action == EngineAction::kSelect);
  assert(ParseEngineCommand("M2", false, 3).action == EngineAction::kSelect);
  assert(ParseEngineCommand("+", true, 3).action == EngineAction::kNext);
  assert(ParseEngineCommand("-", true, 3).action == EngineAction::kPrevious);
  assert(ParseEngineCommand("+1", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("E+", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("echo", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("REV", true, 3).action == EngineAction::kNotHandled);
  assert(ParseEngineCommand("E0 x", true, 3).action == EngineAction::kInvalid);
  assert(ParseEngineCommand("M3", true, 3).action == EngineAction::kInvalid);
  assert(ParseEngineCommand("E999999999999", true, 3).action == EngineAction::kInvalid);
  assert(ParseEngineCommand("E0", true, 0).action == EngineAction::kNotHandled);
}

static void Midi() {
  MidiNoteControl midi;
  auto send = [&midi](uint8_t cin, uint8_t status, uint8_t a, uint8_t b) {
    const uint8_t data[] = {cin, status, a, b};
    midi.Receive(data, sizeof(data));
  };
  using S = goho::control::MidiNoteState;
  assert(!midi.Poll(0.4f, -4.0f, false).owns_pitch);
  send(9, 0x91, 60, 100);  // Other channel.
  send(8, 0x90, 60, 100);  // Invalid CIN/type pairing.
  send(9, 0x90, 0xff, 100);  // Invalid data byte.
  assert(!midi.Poll(0.4f, 100.0f, false).gate);
  send(9, 0x90, 60, 100);
  S s = midi.Poll(0.4f, -80.0f, false);
  assert(s.note == 60 && s.velocity == 100 && s.owns_pitch && s.gate && s.trigger);
  assert(s.RelativeTo(60.0f) == 0.0f);
  s = midi.Poll(0.4009f, 32.0f, false);
  assert(s.owns_pitch && !s.trigger && s.gate);  // Ignore noise and unpatched CV.
  send(14, 0xe0, 127, 127);
  s = midi.Poll(0.4005f, 100.0f, false);
  assert(s.RelativeTo(48.0f) == 14.0f && !s.trigger);
  send(9, 0x90, 67, 90);
  s = midi.Poll(0.4f, 0.0f, true);
  assert(s.note == 67 && s.trigger && s.gate);
  send(8, 0x80, 67, 0);
  s = midi.Poll(0.4f, 0.1f, true);
  assert(s.note == 67 && s.gate && !s.trigger && s.owns_pitch);
  s = midi.Poll(0.4f, 0.22f, true);
  assert(!s.owns_pitch && s.gate);  // Patched CV takes pitch back only.
  send(9, 0x90, 60, 0);  // Velocity zero is Note Off, not a trigger.
  s = midi.Poll(0.4f, 0.22f, true);
  assert(!s.gate && !s.owns_pitch && !s.trigger && s.note == 67);
  send(9, 0x90, 70, 120);
  s = midi.Poll(0.6f, 7.0f, true);
  assert(s.owns_pitch && s.trigger && s.gate);
  assert(midi.Poll(0.6f, 7.04f, true).owns_pitch);
  assert(!midi.Poll(0.61f, 7.04f, true).owns_pitch);
  send(9, 0x90, 70, 120);
  assert(midi.Poll(0.61f, 7.04f, true).trigger);
  send(8, 0x80, 70, 0);
  s = midi.Poll(0.61f, 7.04f, true);
  assert(!s.gate && s.owns_pitch && s.note == 70);  // No double count.
  send(9, 0x90, 72, 120);
  assert(midi.Poll(0.61f, 7.04f, true).gate);
  send(11, 0xb0, 123, 0);
  s = midi.Poll(0.61f, 7.04f, true);
  assert(!s.gate && s.owns_pitch && s.note == 72);
  send(9, 0x90, 74, 120);
  assert(midi.Poll(0.61f, 7.04f, true).gate);
  s = midi.Poll(0.61f, 7.04f, true, false);
  assert(!s.gate && !s.owns_pitch);
  s = midi.Poll(0.61f, 7.04f, true, true);
  assert(!s.gate && !s.trigger);
  send(9, 0x90, 76, 120);
  s = midi.Poll(0.61f, 7.04f, true);
  assert(s.note == 76 && s.gate && s.owns_pitch && s.bend_semitones == 0.0f);
  send(8, 0x80, 76, 0);
  assert(!midi.Poll(0.61f, 7.04f, true).gate);  // No stale keys on reconnect.
  send(9, 0x90, 77, 120);
  send(8, 0x80, 77, 0);
  s = midi.Poll(0.61f, 7.04f, true);
  assert(s.owns_pitch && !s.gate && s.trigger);  // Short notes can strum.
}

struct Frame { float l, r; };
static float FilterPower(float sr, float pos, float freq) {
  goho::dsp::DjFilter f;
  f.Reset(sr);
  f.SetPosition(pos);
  Frame block[48];
  float energy = 0;
  unsigned n = 0;
  for (unsigned block_number = 0; block_number < 240; ++block_number) {
    for (Frame& sample : block)
      sample = {std::sin(6.2831853f * freq * static_cast<float>(n++) / sr), 0};
    f.Process(block, 48);
    for (const Frame& sample : block) {
      assert(std::isfinite(sample.l) && sample.r == 0.0f);
      if (block_number >= 50) energy += sample.l * sample.l;
    }
  }
  f.SetPosition(0.50f);
  f.Process(block, 48);
  Frame bypass[] = {{0.1f, 0.5f}, {-0.9f, 0.01f}, {0.8f, 0}};
  Frame expected[3];
  std::memcpy(expected, bypass, sizeof(bypass));
  f.Process(bypass, 3);
  assert(std::memcmp(expected, bypass, sizeof(bypass)) == 0);
  return energy;
}

static void Filter() {
  for (float rate : {24000.0f, 32000.0f, 48000.0f}) {
    const float high = 0.4f * rate;
    assert(FilterPower(rate, 0.0f, 20.0f) > 1000.0f);
    assert(FilterPower(rate, 0.0f, high) < 1.0f);
    assert(FilterPower(rate, 1.0f, high) > 50.0f);
    assert(FilterPower(rate, 1.0f, 100.0f) < 1.0f);
    assert(FilterPower(rate, 0.50f, high) > 1000.0f);
  }
}

int main() {
  Engine();
  Midi();
  Filter();
}
