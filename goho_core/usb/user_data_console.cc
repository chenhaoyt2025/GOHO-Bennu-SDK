#include "goho_core/usb/user_data_console.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "goho_core/board/goho_h743/cv_hardware_profile.h"
#include "goho_lib/platform/cv_calibration.h"

namespace goho {
namespace usb {
namespace cdc {
namespace {

using goho::board::h743::kCvInputCount;
using goho::board::h743::kCvInputHardwareSpecs;
using goho::board::h743::kCvPitch;

bool EqualIgnoreCase(const char* left, const char* right) noexcept {
  if (left == nullptr || right == nullptr) return false;
  while (*left != '\0' && *right != '\0') {
    char a = *left++;
    char b = *right++;
    if (a >= 'a' && a <= 'z') a = static_cast<char>(a - 'a' + 'A');
    if (b >= 'a' && b <= 'z') b = static_cast<char>(b - 'a' + 'A');
    if (a != b) return false;
  }
  return *left == '\0' && *right == '\0';
}

void CopyUpper(char* destination, std::size_t capacity,
               const char* source) noexcept {
  if (destination == nullptr || capacity == 0U) return;
  std::size_t index = 0U;
  if (source != nullptr) {
    while (source[index] != '\0' && index + 1U < capacity) {
      char value = source[index];
      destination[index] = value >= 'a' && value <= 'z'
          ? static_cast<char>(value - 'a' + 'A') : value;
      ++index;
    }
  }
  destination[index] = '\0';
}

bool ParseFiniteFloat(const char* text, float* value) noexcept {
  if (text == nullptr || value == nullptr || *text == '\0') return false;
  char* end = nullptr;
  const float parsed = std::strtof(text, &end);
  if (end == text || *end != '\0' || !std::isfinite(parsed)) return false;
  *value = parsed;
  return true;
}

const char* NamespaceName(goho::platform::UserDataNamespace name_space) noexcept {
  using goho::platform::UserDataNamespace;
  switch (name_space) {
    case UserDataNamespace::kBennu: return "BENNU";
    case UserDataNamespace::kPluto: return "PLUTO";
    case UserDataNamespace::kRhea: return "RHEA";
    case UserDataNamespace::kElements: return "ELEMENTS";
    default: return "UNKNOWN";
  }
}

const char* ResultName(goho::platform::UserDataResult result) noexcept {
  using goho::platform::UserDataResult;
  switch (result) {
    case UserDataResult::kOk: return "OK";
    case UserDataResult::kDefaultsLoaded: return "DEFAULTS";
    case UserDataResult::kNoValidRecord: return "NO_RECORD";
    case UserDataResult::kInvalidArgument: return "INVALID";
    case UserDataResult::kWriteFailed: return "WRITE_FAILED";
    case UserDataResult::kStorageFull: return "FULL";
  }
  return "UNKNOWN";
}

}  // namespace

UserDataConsole::UserDataConsole() noexcept
    : hooks_{}, staged_shared_{}, points_{}, selected_channel_(0U),
      point_count_(0U), staged_valid_(false), staged_dirty_(false) {}

void UserDataConsole::Init(const UserDataConsoleHooks& hooks) noexcept {
  hooks_ = hooks;
  CancelCalibration();
}

void UserDataConsole::Write(const char* line) const noexcept {
  if (hooks_.write_line != nullptr && line != nullptr) {
    hooks_.write_line(hooks_.context, line);
  }
}

bool UserDataConsole::WriteCapacity() const noexcept {
  if (hooks_.read_capacity == nullptr) {
    Write("ERR storage status unavailable");
    return false;
  }
  UserDataCapacitySummary status = {};
  const goho::platform::UserDataResult result = hooks_.read_capacity(
      hooks_.context, hooks_.module_namespace, &status);
  if (result != goho::platform::UserDataResult::kOk) {
    Write("ERR storage status read failed");
    return false;
  }
  char line[192] = {};
  std::snprintf(line, sizeof(line),
      "OK persist namespace=%s sector=%lu journal=%lu entry=%lu slots=%lu free=%lu records=%lu generation=%lu present=%u last=%s pending=%u",
      NamespaceName(hooks_.module_namespace),
      static_cast<unsigned long>(status.sector_bytes),
      static_cast<unsigned long>(status.journal_start_offset),
      static_cast<unsigned long>(status.entry_bytes),
      static_cast<unsigned long>(status.total_entries),
      static_cast<unsigned long>(status.free_entries),
      static_cast<unsigned long>(status.namespace_records),
      static_cast<unsigned long>(status.newest_generation),
      status.has_record ? 1U : 0U, ResultName(status.last_write_result),
      status.save_pending ? 1U : 0U);
  Write(line);
  return true;
}

bool UserDataConsole::WriteCalibrationStatus() noexcept {
  if (hooks_.load_shared == nullptr) {
    Write("ERR calibration read unavailable");
    return false;
  }
  goho::platform::UserDataPayload shared = {};
  const goho::platform::UserDataResult result =
      hooks_.load_shared(hooks_.context, &shared);
  if (result != goho::platform::UserDataResult::kOk &&
      result != goho::platform::UserDataResult::kDefaultsLoaded) {
    Write("ERR calibration read failed");
    return false;
  }
  char line[100] = {};
  std::snprintf(line, sizeof(line),
      "OK calibration schema=%lu source=%s channels=6 pitch=CV3",
      static_cast<unsigned long>(shared.schema_version),
      result == goho::platform::UserDataResult::kOk ? "saved" : "defaults");
  Write(line);
  std::snprintf(line, sizeof(line),
      "CAL PITCH input maps to CV3 hardware scale=%.7g offset=%.7g valid=%u",
      static_cast<double>(shared.pitch_input.hardware.scale),
      static_cast<double>(shared.pitch_input.hardware.offset),
      goho::platform::IsValidCalibrationProfile(shared.pitch_input) ? 1U : 0U);
  Write(line);
  for (std::size_t channel = 0U; channel < kCvInputCount; ++channel) {
    const goho::platform::CalibrationProfile& profile = shared.cv_input[channel];
    std::snprintf(line, sizeof(line),
        "CAL CV%u range=+-%uV polarity=reverse valid=%u scale=%.7g offset=%.7g",
        static_cast<unsigned>(channel + 1U),
        static_cast<unsigned>(kCvInputHardwareSpecs[channel].range_volts),
        goho::platform::IsValidCalibrationProfile(profile) ? 1U : 0U,
        static_cast<double>(profile.hardware.scale),
        static_cast<double>(profile.hardware.offset));
    Write(line);
  }
  return true;
}

bool UserDataConsole::BeginChannel(const char* token) noexcept {
  if (token == nullptr || token[0] != 'C' || token[1] != 'V' ||
      token[2] < '1' || token[2] > '6' || token[3] != '\0' ||
      hooks_.load_shared == nullptr || hooks_.module_payload == nullptr) {
    Write("ERR use CAL BEGIN CV1..CV6");
    return false;
  }
  goho::platform::UserDataPayload shared = {};
  const goho::platform::UserDataResult result =
      hooks_.load_shared(hooks_.context, &shared);
  if (result != goho::platform::UserDataResult::kOk &&
      result != goho::platform::UserDataResult::kDefaultsLoaded) {
    Write("ERR shared calibration unavailable");
    return false;
  }
  staged_shared_ = shared;
  selected_channel_ = static_cast<std::uint8_t>(token[2] - '1');
  point_count_ = 0U;
  staged_valid_ = true;
  staged_dirty_ = false;
  char line[64] = {};
  std::snprintf(line, sizeof(line),
      "OK CAL CV%u started; apply a measured reference voltage",
      static_cast<unsigned>(selected_channel_ + 1U));
  Write(line);
  return true;
}

bool UserDataConsole::AddCalibrationPoint(const char* token) noexcept {
  if (!staged_valid_ || token == nullptr || hooks_.read_cv_sample == nullptr) {
    Write("ERR run CAL BEGIN CV1..CV6 first");
    return false;
  }
  if (point_count_ >= 2U) {
    Write("ERR two points already staged; use CAL SAVE or CAL CANCEL");
    return false;
  }
  float volts = 0.0f;
  if (!ParseFiniteFloat(token, &volts)) {
    Write("ERR CAL POINT requires measured volts");
    return false;
  }
  const float range = kCvInputHardwareSpecs[selected_channel_].range_volts;
  if (volts < -range || volts > range) {
    Write("ERR reference voltage outside this CV range");
    return false;
  }
  float raw = 0.0f;
  if (!hooks_.read_cv_sample(hooks_.context, selected_channel_, &raw) ||
      !std::isfinite(raw) || raw < 0.0f || raw > 1.0f) {
    Write("ERR CV sample invalid");
    return false;
  }
  const float normalized_physical = (volts / range + 1.0f) * 0.5f;
  points_[point_count_++] = {raw, normalized_physical};
  if (point_count_ == 1U) {
    Write("OK first point recorded; apply a distinct measured voltage and repeat");
    return true;
  }
  goho::platform::CalibrationPair fitted = {};
  if (std::fabs(points_[1].physical - points_[0].physical) < 0.25f ||
      std::fabs(points_[1].raw - points_[0].raw) < 0.01f ||
      !goho::platform::FitCalibration(points_[0], points_[1], &fitted)) {
    --point_count_;
    Write("ERR calibration points too close or invalid; provide a wider span");
    return false;
  }
  staged_shared_.cv_input[selected_channel_].hardware = fitted;
  staged_shared_.cv_input[selected_channel_].valid = 1U;
  if (selected_channel_ == static_cast<std::uint8_t>(kCvPitch)) {
    staged_shared_.pitch_input.hardware = fitted;
    staged_shared_.pitch_input.valid = 1U;
  }
  staged_dirty_ = true;
  Write("OK two points fit; run CAL SAVE to write shared hardware coefficients");
  return true;
}

bool UserDataConsole::SaveCalibration() noexcept {
  if (!staged_valid_ || !staged_dirty_ || hooks_.save_shared == nullptr ||
      hooks_.module_payload == nullptr) {
    Write("ERR no complete calibration staged");
    return false;
  }
  const goho::platform::UserDataResult result =
      hooks_.save_shared(hooks_.context, staged_shared_);
  if (result != goho::platform::UserDataResult::kOk) {
    Write(result == goho::platform::UserDataResult::kStorageFull
        ? "ERR storage full; existing records preserved"
        : "ERR calibration save failed; existing record preserved");
    return false;
  }
  goho::platform::ApplySharedHardwareCalibration(
      staged_shared_, hooks_.module_payload);
  staged_valid_ = false;
  staged_dirty_ = false;
  point_count_ = 0U;
  Write("OK shared hardware calibration saved and applied; runtime curves unchanged");
  return true;
}

bool UserDataConsole::StageDefaults() noexcept {
  if (hooks_.module_payload == nullptr) {
    Write("ERR calibration payload unavailable");
    return false;
  }
  goho::platform::SetDefaultUserData(&staged_shared_);
  selected_channel_ = 0U;
  point_count_ = 0U;
  staged_valid_ = true;
  staged_dirty_ = true;
  Write("OK identity hardware coefficients staged; use CAL SAVE to append defaults");
  return true;
}

void UserDataConsole::CancelCalibration() noexcept {
  point_count_ = 0U;
  staged_valid_ = false;
  staged_dirty_ = false;
}

bool UserDataConsole::HandleCommand(const char* command,
                                    const char* argument) noexcept {
  if (EqualIgnoreCase(command, "PERSIST")) {
    if (EqualIgnoreCase(argument, "STATUS")) {
      (void)WriteCapacity();
      return true;
    }
    return false;
  }
  if (!EqualIgnoreCase(command, "CAL")) return false;
  char normalized[80] = {};
  CopyUpper(normalized, sizeof(normalized), argument);
  char* value = normalized;
  while (*value == ' ' || *value == '\t') ++value;
  char* end = value + std::strlen(value);
  while (end > value && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
  char* parameter = value;
  while (*parameter != '\0' && *parameter != ' ' && *parameter != '\t') ++parameter;
  if (*parameter != '\0') {
    *parameter++ = '\0';
    while (*parameter == ' ' || *parameter == '\t') ++parameter;
  }
  if (EqualIgnoreCase(value, "STATUS") && *parameter == '\0') {
    (void)WriteCalibrationStatus();
    return true;
  }
  if (EqualIgnoreCase(value, "BEGIN")) {
    (void)BeginChannel(parameter);
    return true;
  }
  if (EqualIgnoreCase(value, "POINT")) {
    (void)AddCalibrationPoint(parameter);
    return true;
  }
  if (EqualIgnoreCase(value, "SAVE") && *parameter == '\0') {
    (void)SaveCalibration();
    return true;
  }
  if (EqualIgnoreCase(value, "DEFAULT") && *parameter == '\0') {
    (void)StageDefaults();
    return true;
  }
  if (EqualIgnoreCase(value, "CANCEL") && *parameter == '\0') {
    CancelCalibration();
    Write("OK calibration staging cancelled; Flash unchanged");
    return true;
  }
  Write("ERR CAL: STATUS | BEGIN CV1..CV6 | POINT <measured-volts> | SAVE | DEFAULT | CANCEL");
  return true;
}

}  // namespace cdc
}  // namespace usb
}  // namespace goho
