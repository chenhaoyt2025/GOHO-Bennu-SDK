// Copyright 2017-2021 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
// Author: Frédéric Meslin (fred@fredslab.net)
// Author: Oliver Rockstedt (info@sourcebox.de)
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

#include <algorithm>
#include <atomic>

#include "stm32h7xx_hal.h"

#include "bennu/background_buffer_backup.h"
#include "bennu/calibrator.h"
#include "bennu/command_console.h"
#include "bennu/cv_reader.h"
#include "bennu/drivers/codec.h"
#include "bennu/drivers/debug_pin.h"
#include "bennu/drivers/freeze_input.h"
#include "bennu/drivers/seed_input.h"
#include "bennu/drivers/system.h"
#include "goho_core/usb/usb_cdc.h"
#include "goho_core/usb/usb_audio.h"
#include "goho_core/usb/usb_midi.h"
#include "bennu/drivers/watchdog.h"
#include "bennu/drivers/ws2812.h"
#include "bennu/midi_pitch_control.h"
#if defined(GOHO_SDK_ABSOLUTE_MIDI)
#include "goho_core/control/midi_note_control.h"
#endif
#include "bennu/dsp/processor.h"
#include "bennu/dsp/synth.h"
#include "bennu/factory_test.h"
#include "bennu/hardware_event_monitor.h"
#include "bennu/gain_control.h"
#include "bennu/normalization_detector.h"
#include "bennu/operating_state_led.h"
#include "bennu/settings.h"
#include "bennu/ui.h"
#include "goho_core/bootloader/usb_boot_request.h"
#include "goho_core/bootloader/bootloader_identity.h"
#include "goho_core/board/goho_h743/user_buttons.h"
#include "goho_core/board/goho_h743/pot_hardware_map.h"
#include "goho_core/board/goho_h743/pins.h"
#include "goho_core/usb/midi_system_reset.h"
#include "goho_core/usb/midi_version_protocol.h"
#include "goho_core/usb/product_identity.h"
#include "goho_core/usb/usb_composite_device.h"
#ifdef GOHO_TINYUSB
#include "bennu/audio_clock_lifecycle.h"
#include "bennu/usb_input_led_notice.h"
#endif

using namespace std;
using namespace beads;
using namespace stmlib;

const int kBlockRate = 4000;

const bool skip_factory_test = false;

#if defined(GOHO_BENNU_EX_BUILD)
// Bennu EX preserves the earlier test behavior with Freeze/Seed panel buttons
// disabled. Product builds keep these buttons active on PA11/PA12.
const bool kDisableFrontPanelFreezeSeed = true;
#else
const bool kDisableFrontPanelFreezeSeed = false;
#endif
const bool kStartUsbMonitorAtBoot = true;

uint8_t delay_buffer_1[512 * 1024] __attribute__ ((section (".ramd1")));
uint8_t delay_buffer_2[256 * 1024] __attribute__ ((section (".ramd2")));
uint16_t reverb_buffer[32768] __attribute__ ((section (".ramd3")));

BackgroundBufferBackup background_buffer_backup;
Calibrator calibrator;
CvReader cv_reader;
Codec codec;
FactoryTest factory_test;
FreezeInput freeze_input;
goho::usb::Cdc usb_cdc;
HardwareEventMonitor hardware_event_monitor;
CommandConsole command_console;
GainControl gain_control;
NormalizationDetector normalization_detector;
Processor processor;
SeedInput seed_input;
Settings settings;
Synth synth;
Ws2812 ws2812;
MidiPitchControl midi_pitch_control;
#if defined(GOHO_SDK_ABSOLUTE_MIDI)
static_assert(GOHO_SDK_MIDI_CHANNEL >= 1 && GOHO_SDK_MIDI_CHANNEL <= 16,
              "GOHO_SDK_MIDI_CHANNEL must be in 1..16");
goho::control::MidiNoteControl midi_notes(GOHO_SDK_MIDI_CHANNEL - 1);
GateFlags previous_combined_seed = GATE_FLAG_LOW;
#endif
goho::usb::version_protocol::Responder midi_version_responder;
goho::bootloader::BootloaderMetadata bootloader_metadata = {};
bool bootloader_metadata_valid = false;
const goho::usb::version_protocol::ApplicationIdentity app_device_identity = {
    GOHO_PRODUCT_ID, goho::identity::kFirmwareVersion,
    GOHO_USB_PRODUCT_STRING};
bool ws2812_ready = false;
uint8_t last_operating_state_led = 0xffU;
Ui ui;

goho::board::h743::UserButtons user_buttons;
std::atomic<bool> midi_virtual_disk_pending{false};

volatile bool ready = false;
volatile bool codec_initialized = false;

void EnterVirtualDiskFromApplication() {
  goho::usb_boot_request::RequestVirtualDisk();
  goho::usb::DeInitCompositeDevice();
  HAL_Delay(20U);
  goho::usb_boot_request::ResetToBootloader();
}

void EnterSystemDfuFromApplication() {
  goho::usb_boot_request::RequestSystemDfu();
  goho::usb::DeInitCompositeDevice();
  HAL_Delay(20U);
  goho::usb_boot_request::ResetToBootloader();
}

bool TransmitMidiVersion(void*, const uint8_t* event,
                         uint32_t length) noexcept {
  return goho::usb::MidiTransmit(event, length);
}

static void HandleMidiReceive(void*, uint8_t* data, std::uint32_t length) {
  if (data == NULL) {
    return;
  }
  if (goho::usb::ContainsMidiSystemReset(data, length)) {
    midi_virtual_disk_pending.store(true, std::memory_order_release);
  }
  length = midi_version_responder.FilterReservedPackets(data, length);
#if defined(GOHO_SDK_ABSOLUTE_MIDI)
  midi_notes.Receive(data, length);
#endif
  // USB MIDI 1.0 carries each message in a four-byte event packet. Pitch Bend
  // is decoded here and applied as a small atomic semitone offset in audio.
  for (uint32_t offset = 0U; offset + 3U < length; offset += 4U) {
    const uint8_t cin = data[offset] & 0x0FU;
    const uint8_t status = data[offset + 1U];
    if (cin == 0x0FU && status == 0xFFU) {
      // Defer the reset request to the foreground loop; MIDI receive runs in
      // the USB interrupt path and must not reset the device from that ISR.
      midi_virtual_disk_pending = true;
      continue;
    }
    if (cin == 0x0EU && (status & 0xF0U) == 0xE0U &&
        data[offset + 2U] <= 127U && data[offset + 3U] <= 127U) {
      const uint16_t bend = static_cast<uint16_t>(data[offset + 2U]) |
          (static_cast<uint16_t>(data[offset + 3U]) << 7U);
      midi_pitch_control.OnPitchBend(bend);
    }
  }
}

// #define PROFILE_INTERRUPT

extern "C" {
  
void SysTick_Handler() {
  // Takes about 2µs to complete
  HAL_IncTick();
  Watchdog::Reload();
  if (!ready) {
    return;
  }
  ui.Poll();
  if (!skip_factory_test) {
    factory_test.Poll();
  }
}

}


// This counter is used to temporarily blank the codec output and disable
// the AGC while the normalization detection system is still catching up with
// a codec restart.
int codec_transition_frames;
#ifdef GOHO_TINYUSB
std::atomic<bool> synth_mode{false};
goho::bennu::PendingSynthModeSwitch pending_synth_mode_switch;
#else
bool synth_mode;
#endif
int synth_mode_start_time;

bool CurrentSynthMode() {
#ifdef GOHO_TINYUSB
  return synth_mode.load(std::memory_order_acquire);
#else
  return synth_mode;
#endif
}

void SetCurrentSynthMode(bool enabled) {
#ifdef GOHO_TINYUSB
  synth_mode.store(enabled, std::memory_order_release);
#else
  synth_mode = enabled;
#endif
}

bool UsbAutoInputAvailable() {
  return goho::usb::PlaybackEnabled() && goho::usb::PlaybackInputSignal();
}

GateFlags previous_seed;
stmlib::DelayLine<Codec::Event, 256> event_delay;

void Process(
    const Codec::Event* events,
    const Codec::Frame* in,
    Codec::Frame* out,
    size_t size) {
#ifdef GOHO_TINYUSB
  bool requested_synth_mode = false;
  if (pending_synth_mode_switch.Take(&requested_synth_mode) &&
      requested_synth_mode != CurrentSynthMode()) {
    const int sample_rate = requested_synth_mode
        ? 48000
        : static_cast<int>(processor.sample_rate());
    gain_control.Init(
        static_cast<float>(sample_rate),
        processor.media() == Processor::MEDIA_DIRTY_TAPE
            ? GainControl::SOFT_CLIPPING_MODE_ON
            : (processor.media() == Processor::MEDIA_CLEAN_TAPE
                  ? GainControl::SOFT_CLIPPING_MODE_DYNAMIC
                  : GainControl::SOFT_CLIPPING_MODE_OFF),
        true);
    // The probe and SAI/DMA stay live. Do not reset their state; the existing
    // transition mute drains delayed events before DSP processing resumes.
    codec_transition_frames = kBlockRate / 4;
    synth_mode_start_time = 0;
    SetCurrentSynthMode(requested_synth_mode);
  }
#endif
  // In CDC + USB Audio mode, the ST Audio Class stream is routed directly
  // to the codec DAC at the fixed 48 kHz rate.
  const bool usb_audio_active = goho::usb::PlaybackEnabled();
  const CommandConsole::SourceMode source_mode = command_console.source_mode();
  const bool force_usb = source_mode == CommandConsole::SOURCE_USB;
#ifdef PROFILE_INTERRUPT
  ScopedDebugPinToggler toggler;
#endif  // PROFILE_INTERRUPT
  FloatFrame float_in[kMaxCodecBlockSize];
  FloatFrame float_out[kMaxCodecBlockSize];
  FloatFrame hardware_out[kMaxCodecBlockSize];
  Codec::Frame usb_input[kMaxCodecBlockSize];
  bool freeze[kMaxCodecBlockSize];
  GateFlags seed[kMaxCodecBlockSize];

  cv_reader.Read();

  // Normalization detection follows the physical codec input. The source
  // priority is fixed: physical line input, then USB audio, then wavetable.
  normalization_detector.Process(
      events[size - 1],
      in[size - 1],
      cv_reader.cv_values());
  const bool physical_input_available = !normalization_detector.no_input();

  if (usb_audio_active) {
    for (size_t i = 0; i < size; ++i) {
      // Pop() writes a zero frame when the USB ring is briefly empty. Keep
      // consuming the block so a short transport gap cannot switch the whole
      // effect input back to the physical/silent source.
      goho::usb::ReadPlaybackFrame(&usb_input[i]);
    }
  } else if (force_usb) {
    // A forced USB source stays silent until the USB audio stream is active;
    // it must never fall back to the physical codec input.
    for (size_t i = 0; i < size; ++i) {
      usb_input[i].l = 0;
      usb_input[i].r = 0;
    }
  }

  // Automatic mode keeps the original priority: LINE > USB > SYNTH. Forced
  // modes bypass that priority and keep the selected source active. A forced
  // USB mode stays on zero-filled USB frames until the host starts sending;
  // it never falls back to the codec input.
  const auto selected = CommandConsole::ResolveSource(
      source_mode, physical_input_available,
      UsbAutoInputAvailable(), CurrentSynthMode());
  const bool line_source_selected = selected == CommandConsole::SOURCE_LINE;
  const bool usb_source_selected = selected == CommandConsole::SOURCE_USB;
  const bool synth_source_selected = selected == CommandConsole::SOURCE_SYNTH;
  const Codec::Frame* audio_input =
      line_source_selected ? in : (usb_source_selected ? usb_input : in);
  
  // CV Reading has already happened above.
  for (int i = 0; i < Ui::MIX_PARAMETER_LAST; ++i) {
    ui.ProcessPot(
        Ui::MixParameter(i),
        cv_reader.pot(PotsAdcChannel(POTS_ADC_CHANNEL_FEEDBACK + i)));
  }
  
  // Conversion of events into the right format.
  bool freeze_block = false;
  for (size_t i = 0; i < size; ++i) {
    freeze[i] =
        (!kDisableFrontPanelFreezeSeed && ui.freeze_button_state()) ||
        (events[i] & Codec::EVENT_FREEZE);
    freeze_block |= freeze[i];
  }
  ui.set_freeze_led_state(freeze_block);
  
  bool seed_block = false;
  GateFlags* seed_input = NULL;
  if (!normalization_detector.normalized(NORMALIZATION_DETECTOR_CHANNEL_SEED)) {
    for (size_t i = 0; i < size; ++i) {
      event_delay.Write(events[i]);
      // Delay the seed input by 2.5ms.
      Codec::Event delayed_event = event_delay.Read(size * 10);
      bool has_seed = delayed_event & Codec::EVENT_SEED;
      previous_seed = seed[i] = ExtractGateFlags(previous_seed, has_seed);
      seed_block |= has_seed;
    }
    seed_input = seed;
  } else {
    previous_seed = GATE_FLAG_LOW;
  }
  ui.set_seed_led_state(seed_block && !codec_transition_frames);
  ui.set_overwrite_reserve(
      synth_source_selected ? 1.0f : processor.overwrite_reserve());
  
  // Conversion of the selected source into floats. USB is treated as a
  // valid source even when no physical input cable is patched.
  gain_control.Process(
      !codec_transition_frames,
      settings.state().gain,
      usb_source_selected ? false : normalization_detector.normalized(
          NORMALIZATION_DETECTOR_CHANNEL_AUDIO_LEFT),
      usb_source_selected ? false : normalization_detector.normalized(
          NORMALIZATION_DETECTOR_CHANNEL_AUDIO_RIGHT),
      audio_input,
      float_in,
      size);
  if (codec_transition_frames) {
    --codec_transition_frames;
#ifdef GOHO_TINYUSB
    goho::bennu::SubmitTransitionSilence(out, size,
                                        goho::usb::WriteCaptureBlock);
#else
    Codec::Frame silence;
    silence.l = 0;
    silence.r = 0;
    fill(&out[0], &out[size], silence);
#endif
    return;
  }
  
  Parameters p;
  p.time.base = cv_reader.pot(POTS_ADC_CHANNEL_TIME);
  p.time.attenuverter = cv_reader.pot(POTS_ADC_CHANNEL_TIME_AMOUNT);
  p.time.has_cv = !normalization_detector.normalized(
      NORMALIZATION_DETECTOR_CHANNEL_TIME_CV);
  p.time.cv = cv_reader.cv(CV_ADC_CHANNEL_TIME);
  
  p.size.base = cv_reader.pot(POTS_ADC_CHANNEL_SIZE);
  p.size.attenuverter = cv_reader.pot(POTS_ADC_CHANNEL_SIZE_AMOUNT);
  p.size.has_cv = !normalization_detector.normalized(
      NORMALIZATION_DETECTOR_CHANNEL_SIZE_CV);
  p.size.cv = cv_reader.cv(CV_ADC_CHANNEL_SIZE);

  p.shape.base = cv_reader.pot(POTS_ADC_CHANNEL_SHAPE);
  p.shape.attenuverter = cv_reader.pot(POTS_ADC_CHANNEL_SHAPE_AMOUNT);
  p.shape.has_cv = !normalization_detector.normalized(
      NORMALIZATION_DETECTOR_CHANNEL_SHAPE_CV);
  p.shape.cv = cv_reader.cv(CV_ADC_CHANNEL_SHAPE);
  
  p.pitch.base = midi_pitch_control.Apply(
      cv_reader.pot(POTS_ADC_CHANNEL_PITCH));
  p.pitch.attenuverter = cv_reader.pot(POTS_ADC_CHANNEL_PITCH_AMOUNT);
  p.pitch.has_cv = !normalization_detector.normalized(
      NORMALIZATION_DETECTOR_CHANNEL_PITCH_CV);
  p.pitch.cv = cv_reader.cv(CV_ADC_CHANNEL_PITCH);
#if defined(GOHO_SDK_ABSOLUTE_MIDI)
  const auto midi = midi_notes.Poll(cv_reader.raw_pot(POTS_ADC_CHANNEL_PITCH),
      p.pitch.cv, p.pitch.has_cv, goho::usb::MidiConfigured());
  if (synth_source_selected) {
    if (midi.owns_pitch) {
      // The standard synth's calibrated root (130.81 Hz) is MIDI C3.
      // Other ports can use MIDI note units or their own reference directly.
      p.pitch.base = midi.RelativeTo(48.0f);
      p.pitch.cv = 0.0f;
      p.pitch.has_cv = false;
    } else {
      p.pitch.base = cv_reader.pot(POTS_ADC_CHANNEL_PITCH);
    }
    // Build one event stream instead of letting two scanned sources fight.
    // MIDI Note On can strum again on an already-high Gate.
    if (seed_input || midi.gate || midi.trigger ||
        (previous_combined_seed & GATE_FLAG_HIGH)) {
      for (std::size_t i = 0; i < size; ++i) {
        const GateFlags physical = seed_input ? seed_input[i] : GATE_FLAG_LOW;
        GateFlags combined = ExtractGateFlags(previous_combined_seed,
            (physical & GATE_FLAG_HIGH) || midi.gate);
        if ((physical & GATE_FLAG_RISING) || (midi.trigger && i == 0))
          combined |= GATE_FLAG_RISING;
        previous_combined_seed = seed[i] = combined;
      }
      seed_input = seed;
    }
  } else {
    previous_combined_seed = GATE_FLAG_LOW;
  }
#endif
  
#ifdef ENABLE_ADVANCED_FEATURES
  p.monophonic_mode = settings.state().monophonic_mode;
#else
  p.monophonic_mode = false;
#endif  // ENABLE_ADVANCED_FEATURES

  ModulatedParameter d;
  d.base = cv_reader.pot(POTS_ADC_CHANNEL_DENSITY);
  d.cv = cv_reader.cv(CV_ADC_CHANNEL_DENSITY);
  if (normalization_detector.normalized(
      NORMALIZATION_DETECTOR_CHANNEL_DENSITY_CV)) {
    // Avoid small but annoying modulation due to noise on the density
    // CV input.
    d.cv = 0.0f;
  }

  float mix_parameter[Ui::MIX_PARAMETER_LAST];
  for (int i = 0; i < Ui::MIX_PARAMETER_LAST; ++i) {
    float base = ui.mix_parameter(Ui::MixParameter(i)) * 1.005f;
    float amount = settings.state().assignable_cv_destination == 3
        ? float(settings.state().assignable_cv_amount[i]) / 256.0f
        : (settings.state().assignable_cv_destination == i ? 1.0f : 0.0f);
    mix_parameter[i] = base + \
        (cv_reader.cv(CV_ADC_CHANNEL_ASSIGN) - 0.002f) * amount;
    CONSTRAIN(mix_parameter[i], 0.0f, 1.0f);
  }

  Processor::MixParameters m;
  m.feedback = mix_parameter[Ui::MIX_PARAMETER_FEEDBACK];
  m.dry_wet = mix_parameter[Ui::MIX_PARAMETER_DRY_WET];
  m.reverb_amount = mix_parameter[Ui::MIX_PARAMETER_REVERB];
  // Serial REV is intentionally applied after knob/CV calculation so it has
  // the requested highest priority without changing the original controls.
  if (command_console.reverb_override()) {
    m.reverb_amount = static_cast<float>(command_console.reverb_percent()) / 100.0f;
  }
  m.output_gate = settings.state().gate_output_mode;
#if defined(GOHO_SDK_DJ_FILTER_POT)
  static_assert(GOHO_SDK_DJ_FILTER_POT >= 0 &&
                GOHO_SDK_DJ_FILTER_POT < POTS_ADC_CHANNEL_LAST,
                "Select an available port-specific PotsAdcChannel.");
  m.dj_position = cv_reader.raw_pot(
      static_cast<PotsAdcChannel>(GOHO_SDK_DJ_FILTER_POT));
#endif

  SeedButtonState seed_button_state =
      kDisableFrontPanelFreezeSeed
          ? SEED_BUTTON_STATE_LOCKED
          : (ui.seed_button_locked()
                ? SEED_BUTTON_STATE_LOCKED
                : (ui.seed_button_state()
                      ? SEED_BUTTON_STATE_ON
                      : SEED_BUTTON_STATE_OFF));
  
  if (ui.trim_flag()) {
    processor.Trim();
    ui.ClearTrimFlag();
  }
  if (synth_source_selected) {
    synth.Render(
        seed_button_state,
        seed_input,
        freeze,
        Synth::Resolution(settings.state().media),
        d, p, m,
        hardware_out, size);
    copy(&hardware_out[0], &hardware_out[size], &float_out[0]);
  } else {
    processor.Process(
        seed_button_state,
        seed_input,
        freeze,
        d, p, m,
        float_in,
        float_out, size);
  }
  
  // Conversion of output samples into integers.
  for (size_t i = 0; i < size; ++i) {
    float l = float_out[i].l;
    float r = float_out[i].r;
    CONSTRAIN(l, -1.0f, 0.999999f);
    CONSTRAIN(r, -1.0f, 0.999999f);
    if (fabsf(l) > 0.01f || fabsf(r) > 0.01f) {
      synth_mode_start_time = 0;
    }
    out[i].l = static_cast<int32_t>(l * 2147483648.0f);
    out[i].r = static_cast<int32_t>(r * 2147483648.0f);
  }
  // Capture the final MCU-side digital signal, immediately before Codec DAC.
  goho::usb::WriteCaptureBlock(out, size);
}

#ifdef GOHO_TINYUSB
struct CodecClockOps {
  void SetAudioClockRate(std::uint32_t rate_hz) {
    goho::usb::SetAudioClockRate(rate_hz);
  }
  void StopCodec() { codec.Stop(); }
  bool StartCodec(std::uint32_t rate_hz) {
    return codec.Start(static_cast<std::int32_t>(rate_hz),
                       rate_hz / kBlockRate, &Process);
  }
};
#endif

void StopCodecForReconfigure() {
#ifdef GOHO_TINYUSB
  CodecClockOps ops;
  goho::bennu::StopCodecWithInvalidClock(ops);
#else
  codec.Stop();
#endif
}

bool ConfigureAndStartCodec(bool new_synth_mode, bool reset_gain_control) {
  if (!codec_initialized) {
#ifdef GOHO_TINYUSB
    goho::usb::SetAudioClockRate(0U);
#endif
    return false;
  }
#ifdef GOHO_TINYUSB
  if (codec.running()) {
    StopCodecForReconfigure();
  }
#endif
  int sr = new_synth_mode ? 48000 : int(processor.sample_rate());
  const bool previous_synth_mode = CurrentSynthMode();
  SetCurrentSynthMode(new_synth_mode);
  synth_mode_start_time = 0;

  gain_control.Init(
      float(sr),
      processor.media() == Processor::MEDIA_DIRTY_TAPE
          ? GainControl::SOFT_CLIPPING_MODE_ON
          : (processor.media() == Processor::MEDIA_CLEAN_TAPE
                ? GainControl::SOFT_CLIPPING_MODE_DYNAMIC
                : GainControl::SOFT_CLIPPING_MODE_OFF),
      reset_gain_control);
  normalization_detector.Init(sr == 48000 ? 2 : (sr == 32000 ? 3 : 4));
  event_delay.Init();

  codec_transition_frames = kBlockRate / 4;
#ifdef GOHO_TINYUSB
  CodecClockOps ops;
  const bool started = goho::bennu::StartCodecWithClock(
      ops, static_cast<std::uint32_t>(sr));
#else
  const bool started = codec.Start(sr, sr / kBlockRate, &Process);
#endif
  if (!started) {
    codec_transition_frames = 0;
    SetCurrentSynthMode(previous_synth_mode);
  }
  return started;
}

#ifdef GOHO_TINYUSB
class AudioModeTransitionOps final {
 public:
  AudioModeTransitionOps(Processor::Media media, bool mono) noexcept
      : media_(media), mono_(mono) {}

  void QueueModeSwitch(bool target_synth_mode) {
    pending_synth_mode_switch.Request(target_synth_mode, CurrentSynthMode());
  }

  void CancelPendingModeSwitch() {
    pending_synth_mode_switch.Cancel();
  }

  void RestartCodec(bool target_synth_mode, bool reconfigure_processor,
                    bool reset_gain_control) {
    StopCodecForReconfigure();
    if (reconfigure_processor) processor.Configure(media_, mono_);
    (void)ConfigureAndStartCodec(target_synth_mode, reset_gain_control);
  }

 private:
  Processor::Media media_;
  bool mono_;
};

goho::bennu::AudioModeAction ApplyAudioModeChange(
    bool target_synth_mode,
    bool processor_reconfigure,
    Processor::Media media,
    bool mono,
    bool reset_gain_control) {
  const bool current_synth_mode = CurrentSynthMode();
  goho::bennu::AudioModeRequest request = {};
  request.mode_changed = target_synth_mode != current_synth_mode;
  request.codec_initialized = codec_initialized;
  request.codec_running = codec.running();
  request.dma_failed = codec.dma_failed();
  request.processor_reconfigure = processor_reconfigure;
  request.current_rate_hz = current_synth_mode
      ? 48000U
      : static_cast<std::uint32_t>(processor.sample_rate());
  request.target_rate_hz = processor_reconfigure
      ? 0U
      : (target_synth_mode
             ? 48000U
             : static_cast<std::uint32_t>(processor.sample_rate()));

  AudioModeTransitionOps ops(media, mono);
  return goho::bennu::ApplyAudioModeTransition(
      request, target_synth_mode, reset_gain_control, ops);
}
#endif

void Init() {
  System sys;
  sys.Init(true);
  user_buttons.Init();

  Watchdog::Start();
  // Product USB runs on PB14/PB15; PA11/PA12 remain available to the panel
  // buttons. Bennu EX keeps the buttons disabled at the application layer.
  freeze_input.Init();
  seed_input.Init();
  codec_initialized = codec.Init();

  cv_reader.Init(&settings);
  midi_pitch_control.Reset();
#if defined(GOHO_SDK_ABSOLUTE_MIDI)
  midi_notes.Reset();
#endif
  calibrator.Init(&settings, &cv_reader, &normalization_detector);
  
  uint8_t* delay_buffers[3];
  delay_buffers[0] = delay_buffer_1;
  delay_buffers[1] = delay_buffer_1 + (256 * 1024);
  delay_buffers[2] = delay_buffer_2;
  
  processor.Init(delay_buffers, reverb_buffer);
  synth.Init(reverb_buffer);
  background_buffer_backup.Init(&processor, &settings);

  ui.Init(&settings, &gain_control, &calibrator, &background_buffer_backup);
  ui.set_front_panel_freeze_seed_disabled(kDisableFrontPanelFreezeSeed);

  // Leds::Init configures TIM3 channels 1-3. Initialize the WS2812 transport
  // afterwards so its channel 4 PWM/DMA setup is the final TIM3 configuration.
  ws2812_ready = ws2812.Init(goho::identity::kFirmwareVersion);
  hardware_event_monitor.Init(
      &usb_cdc, &ui, &cv_reader,
      &normalization_detector, &user_buttons,
      &freeze_input, &seed_input);
  command_console.Init(
      &usb_cdc, &factory_test, &hardware_event_monitor, &ui, &codec,
      &cv_reader, &settings);
  
  factory_test.Init(
      &cv_reader,
      &normalization_detector,
      &calibrator,
      &ui.switches());
  
  gain_control.Init(48000.0f, GainControl::SOFT_CLIPPING_MODE_OFF, true);

  // Keep the flash-recovery gesture disabled; it is separate from normal
  // Freeze/Seed button operation and rewrites the settings sector.
  const bool recovery_mode = false;
  // Settings::Init loads valid persisted state when available and otherwise
  // leaves Bennu's safe defaults in RAM. A blank or unavailable user-data
  // journal is a normal first-boot condition, not a request to hold the
  // product in the factory LED/audio test loop on every reset.
  (void)settings.Init(recovery_mode);
  if (ws2812_ready) {
    ws2812.SetPersistentLedState(settings.user_data().led);
  }
  const bool run_factory_test = false;
  if (run_factory_test) {
    factory_test.Start();
    ui.set_factory_test(true);
    normalization_detector.Init(2);
    codec.Start(48000, 48000 / kBlockRate, &FactoryTest::ProcessFn);
  } else {
#ifdef PROFILE_INTERRUPT
    DebugPin::Init();
#endif  // PROFILE_INTERRUPT
    ui.set_factory_test(false);
    synth_mode_start_time = 0;
    // Start in the processor path so the audio callback can sample the jack
    // probe. AUTO switches to the internal synth only after a confirmed
    // ten-second no-input interval.
    SetCurrentSynthMode(false);
  }
  bool was_frozen = background_buffer_backup.Load();
  if (was_frozen && !kDisableFrontPanelFreezeSeed) {
    ui.set_freeze_button_state(was_frozen);
    ConfigureAndStartCodec(false, true);
  } else if (!run_factory_test) {
    // AudioRuntime::Init prepares peripherals but does not start SAI/DMA or
    // invoke Process. Start it in processor mode so line input detection and
    // the no-input countdown can advance from the first boot.
    processor.Configure(
        Processor::Media(settings.state().media),
        normalization_detector.mono());
    ConfigureAndStartCodec(false, true);
  }

  // USB Audio, CDC, and MIDI use the HS PHY on PB14/PB15. The FS pins remain
  // USB1 and Freeze/Seed share PA11/PA12. The firmware keeps both button
  // handlers enabled; their physical use is mutually exclusive with USB1.
  if (kStartUsbMonitorAtBoot) {
    goho::usb::SetMidiReceiveHandler(nullptr, HandleMidiReceive);
    if (usb_cdc.Init()) {
      ui.set_usb_monitor_mode(true);
    }
  }
  ready = true;
}

void MonitorStateChange() {
  if (ui.should_ignore_state_change() || codec_transition_frames) {
#ifdef GOHO_TINYUSB
    pending_synth_mode_switch.Cancel();
#endif
    synth_mode_start_time = 0;
    return;
  }

  const CommandConsole::SourceMode source_mode = command_console.source_mode();
  if (source_mode == CommandConsole::SOURCE_SYNTH) {
#ifdef GOHO_TINYUSB
    (void)ApplyAudioModeChange(
        true, false, processor.media(), processor.mono(), true);
#else
    if (!CurrentSynthMode()) {
      codec.Stop();
      ConfigureAndStartCodec(true, true);
    }
#endif
    synth_mode_start_time = 0;
    return;
  }

  const bool physical_input_available = !normalization_detector.no_input();
  const bool usb_input_available = UsbAutoInputAvailable();
  const bool forced_external =
      source_mode == CommandConsole::SOURCE_USB ||
      source_mode == CommandConsole::SOURCE_LINE;
  const bool external_input = forced_external ||
      physical_input_available || usb_input_available;

  if (external_input) {
    Processor::Media media = Processor::Media(settings.state().media);
    bool mono = normalization_detector.mono();
    bool media_changed = media != processor.media();
    bool mono_changed = mono != processor.mono();

    const bool processor_reconfigure = mono_changed || media_changed;
#ifdef GOHO_TINYUSB
    (void)ApplyAudioModeChange(
        false, processor_reconfigure, media, mono,
        mono_changed || CurrentSynthMode());
#else
    if (CurrentSynthMode() || processor_reconfigure) {
      codec.Stop();
      processor.Configure(media, mono);
      ConfigureAndStartCodec(false, mono_changed || CurrentSynthMode());
    }
#endif
    synth_mode_start_time = 0;
    return;
  }

  // No physical or USB input: retain the original ten-second delay before
  // enabling the internal wavetable synthesizer.
  if (!CurrentSynthMode()) {
    if (!synth_mode_start_time) {
      synth_mode_start_time = system_clock.milliseconds();
      if (!synth_mode_start_time) synth_mode_start_time = 1;
#ifdef GOHO_TINYUSB
    } else if (goho::bennu::NoInputSynthTimeoutExpired(
                   static_cast<std::uint32_t>(system_clock.milliseconds()),
                   static_cast<std::uint32_t>(synth_mode_start_time))) {
      (void)ApplyAudioModeChange(
          true, false, processor.media(), processor.mono(), true);
#else
    } else if ((system_clock.milliseconds() - synth_mode_start_time) >= 10000) {
      codec.Stop();
      ConfigureAndStartCodec(true, true);
#endif
    }
  } else {
#ifdef GOHO_TINYUSB
    pending_synth_mode_switch.Cancel();
#endif
    synth_mode_start_time = 0;
  }
}

int main(void) {
  Init();
  bootloader_metadata_valid =
      goho::bootloader::ReadBootloaderMetadata(&bootloader_metadata) ==
      goho::bootloader::kValidBootloader;

  while (1) {
    const goho::board::h743::UserButtonEvent button_event =
        user_buttons.Poll();
    if (button_event == goho::board::h743::kEnterSystemDfu) {
      EnterSystemDfuFromApplication();
    }
    if (button_event == goho::board::h743::kEnterVirtualDisk ||
        midi_virtual_disk_pending.exchange(false, std::memory_order_acq_rel)) {
      EnterVirtualDiskFromApplication();
    }

    usb_cdc.Poll();
    midi_version_responder.Poll(
        goho::usb::MidiConfigured(),
        bootloader_metadata_valid ? &bootloader_metadata : nullptr,
        app_device_identity, TransmitMidiVersion, nullptr);
    ui.DoEvents();
    settings.ServicePendingStateSave();

    command_console.Poll();

    // Keep knob activity responsive without tying WS2812 timing to the main
    // loop. Display every direct control and every 4051 channel so no
    // physical attenuverter is omitted from the RGB feedback path.
    float scan_order[goho::board::h743::kPotHardwareCount] = {};
    float knob_values[Ws2812::kKnobCount] = {};
    for (std::size_t i = 0U; i < goho::board::h743::kPotHardwareCount; ++i) {
      scan_order[i] = cv_reader.raw_pot(static_cast<PotsAdcChannel>(i));
    }
    (void)goho::board::h743::BuildPhysicalPotValues(
        scan_order, goho::board::h743::kPotHardwareCount,
        knob_values, Ws2812::kKnobCount);
    if (ws2812_ready) {
      ws2812.UpdateKnobs(knob_values, Ws2812::kKnobCount);
    }

    // Select the WS2812 CDC indication as soon as CDC mode is entered. Text
    // output itself still waits for the USB host to enumerate (see Poll()).
    const bool monitoring = ui.usb_monitor_mode();
    hardware_event_monitor.SetEnabled(monitoring);

    MonitorStateChange();
    const CommandConsole::SourceMode source_mode = command_console.source_mode();
#ifdef GOHO_TINYUSB
    const auto led_streams = goho::usb::ObserveTinyUsbStreams();
    const bool line_available = !normalization_detector.no_input();
    const bool usb_auto_available = UsbAutoInputAvailable();
    const auto selected = CommandConsole::ResolveSource(
        source_mode, line_available, usb_auto_available, CurrentSynthMode());
#else
    const auto selected = CommandConsole::ResolveSource(
        source_mode, !normalization_detector.no_input(),
        UsbAutoInputAvailable(), CurrentSynthMode());
#endif
    const bool line_source = selected == CommandConsole::SOURCE_LINE;
    const bool usb_source = selected == CommandConsole::SOURCE_USB;
    const bool synth_source = selected == CommandConsole::SOURCE_SYNTH;
#ifdef GOHO_TINYUSB
    static goho::bennu::UsbInputLedRequest usb_input_led_request;
    // Do not attribute a PCM observation to a different session if the bus
    // state changed while evaluating the existing source rule.
    const auto led_streams_after = goho::usb::ObserveTinyUsbStreams();
    if (led_streams.bits == led_streams_after.bits) {
      ui.SetUsbInputLedRequest(usb_input_led_request.Update(
          led_streams, usb_auto_available,
          source_mode == CommandConsole::SOURCE_AUTO, usb_source, line_source));
    }
#endif
    const uint32_t no_input_ms = selected == CommandConsole::SOURCE_AUTO &&
        synth_mode_start_time
        ? system_clock.milliseconds() - static_cast<uint32_t>(synth_mode_start_time)
        : 0U;
    hardware_event_monitor.SetSourceStatus(
        line_source, usb_source, synth_source, no_input_ms);

    // With no Plaits-style engine selector, show the active BEADS source in
    // the idle WS2812 ring. Physical knob activity temporarily takes priority
    // and the shared display restores this source slot when the user releases
    // the control.
    const uint8_t operating_state_led = static_cast<uint8_t>(
        ResolveOperatingStateLedSlot(line_source, usb_source, synth_source));
    if (ws2812_ready && operating_state_led != last_operating_state_led) {
      ws2812.SetModel(0U, operating_state_led);
      last_operating_state_led = operating_state_led;
    }

    // Factory Test uses the separate debug UART. USB monitoring remains
    // independent so a fresh or blank settings sector cannot disable the
    // USB hardware event monitor.
    hardware_event_monitor.Poll();
    if (!CurrentSynthMode()) {
      background_buffer_backup.Process(ui.freeze_led_state());
    }
    processor.WasteCPUCycles(16);
  }
}

