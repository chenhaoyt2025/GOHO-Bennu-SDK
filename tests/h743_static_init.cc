#include "goho_core/control/engine_console.h"
#include "goho_core/control/engine_indicator.h"
#include "goho_core/control/midi_note_control.h"
#include "goho_dsp/filter/dj_filter.h"

namespace {
const char* const kNames[] = {"Kick + Snare", "LFO + Envelope", "Tap LFO"};
goho::control::EngineSelection engines(kNames, 3U, 1U);
// Channel 7 (zero-based 6): a nonzero sentinel catches the regression.
goho::control::MidiNoteControl midi(6U);
goho::control::EngineIndicator indicator;
goho::dsp::DjFilter filter;
volatile const char* selected;
}
extern "C" void SystemInit() {}
int main() {
  // Keep the four separate storage objects and the linked name table.
  asm volatile("" : : "r"(&engines), "r"(&midi), "r"(&indicator), "r"(&filter)
               : "memory");
  selected = engines.Name(engines.index());
  for (;;) {}
}
