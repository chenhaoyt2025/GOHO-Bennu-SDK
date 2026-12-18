#include "bennu/command_console.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "bennu/drivers/codec.h"
#include "bennu/drivers/leds.h"
#include "goho_core/usb/usb_audio.h"
#include "bennu/drivers/usb_audio_diag.h"
#if defined(GOHO_BENNU_USB_AUDIO_DIAG)
#include "bennu/drivers/usb_audio.h"
#endif
#ifdef GOHO_BENNU_SAMPLE_TRACE
#include "bennu/drivers/usb_audio_sample_trace.h"
#include "stm32h7xx_hal.h"
#endif
#include "bennu/factory_test.h"
#include "bennu/hardware_event_monitor.h"
#include "bennu/ui.h"
#include "bennu/drivers/cv_adc.h"
#include "bennu/drivers/pots_adc.h"
#include "bennu/cv_reader.h"
#include "bennu/settings.h"
#include "goho_core/board/goho_h743/cv_hardware_profile.h"
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
#include "bennu/storage_read_diag.h"
#endif
#include "bennu/normalization_detector.h"
#include "goho_core/bootloader/usb_boot_request.h"
#include "goho_core/usb/usb_composite_device.h"
#include "goho_core/usb/cdc_service.h"
#include "goho_core/usb/product_identity.h"
#if defined(GOHO_BENNU_TINYUSB_TRACE)
#include "goho_core/usb/tinyusb/audio_trace.h"
#include "stm32h7xx_hal.h"
#endif

namespace beads {

namespace {

bool Equals(const char* a, const char* b) {
  return a != NULL && b != NULL && std::strcmp(a, b) == 0;
}

#if defined(GOHO_BENNU_TINYUSB_TRACE)
struct TraceExportState {
  bool active;
  uint32_t index;
  uint32_t count;
  uint32_t last_send_ms;
  uint32_t session_id;
};

TraceExportState trace_export = {};

bool WriteTraceBuffer(goho::usb::Cdc* cdc, const char* line) {
  return cdc != NULL && line != NULL && cdc->Write(
      reinterpret_cast<const uint8_t*>(line), std::strlen(line));
}

void PollTraceExport(goho::usb::Cdc* cdc) {
  if (!trace_export.active || cdc == NULL) return;
  const uint32_t now = HAL_GetTick();
  if (static_cast<uint32_t>(now - trace_export.last_send_ms) < 10U) return;
  trace_export.last_send_ms = now;
  if (trace_export.index >= trace_export.count) {
    char line[96];
    goho::usb::trace::Status status = {};
    goho::usb::trace::GetStatus(&status);
    std::snprintf(line, sizeof(line), "TRACE_END,%lu,%lu,%lu,%lu\r\n",
        static_cast<unsigned long>(trace_export.session_id),
        static_cast<unsigned long>(trace_export.count),
        static_cast<unsigned long>(status.snapshot_overflow),
        static_cast<unsigned long>(status.export_failures));
    trace_export.active = false;
    if (!WriteTraceBuffer(cdc, line)) goho::usb::trace::RecordExportFailure();
    return;
  }

  goho::usb::trace::Snapshot s = {};
  if (!goho::usb::trace::ReadSnapshot(trace_export.index, &s)) {
    trace_export.active = false;
    goho::usb::trace::RecordExportFailure();
    return;
  }
  char line[384];
  std::snprintf(line, sizeof(line),
      "TRACE_REC,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
      static_cast<unsigned long>(trace_export.index),
      static_cast<unsigned long>(s.tick_ms),
      static_cast<unsigned long>(s.engine_rate_hz),
      static_cast<unsigned long>(s.capture_open),
      static_cast<unsigned long>(s.playback_open),
      static_cast<unsigned long>(s.capture_generation),
      static_cast<unsigned long>(s.playback_generation),
      static_cast<unsigned long>(s.generated_frames),
      static_cast<unsigned long>(s.fifo_requested_bytes),
      static_cast<unsigned long>(s.fifo_accepted_bytes),
      static_cast<unsigned long>(s.fifo_rejected_frames),
      static_cast<unsigned long>(s.fifo_partial_bytes),
      static_cast<unsigned long>(s.fifo_current_bytes),
      static_cast<unsigned long>(s.fifo_min_bytes),
      static_cast<unsigned long>(s.fifo_max_bytes),
      static_cast<unsigned long>(s.dcd_submit_count),
      static_cast<unsigned long>(s.dcd_submit_bytes),
      static_cast<unsigned long>(s.dcd_submit_failures),
      static_cast<unsigned long>(s.last_submit_ms),
      static_cast<unsigned long>(s.last_submit_bytes),
      static_cast<unsigned long>(s.last_submit_ok),
      static_cast<unsigned long>(s.dcd_completion_count),
      static_cast<unsigned long>(s.dcd_completion_bytes),
      static_cast<unsigned long>(s.dcd_completion_failures),
      static_cast<unsigned long>(s.dcd_completion_zero_bytes),
      static_cast<unsigned long>(s.last_completion_ms),
      static_cast<unsigned long>(s.last_completion_bytes),
      static_cast<unsigned long>(s.last_completion_result),
      static_cast<unsigned long>(s.audio_done_count),
      static_cast<unsigned long>(s.audio_done_bytes),
      static_cast<unsigned long>(s.usb_task_calls),
      static_cast<unsigned long>(s.usb_task_max_gap_ms));
  if (!WriteTraceBuffer(cdc, line)) {
    trace_export.active = false;
    goho::usb::trace::RecordExportFailure();
    return;
  }
  ++trace_export.index;
}
#endif

void Lowercase(char* text) {
  while (*text) {
    *text = static_cast<char>(std::tolower(static_cast<unsigned char>(*text)));
    ++text;
  }
}

}  // namespace

void CommandConsole::Init(
    goho::usb::Cdc* usb_cdc,
    FactoryTest* factory_test,
    HardwareEventMonitor* hardware_event_monitor,
    Ui* ui,
    const Codec* codec,
    CvReader* cv_reader,
    Settings* settings) {
  usb_cdc_ = usb_cdc;
  factory_test_ = factory_test;
  hardware_event_monitor_ = hardware_event_monitor;
  ui_ = ui;
  codec_ = codec;
  cv_reader_ = cv_reader;
  settings_ = settings;
  line_length_ = 0;
  boot_info_sent_ = false;
  source_mode_ = SOURCE_AUTO;
  reverb_override_ = false;
  reverb_percent_ = 0;
  const goho::usb::cdc::UserDataConsoleHooks hooks = {
      this,
      goho::platform::UserDataNamespace::kBennu,
      settings_ == NULL ? NULL : settings_->mutable_user_data(),
      [](void* context, goho::platform::UserDataPayload* payload) {
        CommandConsole* self = static_cast<CommandConsole*>(context);
        return self->settings_ == NULL
            ? goho::platform::UserDataResult::kInvalidArgument
            : self->settings_->LoadSharedHardwareCalibration(payload);
      },
      [](void* context, const goho::platform::UserDataPayload& payload) {
        CommandConsole* self = static_cast<CommandConsole*>(context);
        return self->settings_ == NULL
            ? goho::platform::UserDataResult::kInvalidArgument
            : self->settings_->SaveSharedHardwareCalibration(payload);
      },
      [](void* context, goho::platform::UserDataNamespace name_space,
         goho::usb::cdc::UserDataCapacitySummary* summary) {
        CommandConsole* self = static_cast<CommandConsole*>(context);
        if (self->settings_ == NULL || summary == NULL) {
          return goho::platform::UserDataResult::kInvalidArgument;
        }
        goho::board::h743::H743UserDataStorageStatus status = {};
        const goho::platform::UserDataResult result =
            self->settings_->GetStorageStatus(name_space, &status);
        if (result == goho::platform::UserDataResult::kOk) {
          summary->sector_bytes = status.sector_bytes;
          summary->journal_start_offset = status.journal_start_offset;
          summary->entry_bytes = status.entry_bytes;
          summary->total_entries = status.total_entries;
          summary->free_entries = status.free_entries;
          summary->namespace_records = status.namespace_records;
          summary->newest_generation = status.newest_generation;
          summary->has_record = status.has_record;
          summary->last_write_result = self->settings_->last_save_result();
          summary->save_pending = self->settings_->state_save_pending();
        }
        return result;
      },
      [](void* context, std::size_t channel, float* sample) {
        CommandConsole* self = static_cast<CommandConsole*>(context);
        if (self->cv_reader_ == NULL || sample == NULL || channel >= 6U) {
          return false;
        }
        *sample = goho::board::h743::CorrectedCvNormalized(
            channel, self->cv_reader_->raw_cv(
                static_cast<CvAdcChannel>(channel)));
        return true;
      },
      [](void* context, const char* line) {
        static_cast<CommandConsole*>(context)->WriteLine(line);
      }};
  user_data_console_.Init(hooks);
}

void CommandConsole::Poll() {
  if (usb_cdc_ == NULL) {
    return;
  }
#if defined(GOHO_BENNU_TINYUSB_TRACE)
  goho::usb::trace::PollSnapshots();
#endif

  const bool configured = usb_cdc_->configured();
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  usb_diag::Poll(*usb_cdc_);
#endif
  if (!configured) {
    boot_info_sent_ = false;
  } else if (!boot_info_sent_) {
    WriteBootInfo();
    boot_info_sent_ = true;
  }

  uint8_t byte = 0;
  while (usb_cdc_->ReadByte(&byte)) {
    if (byte == '\r' || byte == '\n') {
      if (line_length_ != 0) {
        line_[line_length_] = '\0';
        ProcessLine();
        line_length_ = 0;
      }
      continue;
    }

    if (byte == '\b' || byte == 0x7f) {
      if (line_length_ != 0) {
        --line_length_;
      }
      continue;
    }

    if (byte < 0x20 || byte > 0x7e) {
      continue;
    }

    if (line_length_ + 1U < kLineSize) {
      line_[line_length_++] = static_cast<char>(byte);
    } else {
      line_length_ = 0;
      WriteLine("ERR command too long");
    }
  }
#if defined(GOHO_BENNU_TINYUSB_TRACE)
  PollTraceExport(usb_cdc_);
#endif
}

void CommandConsole::ProcessLine() {
  char* command = line_;
  while (*command == ' ' || *command == '\t') {
    ++command;
  }
  if (*command == '\0') {
    return;
  }

#if defined(GOHO_SDK_ENGINE_CONTROL)
  using goho::control::EngineAction;
  if (hardware_event_monitor_ && hardware_event_monitor_->engines()) {
    auto* engines = hardware_event_monitor_->engines();
    const auto engine_cmd = goho::control::ParseEngineCommand(
        command, hardware_event_monitor_->group_number() == 9U,
        engines->count());
    switch (engine_cmd.action) {
      case EngineAction::kSelect:
        engines->Select(engine_cmd.index);
        SelectMonitorGroup(9);
        return;
      case EngineAction::kNext:
      case EngineAction::kPrevious:
        engines->Step(engine_cmd.action == EngineAction::kNext);
        SelectMonitorGroup(9);
        return;
      case EngineAction::kInvalid:
        WriteLine("ERR invalid engine index");
        return;
      case EngineAction::kNotHandled:
        break;
    }
  }
#endif

  // Digits 1-9 select groups directly; 0 selects group 10 (source status).
  if (command[1] == '\0' && command[0] >= '1' && command[0] <= '9') {
    SelectMonitorGroup(static_cast<uint8_t>(command[0] - '0'));
    return;
  }
  if (command[1] == '\0' && command[0] == '0') {
    SelectMonitorGroup(0);
    return;
  }
  if (Equals(command, "+")) {
    SelectNextMonitorGroup();
    return;
  }
  if (Equals(command, "-")) {
    SelectPreviousMonitorGroup();
    return;
  }
  if (Equals(command, "s") || Equals(command, "S")) {
    ToggleMonitorFormat();
    return;
  }

  char* argument = command;
  while (*argument != '\0' && *argument != ' ' && *argument != '\t') {
    ++argument;
  }
  if (*argument != '\0') {
    *argument++ = '\0';
    while (*argument == ' ' || *argument == '\t') {
      ++argument;
    }
  }
  char* argument_end = argument + std::strlen(argument);
  while (argument_end > argument &&
         std::isspace(static_cast<unsigned char>(argument_end[-1]))) {
    *--argument_end = '\0';
  }
  Lowercase(command);

  if (Equals(command, "help")) {
    goho::usb::cdc::WriteCommonHelp(
        [](void* context, const char* line) {
          static_cast<CommandConsole*>(context)->WriteLine(line);
        }, this);
    WriteLine("OK commands: help | ping | echo <text> | status | diag");
#ifdef GOHO_BENNU_SAMPLE_TRACE
    WriteLine("OK trace: trace status | mark | clear | export");
#elif defined(GOHO_BENNU_TINYUSB_TRACE)
    WriteLine("OK trace: trace id | arm | status | read");
#endif
    WriteLine("OK source: USB | LINE | SYNTH | OFF");
    WriteLine("OK reverb: REV 0-100 | OFF");
    WriteLine("OK monitor: group | refresh | 1-9 | 0=source | +/- | S");
    WriteLine("OK format: S toggles full or compact one-line output");
    WriteLine("OK groups: 1 Cv in | 2 Knob | 3 Mux | 4 Button");
    WriteLine("OK groups: 5 Trigger gate | 6 Led | 7 Cv out");
#if defined(GOHO_SDK_ENGINE_CONTROL)
    if (hardware_event_monitor_ && hardware_event_monitor_->engines() &&
        hardware_event_monitor_->engines()->count()) {
      WriteLine("OK groups: 8 Gate trigger out | 9 Engine | 0 Source");
      WriteLine("OK engine: 9 reads; in 9 +/- steps; E<number>/M<number> selects");
    } else
#endif
    {
      WriteLine("OK groups: 8 Gate trigger out | 9 Unused | 0 Source");
    }
    WriteLine("OK led: led <1-9> <0-255|on|off> | led auto");
    WriteLine("OK boot: boot info | XXX = virtual disk");
    WriteLine("OK factory: factory help");
    WriteLine("OK persistence: PERSIST STATUS | SAVE | DEFAULT");
    WriteLine("OK calibration: cal status | cal begin CV1..CV6 | cal point <measured-volts> | cal save | cal default | cal cancel");
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    WriteLine("OK storage: storage diag (fixed, read-only snapshot)");
#endif
    return;
  }

  if (Equals(command, "ping")) {
    WriteLine("Pong");
    return;
  }

  if (Equals(command, "status")) {
#ifdef GOHO_TINYUSB
    char status[160];
    const char* mode = "AUTO";
    switch (source_mode()) {
      case SOURCE_USB: mode = "USB"; break;
      case SOURCE_LINE: mode = "LINE"; break;
      case SOURCE_SYNTH: mode = "SYNTH"; break;
      case SOURCE_AUTO: break;
    }
    std::snprintf(status, sizeof(status), "OK version=%s CDC=%u Audio=%u USB=%u release=%s clock48=%u underrun=%lu overrun=%lu mode=%s source=%s",
        GOHO_FIRMWARE_VERSION_LABEL, usb_cdc_->configured(), goho::usb::PlaybackEnabled(), usb_cdc_->configured(), GOHO_FIRMWARE_VERSION_LABEL,
        goho::usb::AudioClockValid(), (unsigned long)goho::usb::PlaybackUnderruns(),
        (unsigned long)goho::usb::CaptureOverruns(), mode,
        hardware_event_monitor_ ? hardware_event_monitor_->active_source() : "NONE");
#elif defined(GOHO_BENNU_SAMPLE_TRACE)
    char status[128];
    std::snprintf(status, sizeof(status),
        "OK version=%s CDC=%u Audio=%u USB=%u release=%s",
        GOHO_FIRMWARE_VERSION,
        usb_cdc_->configured() ? 1U : 0U,
        goho::usb::PlaybackEnabled() ? 1U : 0U,
        usb_cdc_->configured() ? 1U : 0U,
        usb_trace::kReleaseLabel);
#else
    char status[128];
    std::snprintf(status, sizeof(status),
        "OK version=%s CDC=%u Audio=%u USB=%u",
        GOHO_FIRMWARE_VERSION,
        usb_cdc_->configured() ? 1U : 0U,
        goho::usb::PlaybackEnabled() ? 1U : 0U,
        usb_cdc_->configured() ? 1U : 0U);
#endif
    WriteLine(status);
    return;
  }

  if (Equals(command, "diag")) {
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
    if (Equals(argument, "audio") || Equals(argument, "audio reset")) {
      usb_diag::Snapshot(settings_ ? settings_->state().media : 255U,
                         Equals(argument, "audio reset"));
      return;
    }
#endif
    WriteDiagnostics();
    return;
  }

#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (Equals(command, "storage")) {
    if (!storage_read_diag::IsStorageDiagCommand(command, argument)) {
      WriteLine("ERR usage: storage diag");
      return;
    }
    if (settings_ == NULL) {
      WriteLine("ERR storage diag unavailable");
      return;
    }
    goho::board::h743::H743UserDataFlash flash;
    std::uint8_t head[storage_read_diag::kSectorHeadBytes] = {};
    const bool head_read = flash.Read(0U, head, sizeof(head));
    goho::board::h743::LegacyBennuSnapshot snapshot = {};
    goho::board::h743::LegacyBennuScanDiagnostics scan = {};
    const bool scan_ok = goho::board::h743::ScanLegacyBennuStorage(
        flash, &snapshot, &scan);
    const goho::platform::UserDataPayload& user_data = settings_->user_data();
    const bool formatted = storage_read_diag::EmitSnapshot(
        head_read, head, scan_ok, snapshot, scan, user_data,
        settings_->persistent_save_attempts_since_boot(),
        settings_->last_save_result(), settings_->state_save_pending(),
        CV_ADC_CHANNEL_PITCH, CV_ADC_CHANNEL_DENSITY,
        [this](const char* line) { WriteLine(line); });
    if (!formatted) WriteLine("ERR storage diag formatting failed");
    return;
  }
#endif

#ifdef GOHO_BENNU_SAMPLE_TRACE
  if (Equals(command, "trace")) {
    if (Equals(argument, "status")) {
      char status[512];
      const int length = usb_trace::FormatStatus(
          status, sizeof(status), HAL_GetTick());
      if (length > 0 && static_cast<size_t>(length) < sizeof(status)) {
        WriteLine(status);
      } else {
        WriteLine("ERR trace status formatting failed");
      }
      return;
    }
    if (Equals(argument, "mark")) {
      usb_trace::ManualMark(HAL_GetTick());
      WriteLine("OK trace marker stored");
      return;
    }
    if (Equals(argument, "clear")) {
      usb_trace::Clear();
      WriteLine("OK trace cleared and armed");
      return;
    }
    if (Equals(argument, "export")) {
      if (!usb_trace::IsFrozen()) usb_trace::ManualMark(HAL_GetTick());
      if (usb_trace::BeginExport()) {
        WriteLine("OK trace export started");
      } else {
        WriteLine("ERR trace is still collecting or export is active");
      }
      return;
    }
    WriteLine("ERR usage: trace status | mark | clear | export");
    return;
  }
#endif

#if defined(GOHO_BENNU_TINYUSB_TRACE)
  if (Equals(command, "trace")) {
    Lowercase(argument);
    if (Equals(argument, "id")) {
      WriteLine("GOHO_USB_TRACE_001");
      WriteLine("TRACE_PCM=STEREO_24BIT_IN_32BIT_SLOT");
      WriteLine("TRACE_SEQUENCE=SEQ24_CRC8_MODULO");
      WriteLine("TRACE_SIGNAL_PEAK_DBFS=-42.14");
      return;
    }
    if (Equals(argument, "arm")) {
      if (trace_export.active || !goho::usb::trace::Arm()) {
        WriteLine("ERR TRACE_ARM requires stopped streams and internal 48000Hz");
        return;
      }
      goho::usb::trace::Status s = {};
      goho::usb::trace::GetStatus(&s);
      char line[80];
      std::snprintf(line, sizeof(line), "TRACE_ARMED,%lu,%lu\r\n",
          static_cast<unsigned long>(s.session_id),
          static_cast<unsigned long>(s.engine_rate_hz));
      Write(line);
      return;
    }
    if (Equals(argument, "status")) {
      goho::usb::trace::Status s = {};
      goho::usb::trace::GetStatus(&s);
      if (s.capture_open || s.playback_open) {
        WriteLine("ERR TRACE_STATUS requires stopped streams");
        return;
      }
      if (s.session_id == 0U || !goho::usb::trace::Freeze() ||
          !goho::usb::trace::GetStatus(&s)) {
        WriteLine("ERR TRACE_STATUS has no completed session");
        return;
      }
      char line[180];
      std::snprintf(line, sizeof(line),
          "TRACE_STATUS,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
          static_cast<unsigned long>(s.session_id),
          static_cast<unsigned long>(s.armed),
          static_cast<unsigned long>(s.invalid_rate),
          static_cast<unsigned long>(s.engine_rate_hz),
          static_cast<unsigned long>(s.capture_open),
          static_cast<unsigned long>(s.playback_open));
      Write(line);
      std::snprintf(line, sizeof(line),
          "TRACE_FIFO,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
          static_cast<unsigned long>(s.generated_frames),
          static_cast<unsigned long>(s.fifo_requested_bytes),
          static_cast<unsigned long>(s.fifo_accepted_bytes),
          static_cast<unsigned long>(s.fifo_rejected_frames),
          static_cast<unsigned long>(s.fifo_partial_bytes),
          static_cast<unsigned long>(s.fifo_current_bytes),
          static_cast<unsigned long>(s.fifo_min_bytes),
          static_cast<unsigned long>(s.fifo_max_bytes));
      Write(line);
      std::snprintf(line, sizeof(line),
          "TRACE_USB,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
          static_cast<unsigned long>(s.dcd_submit_count),
          static_cast<unsigned long>(s.dcd_submit_bytes),
          static_cast<unsigned long>(s.dcd_submit_failures),
          static_cast<unsigned long>(s.dcd_completion_count),
          static_cast<unsigned long>(s.dcd_completion_bytes),
          static_cast<unsigned long>(s.dcd_completion_failures),
          static_cast<unsigned long>(s.dcd_completion_zero_bytes),
          static_cast<unsigned long>(s.audio_done_count),
          static_cast<unsigned long>(s.audio_done_bytes),
          static_cast<unsigned long>(s.usb_task_calls),
          static_cast<unsigned long>(s.usb_task_max_gap_ms));
      Write(line);
      std::snprintf(line, sizeof(line),
          "TRACE_STREAMS,%lu,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
          static_cast<unsigned long>(s.capture_starts),
          static_cast<unsigned long>(s.capture_stops),
          static_cast<unsigned long>(s.playback_starts),
          static_cast<unsigned long>(s.playback_stops),
          static_cast<unsigned long>(s.snapshot_count),
          static_cast<unsigned long>(s.snapshot_overflow),
          static_cast<unsigned long>(s.export_failures));
      Write(line);
      return;
    }
    if (Equals(argument, "read")) {
      goho::usb::trace::Status s = {};
      goho::usb::trace::GetStatus(&s);
      if (s.capture_open || s.playback_open || trace_export.active ||
          s.session_id == 0U || !goho::usb::trace::Freeze() ||
          !goho::usb::trace::GetStatus(&s)) {
        WriteLine("ERR TRACE_READ requires a completed stopped session");
        return;
      }
      trace_export.active = true;
      trace_export.index = 0U;
      trace_export.count = s.snapshot_count;
      trace_export.session_id = s.session_id;
      trace_export.last_send_ms = HAL_GetTick();
      char line[256];
      std::snprintf(line, sizeof(line), "TRACE_BEGIN,%lu,%lu\r\n",
          static_cast<unsigned long>(s.session_id),
          static_cast<unsigned long>(s.snapshot_count));
      Write(line);
      WriteLine("TRACE_COLUMNS,index,tick,rate,cap,play,capgen,playgen,generated,requested,accepted,reject,partial,fifo,fmin,fmax,submit,subbytes,subfail,subtick,sublen,subok,done,donebytes,donefail,zero,donetick,donelen,result,audiodone,audbytes,taskcalls,taskgap");
      return;
    }
    WriteLine("ERR usage: trace id | arm | status | read");
    return;
  }
#endif

  if (Equals(command, "persist")) {
    if (user_data_console_.HandleCommand(command, argument)) return;
    if (settings_ == NULL) {
      WriteLine("ERR persistence unavailable");
      return;
    }
    if (goho::usb::cdc::IsCommand(argument, "SAVE")) {
      settings_->SavePersistentData();
      const goho::platform::UserDataResult result = settings_->last_save_result();
      WriteLine(result == goho::platform::UserDataResult::kOk
          ? "OK Bennu settings saved"
          : (result == goho::platform::UserDataResult::kStorageFull
              ? "ERR storage full; existing records preserved"
              : "ERR Bennu settings save failed"));
      return;
    }
    if (goho::usb::cdc::IsCommand(argument, "DEFAULT")) {
      settings_->RestoreModuleDefaults();
      WriteLine("OK Bennu runtime defaults applied; use PERSIST SAVE to keep them");
      return;
    }
    WriteLine("ERR use PERSIST STATUS | SAVE | DEFAULT");
    return;
  }

  if (Equals(command, "cal")) {
    (void)user_data_console_.HandleCommand(command, argument);
    return;
  }

  // Source commands are runtime-only overrides. OFF is the single reset
  // command: it restores LINE > USB > SYNTH and clears any REV override.
  if (Equals(command, "usb")) {
    SetSourceMode(SOURCE_USB);
    WriteLine("OK source USB");
    return;
  }

  if (Equals(command, "line")) {
    SetSourceMode(SOURCE_LINE);
    WriteLine("OK source LINE");
    return;
  }

  if (Equals(command, "synth")) {
    SetSourceMode(SOURCE_SYNTH);
    WriteLine("OK source SYNTH");
    return;
  }

  if (Equals(command, "off")) {
    SetSourceMode(SOURCE_AUTO);
    reverb_override_ = false;
    reverb_percent_ = 0;
    WriteLine("OK source AUTO; reverb knob/CV");
    return;
  }

  // REV has higher priority than the hardware knob/CV mix value. The DSP
  // applies the override at the final reverb parameter boundary.
  if (Equals(command, "rev")) {
    int percent = 0;
    if (!ParseUnsigned(argument, &percent) || percent < 0 || percent > 100) {
      WriteLine("ERR REV value must be 0-100");
      return;
    }
    reverb_percent_ = static_cast<uint8_t>(percent);
    reverb_override_ = true;
    char message[48];
    std::snprintf(message, sizeof(message), "OK REV %d\r\n", percent);
    Write(message);
    return;
  }

  if (Equals(command, "monitor")) {
    WriteLine(usb_cdc_->configured()
                  ? "OK monitor follows Usb: on"
                  : "OK monitor follows Usb: off");
    return;
  }

  if (Equals(command, "group")) {
    if (hardware_event_monitor_ == NULL) {
      WriteLine("ERR monitor unavailable");
    } else {
      hardware_event_monitor_->RefreshGroup();
    }
    return;
  }

  if (Equals(command, "refresh")) {
    if (hardware_event_monitor_ == NULL) {
      WriteLine("ERR monitor unavailable");
    } else {
      hardware_event_monitor_->RefreshGroup();
    }
    return;
  }

  if (Equals(command, "factory")) {
    ProcessFactoryCommand(argument);
    return;
  }

  if (Equals(command, "boot") && IsArgument(argument, "info")) {
    WriteBootInfo();
    return;
  }

  // XXX is the user-facing command for a software request to enter the
  // bootloader's USB virtual-disk updater. The command is intentionally
  // accepted without an argument so a stray command cannot reboot the unit.
  {
    const goho::usb::cdc::VirtualDiskHooks hooks = {
        this,
        [](void* context, const char* text) {
          static_cast<CommandConsole*>(context)->WriteLine(text);
        },
        [](void*) { goho::usb_boot_request::RequestVirtualDisk(); },
        [](void* context) {
          static_cast<CommandConsole*>(context)->usb_cdc_->Poll();
        },
        [](void*, uint32_t milliseconds) { HAL_Delay(milliseconds); },
        [](void*) {
          goho::usb::DeInitCompositeDevice();
          HAL_Delay(20U);
          goho::usb_boot_request::ResetToBootloader();
        }};
    if (goho::usb::cdc::HandleVirtualDiskCommand(
            command, argument, hooks)) {
      return;
    }
  }

  if (Equals(command, "echo")) {
    Write("OK echo ");
    WriteLine(argument);
    return;
  }

  if (Equals(command, "led")) {
    ProcessLedCommand(argument);
    return;
  }

  Write("ERR unknown command: ");
  WriteLine(command);
}

void CommandConsole::SelectMonitorGroup(uint8_t group_number) {
  if (hardware_event_monitor_ == NULL) {
    WriteLine("ERR monitor unavailable");
    return;
  }
  hardware_event_monitor_->SelectGroup(group_number);
  hardware_event_monitor_->RefreshGroup();
}

void CommandConsole::ToggleMonitorFormat() {
  if (hardware_event_monitor_ == NULL) {
    WriteLine("ERR monitor unavailable");
    return;
  }
  hardware_event_monitor_->ToggleFormat();
  hardware_event_monitor_->RefreshGroup();
}

void CommandConsole::SelectNextMonitorGroup() {
  if (hardware_event_monitor_ == NULL) {
    WriteLine("ERR monitor unavailable");
    return;
  }
  hardware_event_monitor_->NextGroup();
  hardware_event_monitor_->RefreshGroup();
}

void CommandConsole::SelectPreviousMonitorGroup() {
  if (hardware_event_monitor_ == NULL) {
    WriteLine("ERR monitor unavailable");
    return;
  }
  hardware_event_monitor_->PreviousGroup();
  hardware_event_monitor_->RefreshGroup();
}

void CommandConsole::ProcessLedCommand(char* argument) {
  if (ui_ == NULL) {
    WriteLine("ERR LED unavailable");
    return;
  }
  if (IsArgument(argument, "auto")) {
    ui_->ClearLedOverrides();
    if (hardware_event_monitor_ != NULL) {
      hardware_event_monitor_->RestartLedTest();
    }
    WriteLine("OK Led auto");
    return;
  }

  char* value_text = argument;
  while (*value_text != '\0' && *value_text != ' ' && *value_text != '\t') {
    ++value_text;
  }
  if (*value_text == '\0') {
    WriteLine("ERR usage: led <1-9> <0-255|on|off>");
    return;
  }
  *value_text++ = '\0';
  while (*value_text == ' ' || *value_text == '\t') {
    ++value_text;
  }

  int number = 0;
  if (!ParseUnsigned(argument, &number) || number < 1 || number > LED_LAST) {
    WriteLine("ERR LED number must be 1-9");
    return;
  }

  int intensity = 0;
  if (IsArgument(value_text, "on")) {
    intensity = 255;
  } else if (IsArgument(value_text, "off")) {
    intensity = 0;
  } else if (!ParseUnsigned(value_text, &intensity) ||
             intensity < 0 || intensity > 255) {
    WriteLine("ERR LED value must be 0-255, on, or off");
    return;
  }

  if (hardware_event_monitor_ != NULL) {
    hardware_event_monitor_->PrepareLedCommand();
  }
  ui_->SetLedOverride(static_cast<Led>(number - 1),
      static_cast<uint8_t>(intensity));
  char message[48];
  std::snprintf(message, sizeof(message), "OK Led %d = %d\r\n",
      number, intensity);
  Write(message);
}

void CommandConsole::WriteDiagnostics() {
  const bool codec_initialized = codec_ != NULL && codec_->initialized();
  const bool codec_running = codec_ != NULL && codec_->running();
  const bool dma_failed = codec_ != NULL && codec_->dma_failed();
  const bool usb_configured = usb_cdc_ != NULL && usb_cdc_->configured();
  const bool usb_audio_class = goho::usb::PlaybackEnabled();
  const bool usb_audio_input = goho::usb::PlaybackInputSignal();

  char line[256];
  std::snprintf(
      line, sizeof(line),
      "GOHO_DIAG codec_initialized=%u codec_running=%u dma_failed=%u "
      "usb_cdc=%u usb_audio_class=%u usb_audio_input=%u "
      "cv_output=UNCONFIRMED usb_midi=IMPLEMENTED_NOT_HW_VERIFIED\r\n",
      codec_initialized ? 1U : 0U,
      codec_running ? 1U : 0U,
      dma_failed ? 1U : 0U,
      usb_configured ? 1U : 0U,
      usb_audio_class ? 1U : 0U,
      usb_audio_input ? 1U : 0U);
  Write(line);
}

void CommandConsole::Write(const char* text) {
  if (usb_cdc_ != NULL && text != NULL) {
    usb_cdc_->Write(text);
  }
}

void CommandConsole::WriteLine(const char* text) {
  Write(text);
  Write("\r\n");
}

void CommandConsole::ProcessFactoryCommand(char* argument) {
  if (factory_test_ == NULL) {
    WriteLine("ERR factory unavailable");
    return;
  }

  char* subcommand = argument;
  while (subcommand != NULL && (*subcommand == ' ' || *subcommand == '\t')) {
    ++subcommand;
  }
  if (subcommand == NULL || *subcommand == '\0' ||
      IsArgument(subcommand, "help")) {
    WriteLine("OK factory pot <1-13> | cv <1-6>");
    WriteLine("OK factory gate <freeze|seed|media|assign|freeze_cv|seed_cv>");
    WriteLine("OK factory norm <seed|time_cv|size_cv|shape_cv|pitch_cv|density_cv|audio_l|audio_r>");
    WriteLine("OK factory calibrate <3-7> | raw <0x00-0xff>");
    return;
  }

  char* value_text = subcommand;
  while (*value_text != '\0' && *value_text != ' ' && *value_text != '\t') {
    ++value_text;
  }
  if (*value_text != '\0') {
    *value_text++ = '\0';
    while (*value_text == ' ' || *value_text == '\t') {
      ++value_text;
    }
  }

  if (IsArgument(subcommand, "status")) {
    WriteLine(factory_test_->running()
                  ? "FACTORY MODE=ACTIVE"
                  : "FACTORY MODE=INACTIVE");
    WriteLine("FACTORY USB_BRIDGE=READY");
    return;
  }

  if (IsArgument(subcommand, "raw")) {
    int raw_command = 0;
    if (!ParseUnsigned(value_text, &raw_command) ||
        raw_command < 0 || raw_command > 255) {
      WriteLine("ERR usage: factory raw <0x00-0xff>");
      return;
    }
    const uint8_t response = factory_test_->ExecuteRequest(
        static_cast<uint8_t>(raw_command));
    char message[96];
    std::snprintf(
        message, sizeof(message), "FACTORY RAW 0x%02X -> %u (0x%02X)\r\n",
        raw_command, static_cast<unsigned>(response), response);
    Write(message);
    return;
  }

  if (IsArgument(subcommand, "pot") || IsArgument(subcommand, "cv") ||
      IsArgument(subcommand, "calibrate")) {
    int number = 0;
    if (!ParseUnsigned(value_text, &number)) {
      WriteLine("ERR factory argument must be a number");
      return;
    }

    uint8_t opcode = 0;
    int count = 0;
    const char* kind = subcommand;
    const char* name = "UNKNOWN";
    if (IsArgument(subcommand, "pot")) {
      opcode = FACTORY_TEST_READ_POT;
      count = POTS_ADC_CHANNEL_LAST;
      static const char* const names[] = {
          "FEEDBACK", "DRY_WET", "REVERB", "TIME_CV_AMOUNT",
          "SIZE_CV_AMOUNT", "SHAPE_CV_AMOUNT", "PITCH_CV_AMOUNT",
          "MUX8", "TIME", "DENSITY", "PITCH", "SIZE", "SHAPE"};
      if (number >= 1 && number <= count) name = names[number - 1];
    } else if (IsArgument(subcommand, "cv")) {
      opcode = FACTORY_TEST_READ_CV;
      count = CV_ADC_CHANNEL_LAST;
      static const char* const names[] = {
          "ASSIGN", "DENSITY", "PITCH", "TIME", "SIZE", "SHAPE"};
      if (number >= 1 && number <= count) name = names[number - 1];
    } else {
      opcode = FACTORY_TEST_CALIBRATE;
      count = 7;
    }

    if (number < 1 || number > count) {
      WriteLine("ERR factory argument out of range");
      return;
    }

    const uint8_t response = factory_test_->ExecuteRequest(static_cast<uint8_t>(
        (opcode << 5) | static_cast<uint8_t>(number - 1)));
    char message[128];
    if (opcode == FACTORY_TEST_CALIBRATE) {
      std::snprintf(
          message, sizeof(message), "FACTORY CALIBRATE %d = %s (0x%02X)\r\n",
          number, response ? "OK" : "FAIL", response);
    } else {
      const float normalized = static_cast<float>(response) / 256.0f;
      std::snprintf(
          message, sizeof(message), "FACTORY %s %d %s = %.3f RAW=%u\r\n",
          kind, number, name, normalized,
          static_cast<unsigned>(response));
    }
    Write(message);
    return;
  }

  if (IsArgument(subcommand, "gate") || IsArgument(subcommand, "norm")) {
    static const char* const gate_names[] = {
        "freeze", "seed", "media", "assign", "freeze_cv", "seed_cv"};
    static const int gate_values[] = {0, 1, 2, 3, 4, 5};
    static const char* const norm_names[] = {
        "seed", "time_cv", "size_cv", "shape_cv", "pitch_cv",
        "density_cv", "audio_l", "audio_r"};
    const char* const* names = IsArgument(subcommand, "gate")
        ? gate_names : norm_names;
    const int count = IsArgument(subcommand, "gate")
        ? 6 : NORMALIZATION_DETECTOR_CHANNEL_LAST;
    int number = -1;
    for (int i = 0; i < count; ++i) {
      if (IsArgument(value_text, names[i])) {
        number = i;
        break;
      }
    }
    if (number < 0) {
      WriteLine(IsArgument(subcommand, "gate")
                    ? "ERR unknown gate"
                    : "ERR unknown normalization channel");
      return;
    }
    const uint8_t opcode = IsArgument(subcommand, "gate")
        ? FACTORY_TEST_READ_GATE : FACTORY_TEST_READ_NORMALIZATION;
    const int argument_value = IsArgument(subcommand, "gate")
        ? gate_values[number] : number;
    const uint8_t response = factory_test_->ExecuteRequest(static_cast<uint8_t>(
        (opcode << 5) | static_cast<uint8_t>(argument_value)));
    char message[128];
    std::snprintf(
        message, sizeof(message), "FACTORY %s %s = %u\r\n",
        subcommand, names[number], static_cast<unsigned>(response));
    Write(message);
    return;
  }

  WriteLine("ERR usage: factory help");
}

void CommandConsole::SetSourceMode(SourceMode mode) {
  source_mode_ = static_cast<uint8_t>(mode);
}

bool CommandConsole::ParseUnsigned(const char* text, int* value) const {
  if (text == NULL || value == NULL || *text == '\0') {
    return false;
  }
  char* end = NULL;
  const long parsed = std::strtol(text, &end, 0);
  if (end == text || *end != '\0') {
    return false;
  }
  *value = static_cast<int>(parsed);
  return true;
}

void CommandConsole::WriteBootInfo() {
  char identity[64];
  std::snprintf(identity, sizeof(identity), "BOOT GOHO v%s",
                GOHO_FIRMWARE_VERSION_LABEL);
  WriteLine(identity);
#ifdef GOHO_TINYUSB
  WriteLine("BOOT RELEASE " GOHO_FIRMWARE_VERSION_LABEL);
#elif defined(GOHO_BENNU_SAMPLE_TRACE)
  char release[64];
  std::snprintf(release, sizeof(release), "BOOT RELEASE %s",
                usb_trace::kReleaseLabel);
  WriteLine(release);
#endif
  WriteLine("BOOT USB CDC READY");
  WriteLine("BOOT USB AUDIO READY");
  WriteLine("BOOT USB MIDI READY");
  if (hardware_event_monitor_ != NULL) {
    hardware_event_monitor_->RefreshGroup();
  }
}

bool CommandConsole::IsArgument(
    const char* argument, const char* expected) const {
  if (argument == NULL || expected == NULL) {
    return false;
  }
  while (*argument != '\0' && *expected != '\0') {
    const char a = static_cast<char>(std::tolower(
        static_cast<unsigned char>(*argument)));
    const char b = static_cast<char>(std::tolower(
        static_cast<unsigned char>(*expected)));
    if (a != b) {
      return false;
    }
    ++argument;
    ++expected;
  }
  return *argument == '\0' && *expected == '\0';
}

}  // namespace beads
