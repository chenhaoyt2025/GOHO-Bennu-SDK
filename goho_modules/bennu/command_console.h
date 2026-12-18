#ifndef BEADSX_COMMAND_CONSOLE_H_
#define BEADSX_COMMAND_CONSOLE_H_

#include <stddef.h>
#include <stdint.h>

#include "stmlib/stmlib.h"
#include "goho_core/usb/usb_cdc.h"
#include "goho_core/usb/user_data_console.h"

namespace beads {

class Codec;
class CvReader;
class FactoryTest;
class HardwareEventMonitor;
class Ui;
class Settings;

// Text command endpoint for USB CDC. Digits select monitor groups directly;
// `+` and `-` move to the next or previous group.
class CommandConsole {
 public:
  enum SourceMode {
    SOURCE_AUTO = 0,
    SOURCE_USB,
    SOURCE_LINE,
    SOURCE_SYNTH,
  };

  CommandConsole()
      : usb_cdc_(NULL),
        factory_test_(NULL),
        hardware_event_monitor_(NULL),
        ui_(NULL),
        codec_(NULL),
        cv_reader_(NULL),
        settings_(NULL),
        line_length_(0),
        boot_info_sent_(false),
        source_mode_(SOURCE_AUTO),
        reverb_override_(false),
        reverb_percent_(0) { }
  ~CommandConsole() { }

  void Init(
      goho::usb::Cdc* usb_cdc,
      FactoryTest* factory_test,
      HardwareEventMonitor* hardware_event_monitor,
      Ui* ui,
      const Codec* codec,
      CvReader* cv_reader,
      Settings* settings);
  void Poll();

  SourceMode source_mode() const {
    return static_cast<SourceMode>(source_mode_);
  }
  // Shared by the codec callback and the foreground source display. AUTO
  // as a result means no selected input while the synth entry timer runs.
  static SourceMode ResolveSource(SourceMode requested, bool line,
                                  bool playback, bool synth_ready) {
    if (requested != SOURCE_AUTO) return requested;
    if (line) return SOURCE_LINE;
    if (playback) return SOURCE_USB;
    return synth_ready ? SOURCE_SYNTH : SOURCE_AUTO;
  }

  bool reverb_override() const { return reverb_override_; }
  uint8_t reverb_percent() const { return reverb_percent_; }

 private:
  static const size_t kLineSize = 128;

  void ProcessLine();
  void ProcessFactoryCommand(char* argument);
  void ProcessLedCommand(char* argument);
  void SelectMonitorGroup(uint8_t group_number);
  void ToggleMonitorFormat();
  void SelectNextMonitorGroup();
  void SelectPreviousMonitorGroup();
  void WriteBootInfo();
  void WriteDiagnostics();
  void Write(const char* text);
  void WriteLine(const char* text);
  bool IsArgument(const char* argument, const char* expected) const;
  bool ParseUnsigned(const char* text, int* value) const;
  void SetSourceMode(SourceMode mode);

  goho::usb::Cdc* usb_cdc_;
  FactoryTest* factory_test_;
  HardwareEventMonitor* hardware_event_monitor_;
  Ui* ui_;
  const Codec* codec_;
  CvReader* cv_reader_;
  Settings* settings_;
  goho::usb::cdc::UserDataConsole user_data_console_;
  char line_[kLineSize];
  uint16_t line_length_;
  bool boot_info_sent_;
  volatile uint8_t source_mode_;
  volatile bool reverb_override_;
  volatile uint8_t reverb_percent_;

  DISALLOW_COPY_AND_ASSIGN(CommandConsole);
};

}  // namespace beads

#endif  // BEADSX_COMMAND_CONSOLE_H_
