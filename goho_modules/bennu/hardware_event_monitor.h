#ifndef BEADS_HARDWARE_EVENT_MONITOR_H_
#define BEADS_HARDWARE_EVENT_MONITOR_H_

#include <stdint.h>

#include "bennu/drivers/cv_adc.h"
#include "bennu/drivers/pots_adc.h"
#include "goho_core/usb/usb_cdc.h"
#include "stmlib/stmlib.h"

namespace goho {
namespace board {
namespace h743 {
class UserButtons;
}
}
}

#if defined(GOHO_SDK_ENGINE_CONTROL)
#include "goho_core/control/engine_console.h"
#endif

namespace beads {

class CvReader;
class FreezeInput;
class NormalizationDetector;
class SeedInput;
class Ui;

// CDC monitor with one active hardware group at a time.
class HardwareEventMonitor {
 public:
  enum Group {
    GROUP_CV_IN = 0,
    GROUP_KNOB,
    GROUP_MUX,
    GROUP_BUTTON,
    GROUP_TRIG_GATE_IN,
    GROUP_LED,
    GROUP_CV_OUT,
    GROUP_TRIG_GATE_OUT,
    GROUP_UNUSED,
    GROUP_SOURCE_STATUS,
    GROUP_LAST,
  };

  HardwareEventMonitor()
      : usb_cdc_(NULL),
        ui_(NULL),
        cv_reader_(NULL),
        normalization_detector_(NULL),
        user_buttons_(NULL),
        freeze_input_(NULL),
        seed_input_(NULL),
        initialized_(false),
        enabled_(false),
        snapshot_valid_(false),
        group_(GROUP_CV_IN),
        last_group_refresh_ms_(0),
        compact_format_(false),
        line_source_(false),
        usb_source_(false),
        synth_source_(false),
        no_input_ms_(0) { }
  ~HardwareEventMonitor() { }

  void Init(
      goho::usb::Cdc* usb_cdc,
      Ui* ui,
      const CvReader* cv_reader,
      const NormalizationDetector* normalization_detector,
      const goho::board::h743::UserButtons* user_buttons,
      FreezeInput* freeze_input,
      SeedInput* seed_input);
  void SetEnabled(bool enabled);
  void SetSourceStatus(
      bool line_source, bool usb_source, bool synth_source,
      uint32_t no_input_ms);
  void Poll();

  const char* active_source() const {
    if (line_source_) return "LINE";
    if (usb_source_) return "USB";
    return synth_source_ ? "SYNTH" : "NONE";
  }

#if defined(GOHO_SDK_ENGINE_CONTROL)
  // Set before starting USB/audio. The same object drives panel and DSP.
  void SetEngineSelection(goho::control::EngineSelection* engines) {
    engine_selection_ = engines;
  }
  goho::control::EngineSelection* engines() const { return engine_selection_; }
#endif

  Group group() const { return group_; }
  uint8_t group_number() const {
    return static_cast<uint8_t>(group_) + 1U;
  }
  void SelectGroup(uint8_t group_number);
  void NextGroup();
  void PreviousGroup();
  void RefreshGroup();
  void StartLedTest();
  void StopLedTest();
  void RestartLedTest();
  void PrepareLedCommand();
  void ToggleFormat();
  static const char* GroupName(Group group);

 private:
  static const uint32_t kGroupRefreshIntervalMs = 50;
  void WriteLine(const char* text);
  void WriteCvInGroup();
  void WriteKnobGroup();
  void WriteMuxGroup();
  void WriteButtonGroup();
  void WriteTriggerGateInGroup();
  void WriteCvOutGroup();
  void WriteTriggerGateOutGroup();
  void WriteUnusedGroup();
#if defined(GOHO_SDK_ENGINE_CONTROL)
  void WriteEngineGroup();
#endif
  void WriteSourceStatusGroup();
  void WriteLedGroup();
  void WriteCompactGroup();

  goho::usb::Cdc* usb_cdc_;
  Ui* ui_;
  const CvReader* cv_reader_;
  const NormalizationDetector* normalization_detector_;
  const goho::board::h743::UserButtons* user_buttons_;
  FreezeInput* freeze_input_;
  SeedInput* seed_input_;
  bool initialized_;
  bool enabled_;
  bool snapshot_valid_;
  Group group_;
  uint32_t last_group_refresh_ms_;
  bool compact_format_;
  bool line_source_;
  bool usb_source_;
  bool synth_source_;
  uint32_t no_input_ms_;

#if defined(GOHO_SDK_ENGINE_CONTROL)
  goho::control::EngineSelection* engine_selection_ = nullptr;
#endif

  DISALLOW_COPY_AND_ASSIGN(HardwareEventMonitor);
};

}  // namespace beads

#endif  // BEADS_HARDWARE_EVENT_MONITOR_H_
