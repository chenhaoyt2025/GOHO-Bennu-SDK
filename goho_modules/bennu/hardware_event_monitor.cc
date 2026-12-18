#include "bennu/hardware_event_monitor.h"

#include <cstdio>
#include <cstring>

#include "stm32h7xx_hal.h"

#include "bennu/cv_reader.h"
#include "bennu/drivers/freeze_input.h"
#include "bennu/drivers/leds.h"
#include "bennu/drivers/seed_input.h"
#include "goho_core/usb/usb_cdc.h"
#include "bennu/normalization_detector.h"
#include "bennu/ui.h"
#include "goho_core/board/goho_h743/pot_hardware_map.h"
#include "goho_core/board/goho_h743/user_buttons.h"
#include "goho_core/usb/cdc_service.h"

namespace beads {

namespace {

const char* const kKnobNames[] = {
    "Time", "Density", "Pitch", "Size", "Shape"};
const char* const kMuxNames[] = {
    "Feedback", "Dry wet", "Reverb", "Time amount", "Size amount",
    "Shape amount", "Pitch amount"};
const char* const kButtonNames[] = {
    "Freeze", "Seed", "Media", "Assign"};

void AppendCrlf(char* line, size_t capacity) {
  if (line == NULL || capacity < 3U) {
    return;
  }
  const size_t length = std::strlen(line);
  if (length + 2U < capacity) {
    line[length] = '\r';
    line[length + 1U] = '\n';
    line[length + 2U] = '\0';
  }
}


}  // namespace

void HardwareEventMonitor::Init(
    goho::usb::Cdc* usb_cdc,
    Ui* ui,
    const CvReader* cv_reader,
    const NormalizationDetector* normalization_detector,
    const goho::board::h743::UserButtons* user_buttons,
    FreezeInput* freeze_input,
    SeedInput* seed_input) {
  usb_cdc_ = usb_cdc;
  ui_ = ui;
  cv_reader_ = cv_reader;
  normalization_detector_ = normalization_detector;
  user_buttons_ = user_buttons;
  freeze_input_ = freeze_input;
  seed_input_ = seed_input;
  initialized_ = usb_cdc_ != NULL && ui_ != NULL && cv_reader_ != NULL;
  enabled_ = false;
  snapshot_valid_ = false;
  group_ = GROUP_CV_IN;
  last_group_refresh_ms_ = 0;
  compact_format_ = false;
  line_source_ = false;
  usb_source_ = false;
  synth_source_ = false;
  no_input_ms_ = 0;
}

void HardwareEventMonitor::SetEnabled(bool enabled) {
  if (!initialized_) {
    enabled_ = false;
    return;
  }
  if (enabled_ == enabled) {
    return;
  }
  enabled_ = enabled;
  snapshot_valid_ = false;
  last_group_refresh_ms_ = 0;
  if (!enabled_) {
    StopLedTest();
  }
}

void HardwareEventMonitor::SetSourceStatus(
    bool line_source, bool usb_source, bool synth_source,
    uint32_t no_input_ms) {
  line_source_ = line_source;
  usb_source_ = usb_source;
  synth_source_ = synth_source;
  no_input_ms_ = no_input_ms;
}

void HardwareEventMonitor::Poll() {
  if (!initialized_ || !enabled_ || usb_cdc_ == NULL ||
      !usb_cdc_->configured()) {
    return;
  }

  const uint32_t now = HAL_GetTick();

  if (group_ == GROUP_LED) {
    return;
  }

  if (!snapshot_valid_ ||
      now - last_group_refresh_ms_ >= kGroupRefreshIntervalMs) {
    RefreshGroup();
    snapshot_valid_ = true;
    last_group_refresh_ms_ = now;
  }
}

void HardwareEventMonitor::SelectGroup(uint8_t selected_group_number) {
  const uint8_t index = selected_group_number == 0
      ? static_cast<uint8_t>(GROUP_LAST) - 1U
      : static_cast<uint8_t>(selected_group_number - 1U);
  if (index >= static_cast<uint8_t>(GROUP_LAST)) {
    return;
  }

  const Group next = static_cast<Group>(index);
  if (group_ == GROUP_LED && next != GROUP_LED) {
    StopLedTest();
  }
  group_ = next;
  snapshot_valid_ = false;
  last_group_refresh_ms_ = 0;

  if (group_ == GROUP_LED) {
    StartLedTest();
  }
}

void HardwareEventMonitor::NextGroup() {
  const uint8_t next = static_cast<uint8_t>(
      (static_cast<uint8_t>(group_) + 1U) % static_cast<uint8_t>(GROUP_LAST));
  SelectGroup(next == static_cast<uint8_t>(GROUP_LAST) - 1U
      ? 0U : next + 1U);
}

void HardwareEventMonitor::PreviousGroup() {
  const uint8_t current = static_cast<uint8_t>(group_);
  const uint8_t previous = current == 0
      ? static_cast<uint8_t>(GROUP_LAST) - 1U
      : current - 1U;
  SelectGroup(previous == static_cast<uint8_t>(GROUP_LAST) - 1U
      ? 0U : previous + 1U);
}

const char* HardwareEventMonitor::GroupName(Group group) {
  switch (group) {
    case GROUP_CV_IN: return "Cv in";
    case GROUP_KNOB: return "Knob";
    case GROUP_MUX: return "Mux";
    case GROUP_BUTTON: return "Button";
    case GROUP_TRIG_GATE_IN: return "Trigger gate";
    case GROUP_LED: return "Led";
    case GROUP_CV_OUT: return "Cv out";
    case GROUP_TRIG_GATE_OUT: return "Gate trigger out";
    case GROUP_UNUSED: return "Unused";
    case GROUP_SOURCE_STATUS: return "Source status";
    default: return "Unknown";
  }
}

void HardwareEventMonitor::RefreshGroup() {
  if (!initialized_ || !enabled_ || usb_cdc_ == NULL ||
      !usb_cdc_->configured()) {
    return;
  }

  if (compact_format_) {
    WriteCompactGroup();
    return;
  }

  char header[64];
  const uint8_t number = static_cast<uint8_t>(group_) + 1U;
#if defined(GOHO_SDK_ENGINE_CONTROL)
  const char* name = group_ == GROUP_UNUSED && engines() && engines()->count()
      ? "Engine" : GroupName(group_);
#else
  const char* name = GroupName(group_);
#endif
  std::snprintf(header, sizeof(header), "Group %u %s\r\n",
      static_cast<unsigned>(number), name);
  WriteLine(header);

  switch (group_) {
    case GROUP_CV_IN:
      WriteCvInGroup();
      break;
    case GROUP_KNOB:
      WriteKnobGroup();
      break;
    case GROUP_MUX:
      WriteMuxGroup();
      break;
    case GROUP_BUTTON:
      WriteButtonGroup();
      break;
    case GROUP_TRIG_GATE_IN:
      WriteTriggerGateInGroup();
      break;
    case GROUP_LED:
      WriteLedGroup();
      break;
    case GROUP_CV_OUT:
      WriteCvOutGroup();
      break;
    case GROUP_TRIG_GATE_OUT:
      WriteTriggerGateOutGroup();
      break;
    case GROUP_UNUSED:
      WriteUnusedGroup();
      break;
    case GROUP_SOURCE_STATUS:
      WriteSourceStatusGroup();
      break;
    default:
      break;
  }
}

void HardwareEventMonitor::WriteCvInGroup() {
  char line[192];
  for (uint8_t i = 0; i < CV_ADC_CHANNEL_LAST; ++i) {
    const bool has_probe = goho::board::h743::kCvHardwareHasProbe[i];
    const goho::board::h743::JackProbeChannel probe_channel =
        goho::board::h743::CvProbeChannel(i);
    const bool probe_known = has_probe && normalization_detector_ != NULL &&
        normalization_detector_->decision_ready();
    const bool probe_connected = probe_known &&
        !normalization_detector_->normalized(
            static_cast<NormalizationDetectorChannel>(probe_channel));
    const std::uint16_t raw = cv_reader_->cv_values()[i];
    const float board_value = goho::board::h743::CorrectedCvNormalized(
        i, goho::board::h743::NormalizePotAdc(raw));
    const float calibrated = cv_reader_->hardware_calibrate_cv(
        static_cast<CvAdcChannel>(i), board_value);
    if (goho::board::h743::FormatCvMonitorLine(
            i, raw, board_value, calibrated,
            probe_known,
            probe_connected, line, sizeof(line))) {
      AppendCrlf(line, sizeof(line));
    } else {
      continue;
    }
    WriteLine(line);
  }
}

void HardwareEventMonitor::WriteKnobGroup() {
  char line[192];
  for (std::size_t i = 0U; i < goho::board::h743::kDirectPotHardwareCount; ++i) {
    const auto& mapping = goho::board::h743::kPotHardwareMap[i];
    const auto channel = static_cast<PotsAdcChannel>(mapping.scan_index);
    if (goho::board::h743::FormatPotMonitorLine(
            mapping, cv_reader_->raw_pot_value(channel),
            kKnobNames[i], line, sizeof(line))) {
      AppendCrlf(line, sizeof(line));
    } else {
      continue;
    }
    WriteLine(line);
  }
}

void HardwareEventMonitor::WriteMuxGroup() {
  char line[192];
  for (std::size_t i = 0U; i < goho::board::h743::kMuxPotHardwareCount; ++i) {
    const auto& mapping = goho::board::h743::kPotHardwareMap[
        goho::board::h743::kDirectPotHardwareCount + i];
    const auto channel = static_cast<PotsAdcChannel>(mapping.scan_index);
    if (goho::board::h743::FormatPotMonitorLine(
            mapping, cv_reader_->raw_pot_value(channel),
            kMuxNames[i], line, sizeof(line))) {
      AppendCrlf(line, sizeof(line));
    } else {
      continue;
    }
    WriteLine(line);
  }
}

void HardwareEventMonitor::WriteButtonGroup() {
  char line[80];
  const bool states[] = {
      ui_->switches().pressed(SWITCH_FREEZE),
      ui_->switches().pressed(SWITCH_SEED),
      ui_->switches().pressed(SWITCH_MEDIA),
      ui_->switches().pressed(SWITCH_ASSIGN)};
  for (uint8_t i = 0; i < 4; ++i) {
    std::snprintf(line, sizeof(line), "B %u %s = %u\r\n",
        static_cast<unsigned>(i + 1U), kButtonNames[i],
        states[i] ? 1U : 0U);
    WriteLine(line);
  }
  if (user_buttons_ != NULL) {
    std::snprintf(line, sizeof(line), "U1=%u U2=%u\r\n",
        user_buttons_->user_1_pressed() ? 1U : 0U,
        user_buttons_->user_2_pressed() ? 1U : 0U);
    WriteLine(line);
  }
}

void HardwareEventMonitor::WriteTriggerGateInGroup() {
  char line[192];
  const bool freeze = freeze_input_ != NULL && freeze_input_->Read();
  const bool seed = seed_input_ != NULL && seed_input_->Read();
  const bool probe_known = normalization_detector_ != NULL &&
      normalization_detector_->decision_ready();
  const char* const probe_wait = probe_known ? "" : "WAIT ";
  const bool seed_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_SEED);
  const bool cv2_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_DENSITY_CV);
  const bool cv3_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_PITCH_CV);
  const bool cv4_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_TIME_CV);
  const bool cv5_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_SIZE_CV);
  const bool cv6_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_SHAPE_CV);
  const bool audio_left_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_AUDIO_LEFT);
  const bool audio_right_probe = probe_known && !normalization_detector_->normalized(
      NORMALIZATION_DETECTOR_CHANNEL_AUDIO_RIGHT);
  std::snprintf(line, sizeof(line), "Seed Gate active=%u probe=%s",
      seed ? 1U : 0U, probe_known ? (seed_probe ? "1" : "0") : "WAIT");
  AppendCrlf(line, sizeof(line));
  WriteLine(line);
  std::snprintf(line, sizeof(line), "Freeze Gate active=%u probe=N/A",
      freeze ? 1U : 0U);
  AppendCrlf(line, sizeof(line));
  WriteLine(line);
  static const char* const kProbeNames[7] = {
      "CV2", "CV3", "CV4", "CV5", "CV6", "AudioL", "AudioR"};
  const bool probe_states[7] = {cv2_probe, cv3_probe, cv4_probe, cv5_probe,
      cv6_probe, audio_left_probe, audio_right_probe};
  for (std::size_t i = 0U; i < 7U; ++i) {
    std::snprintf(line, sizeof(line), "%s probe=%s", kProbeNames[i],
        probe_known ? (probe_states[i] ? "1" : "0") : "WAIT");
    AppendCrlf(line, sizeof(line));
    WriteLine(line);
  }
}

void HardwareEventMonitor::WriteCvOutGroup() {
  WriteLine("Cv out 1 = unused\r\n");
  WriteLine("Cv out 2 = unused\r\n");
}

void HardwareEventMonitor::WriteTriggerGateOutGroup() {
  WriteLine("Gate trigger out 1 = unused\r\n");
  WriteLine("Gate trigger out 2 = unused\r\n");
}

void HardwareEventMonitor::WriteUnusedGroup() {
#if defined(GOHO_SDK_ENGINE_CONTROL)
  if (engines() && engines()->count()) {
    WriteEngineGroup();
    return;
  }
#endif
  WriteLine("Unused\r\n");
}

#if defined(GOHO_SDK_ENGINE_CONTROL)
void HardwareEventMonitor::WriteEngineGroup() {
  char line[128];
  const uint8_t current = engines()->index();
  const char* name = engines()->Name(current);
  std::snprintf(line, sizeof(line), "engine=%u count=%u name=%.80s\r\n",
                static_cast<unsigned>(current),
                static_cast<unsigned>(engines()->count()),
                name ? name : "-");
  WriteLine(line);
}
#endif

void HardwareEventMonitor::WriteSourceStatusGroup() {
  char line[64];
  if (line_source_) {
    std::snprintf(line, sizeof(line), "Src=Line\r\n");
  } else if (usb_source_) {
    std::snprintf(line, sizeof(line), "Src=Usb\r\n");
  } else if (synth_source_) {
    std::snprintf(line, sizeof(line), "Src=Synth\r\n");
  } else {
    std::snprintf(line, sizeof(line), "Src=None t=%us\r\n",
        static_cast<unsigned>(no_input_ms_ / 1000U));
  }
  WriteLine(line);
}

void HardwareEventMonitor::WriteLedGroup() {
  WriteLine("Led test: all off, manual control\r\n");
  WriteLine("Use: led <1-9> <0-255|on|off> or led auto\r\n");
}

void HardwareEventMonitor::WriteCompactGroup() {
  // Keep physical identities and raw ADC data visible in both output modes.
  if (group_ == GROUP_CV_IN) {
    WriteCvInGroup();
    return;
  }
  if (group_ == GROUP_KNOB) {
    WriteKnobGroup();
    return;
  }
  if (group_ == GROUP_MUX) {
    WriteMuxGroup();
    return;
  }
  if (group_ == GROUP_TRIG_GATE_IN) {
    WriteTriggerGateInGroup();
    return;
  }

  char line[256];
  int used = 0;
  switch (group_) {
    case GROUP_BUTTON: {
      const bool states[] = {
          ui_->switches().pressed(SWITCH_FREEZE),
          ui_->switches().pressed(SWITCH_SEED),
          ui_->switches().pressed(SWITCH_MEDIA),
          ui_->switches().pressed(SWITCH_ASSIGN)};
      used += std::snprintf(line + used, sizeof(line) - used, "Button ");
      for (uint8_t i = 0; i < 4; ++i) {
        used += std::snprintf(line + used, sizeof(line) - used,
            "B%u=%u%s", static_cast<unsigned>(i + 1U),
            states[i] ? 1U : 0U, i == 3 ? "" : " ");
      }
      if (user_buttons_ != NULL) {
        used += std::snprintf(line + used, sizeof(line) - used,
            " U1=%u U2=%u", user_buttons_->user_1_pressed() ? 1U : 0U,
            user_buttons_->user_2_pressed() ? 1U : 0U);
      }
      break;
    }
    case GROUP_LED:
      std::snprintf(line, sizeof(line), "Led test");
      used = static_cast<int>(std::strlen(line));
      break;
    case GROUP_CV_OUT:
      std::snprintf(line, sizeof(line), "Cv out 1=unused 2=unused");
      used = static_cast<int>(std::strlen(line));
      break;
    case GROUP_TRIG_GATE_OUT:
      std::snprintf(line, sizeof(line),
          "Gate trigger out 1=unused 2=unused");
      used = static_cast<int>(std::strlen(line));
      break;
    case GROUP_UNUSED:
#if defined(GOHO_SDK_ENGINE_CONTROL)
      if (engines() && engines()->count()) {
        WriteEngineGroup();
        return;
      }
#endif
      std::snprintf(line, sizeof(line), "Unused");
      used = static_cast<int>(std::strlen(line));
      break;
    case GROUP_SOURCE_STATUS:
      if (line_source_) {
        std::snprintf(line, sizeof(line), "Src=Line");
      } else if (usb_source_) {
        std::snprintf(line, sizeof(line), "Src=Usb");
      } else if (synth_source_) {
        std::snprintf(line, sizeof(line), "Src=Synth");
      } else {
        std::snprintf(line, sizeof(line), "Src=None t=%us",
            static_cast<unsigned>(no_input_ms_ / 1000U));
      }
      used = static_cast<int>(std::strlen(line));
      break;
    default:
      return;
  }
  if (used > 0) {
    WriteLine(line);
    WriteLine("\r\n");
  }
}

void HardwareEventMonitor::StartLedTest() {
  // Enter group 6 with every LED forced off. Individual LEDs are then
  // selected with the `led <n> <value>` command.
  if (ui_ == NULL) {
    return;
  }
  ui_->ClearLedOverrides();
  for (int i = 0; i < LED_LAST; ++i) {
    ui_->SetLedOverride(static_cast<Led>(i), 0);
  }
}

void HardwareEventMonitor::StopLedTest() {
  if (ui_ != NULL) {
    ui_->ClearLedOverrides();
  }
}

void HardwareEventMonitor::RestartLedTest() {
  // `led auto` clears manual overrides and returns to the CDC chase display.
  StopLedTest();
}

void HardwareEventMonitor::PrepareLedCommand() {
  if (group_ == GROUP_LED) {
    StartLedTest();
  } else {
    StopLedTest();
  }
}

void HardwareEventMonitor::ToggleFormat() {
  compact_format_ = !compact_format_;
  snapshot_valid_ = false;
  last_group_refresh_ms_ = 0;
}

void HardwareEventMonitor::WriteLine(const char* text) {
  if (usb_cdc_ != NULL && text != NULL) {
    usb_cdc_->Write(reinterpret_cast<const uint8_t*>(text), std::strlen(text));
  }
}

}  // namespace beads
