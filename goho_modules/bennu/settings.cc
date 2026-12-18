// Copyright 2019 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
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
//
// -----------------------------------------------------------------------------
//
// Settings storage.

#include "bennu/settings.h"

#if defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT) || defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT_HOST_TEST)
#include "bennu/original_calibration_compat.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstring>

#include <stm32h7xx_hal.h>

namespace beads {

using namespace std;

namespace {

constexpr uint8_t kCvCoordinateVersion = 2U;
constexpr std::size_t kStateMarkerOffset = 1U;
constexpr std::uint32_t kStateMarker = 0x42535431U;
constexpr std::size_t kStateDataOffset = 8U;

static_assert(kStateDataOffset + sizeof(State) <=
                  goho::platform::kModuleExtensionBytes,
              "Bennu state does not fit its module extension");

void SetDefaultState(State* state) {
  *state = State();
  state->media = 3U;
  state->assignable_cv_destination = 0U;
  state->assignable_cv_amount[0] = 255U;
  state->assignable_cv_amount[1] = 0U;
  state->assignable_cv_amount[2] = 128U;
  state->gain = 0U;
  state->gate_output_mode = 0U;
  state->frozen = 0U;
  state->disable_autosave = 0U;
  state->monophonic_mode = 0U;
}

void EncodeState(const State& state,
                 goho::platform::UserDataPayload* data) {
  std::memcpy(data->module_extension + kStateMarkerOffset,
              &kStateMarker, sizeof(kStateMarker));
  std::memcpy(data->module_extension + kStateDataOffset, &state,
              sizeof(state));
}

void DecodeState(const goho::platform::UserDataPayload& data,
                 State* state) {
  std::uint32_t marker = 0U;
  std::memcpy(&marker, data.module_extension + kStateMarkerOffset,
              sizeof(marker));
  if (marker == kStateMarker) {
    std::memcpy(state, data.module_extension + kStateDataOffset,
                sizeof(*state));
  }
}

void SetBennuCvDefaults(goho::platform::UserDataPayload* data) {
  AdcCalibrationData calibration;
  calibration.scale = 2.0f;
  calibration.offset = -1.0f;
  data->cv_input[CV_ADC_CHANNEL_ASSIGN].runtime = calibration;
  data->cv_input[CV_ADC_CHANNEL_DENSITY].runtime = calibration;

  calibration.scale = 3.2f;
  calibration.offset = -1.6f;
  data->cv_input[CV_ADC_CHANNEL_TIME].runtime = calibration;
  data->cv_input[CV_ADC_CHANNEL_SIZE].runtime = calibration;
  data->cv_input[CV_ADC_CHANNEL_SHAPE].runtime = calibration;

  calibration.scale = 120.0f;
  calibration.offset = -60.0f;
  data->cv_input[CV_ADC_CHANNEL_PITCH].runtime = calibration;
  data->pitch_input.runtime = calibration;
  data->module_extension[0] = kCvCoordinateVersion;
}

void MigrateLegacyCvCoordinates(goho::platform::UserDataPayload* data) {
  if (data->module_extension[0] == kCvCoordinateVersion) return;

  goho::platform::UserDataPayload migrated = *data;

  // Rebase existing calibration in RAM when the ADC coordinate convention
  // changes. Flash is updated only by an explicit settings save.
  for (std::size_t i = 0; i < CV_ADC_CHANNEL_LAST; ++i) {
    goho::platform::CalibrationPair& hardware = migrated.cv_input[i].hardware;
    if (!goho::board::h743::RebaseRawToCorrectedCv(
            &hardware.scale, &hardware.offset)) {
      return;
    }
  }
  goho::platform::CalibrationPair& pitch_hardware = migrated.pitch_input.hardware;
  if (!goho::board::h743::RebaseRawToCorrectedCv(
          &pitch_hardware.scale, &pitch_hardware.offset)) {
    return;
  }
  migrated.module_extension[0] = kCvCoordinateVersion;
  *data = migrated;
}

}  // namespace

#define FIX_OUTLIER(destination, expected_value) if (fabsf(destination / expected_value - 1.0f) > 0.25f) { destination = expected_value; }
#define FIX_OUTLIER_ABSOLUTE(destination, expected_value) if (fabsf(destination - expected_value) > 0.1f) { destination = expected_value; }

bool Settings::Init(bool recovery_mode) {
#if defined(GOHO_BENNU_ORIGINAL_CAL_INIT) || \
    defined(GOHO_BENNU_ORIGINAL_CAL_INIT_HOST_TEST)
  // Global Settings construction may be skipped by the embedded startup path.
  // Select the Bennu scan policy before the first settings-sector read.
  user_data_store_.SetStorageMode(
      goho::board::h743::H743UserDataStorageMode::kBennuOriginalCompatible);
#endif
  storage_write_blocked_ = false;
  goho::platform::SetDefaultUserData(&persistent_data_.user_data);
  SetBennuCvDefaults(&persistent_data_.user_data);
  fill(&persistent_data_.padding[0],
       &persistent_data_.padding[sizeof(persistent_data_.padding)], 0);

  SetDefaultState(&state_);

  goho::platform::UserDataPayload shared_hardware = {};
  const goho::platform::UserDataResult shared_result =
      user_data_store_.LoadSharedCalibration(&shared_hardware);

  goho::platform::UserDataPayload loaded_data = persistent_data_.user_data;
  const goho::platform::UserDataResult module_result =
      user_data_store_.LoadModule(
          goho::platform::UserDataNamespace::kBennu, &loaded_data);
  persistent_data_.user_data = loaded_data;
  bool success = module_result == goho::platform::UserDataResult::kOk;
  if (success) {
    if (!recovery_mode) DecodeState(persistent_data_.user_data, &state_);
  } else {
#if defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT) || defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT_HOST_TEST)
    goho::board::h743::LegacyBennuSnapshot legacy = {};
    if (user_data_store_.ReadLegacyBennuCompatible(&legacy) &&
        legacy.legacy_valid) {
      if (legacy.persistent_format ==
          goho::board::h743::LegacyBennuSnapshot::PersistentFormat::kOriginalBeads120) {
        if (ConvertOriginalBeadsCalibration(
                legacy.original_persistent, &persistent_data_.user_data)) {
          if (!recovery_mode && legacy.state_valid) state_ = legacy.state;
          success = true;
        } else {
          // The bytes/checksum are structurally valid but coefficients are not
          // safe to import. Keep the sector intact and refuse a default save.
          storage_write_blocked_ = true;
        }
      } else if (legacy.persistent_format ==
                 goho::board::h743::LegacyBennuSnapshot::PersistentFormat::kGoho508 &&
                 goho::platform::ValidateUserData(legacy.persistent.user_data)) {
        persistent_data_ = legacy.persistent;
        if (!recovery_mode && legacy.state_valid) state_ = legacy.state;
        success = true;
        if (shared_result == goho::platform::UserDataResult::kOk) {
          goho::platform::ApplySharedHardwareCalibration(
              shared_hardware, &persistent_data_.user_data);
        }
      }
    }
#else
    // Read the old ChunkStorage image without invoking its destructive format
    // path. Migration only appends new records after the legacy log.
    PersistentData legacy = {};
    State legacy_state = state_;
    if (user_data_store_.ReadLegacyBennu(&legacy, &legacy_state) &&
        goho::platform::ValidateUserData(legacy.user_data)) {
      persistent_data_ = legacy;
      if (!recovery_mode) state_ = legacy_state;
      success = true;
      if (shared_result == goho::platform::UserDataResult::kOk) {
        goho::platform::ApplySharedHardwareCalibration(
            shared_hardware, &persistent_data_.user_data);
      }
    }
#endif
  }

  if (!success) {
    // The generic store returns generic identity calibration on an empty or
    // invalid journal. Restore Bennu's established runtime calibration curve
    // while retaining any shared board-level hardware coefficients loaded by
    // H743UserDataService.
    SetBennuCvDefaults(&persistent_data_.user_data);
  }

  if (success && shared_result != goho::platform::UserDataResult::kOk
#if defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT) || defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT_HOST_TEST)
      && persistent_data_.user_data.module_extension[0] !=
          kBennuCvCoordinateVersion
#endif
      ) {
    MigrateLegacyCvCoordinates(&persistent_data_.user_data);
  }

  if (success) {
    // Sanitize settings read from flash.
    CONSTRAIN(state_.media, 0, 3);
    CONSTRAIN(state_.assignable_cv_destination, 0, 3);
  }

  return success;
}

void Settings::SavePersistentData() {
  state_save_request_.Clear();
  if (storage_write_blocked_) {
    last_save_result_.store(goho::platform::UserDataResult::kInvalidArgument,
                            std::memory_order_relaxed);
    return;
  }
  fill(
      &persistent_data_.padding[0],
      &persistent_data_.padding[sizeof(persistent_data_.padding)],
      0);
  EncodeState(state_, &persistent_data_.user_data);
  const goho::platform::UserDataResult result = user_data_store_.SaveModule(
      goho::platform::UserDataNamespace::kBennu,
      persistent_data_.user_data);
  last_save_result_.store(result, std::memory_order_relaxed);
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  persistent_save_attempts_since_boot_.fetch_add(
      1U, std::memory_order_relaxed);
#endif
}

void Settings::SaveState() {
  state_save_request_.Request(HAL_GetTick());
}

void Settings::RestoreModuleDefaults() {
  state_save_request_.Clear();
  SetDefaultState(&state_);
  SetBennuCvDefaults(&persistent_data_.user_data);
}

void Settings::RequestFrozenStateSave(bool frozen) noexcept {
  pending_frozen_state_.store(frozen, std::memory_order_relaxed);
  frozen_state_save_pending_.store(true, std::memory_order_release);
}

void Settings::ServicePendingStateSave() {
  if (!frozen_state_save_pending_.exchange(false,
                                            std::memory_order_acquire)) {
    return;
  }
  state_.frozen = pending_frozen_state_.load(std::memory_order_relaxed);
  SaveState();
  if (state_save_request_.TakeIfDue(HAL_GetTick(), 500U)) SavePersistentData();
}

goho::platform::UserDataResult Settings::SaveSharedHardwareCalibration() {
  return user_data_store_.SaveSharedCalibration(persistent_data_.user_data);
}

goho::platform::UserDataResult Settings::LoadSharedHardwareCalibration(
    goho::platform::UserDataPayload* payload) const {
  return user_data_store_.LoadSharedCalibration(payload);
}

goho::platform::UserDataResult Settings::SaveSharedHardwareCalibration(
    const goho::platform::UserDataPayload& payload) {
  return user_data_store_.SaveSharedCalibration(payload);
}

goho::platform::UserDataResult Settings::GetStorageStatus(
    goho::platform::UserDataNamespace name_space,
    goho::board::h743::H743UserDataStorageStatus* status) const {
  return user_data_store_.GetStorageStatus(name_space, status);
}

}  // namespace beads
