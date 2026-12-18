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

#ifndef BEADS_SETTINGS_H_
#define BEADS_SETTINGS_H_

#include <atomic>
#include <cstdint>

#include "stmlib/stmlib.h"
#include "goho_core/board/goho_h743/user_data_flash.h"
#include "goho_lib/platform/debounced_save.h"
#include "goho_lib/platform/user_data.h"

#include "bennu/drivers/cv_adc.h"

namespace beads {

using AdcCalibrationData = goho::platform::CalibrationPair;

using PersistentData = goho::board::h743::LegacyBennuPersistentData;
using State = goho::board::h743::LegacyBennuState;

class Settings {
 public:
  Settings()
#if defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT) && \
    !defined(GOHO_BENNU_ORIGINAL_CAL_INIT)
      : user_data_store_(
            goho::board::h743::H743UserDataStorageMode::kBennuOriginalCompatible,
            nullptr)
#endif
      { }
  explicit Settings(goho::platform::FlashWordDevice* test_flash)
#if (defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT_HOST_TEST) || \
     defined(GOHO_BENNU_ORIGINAL_CAL_COMPAT)) && \
    !defined(GOHO_BENNU_ORIGINAL_CAL_INIT_HOST_TEST) && \
    !defined(GOHO_BENNU_ORIGINAL_CAL_INIT)
      : user_data_store_(
            goho::board::h743::H743UserDataStorageMode::kBennuOriginalCompatible,
            test_flash) { }
#else
      : user_data_store_(
            goho::board::h743::H743UserDataStorageMode::kExisting,
            test_flash) { }
#endif
  ~Settings() { }
  
  bool Init(bool recovery_mode);

  void SavePersistentData();
  void SaveState();
  void RestoreModuleDefaults();
  void RequestFrozenStateSave(bool frozen) noexcept;
  void ServicePendingStateSave();
  goho::platform::UserDataResult SaveSharedHardwareCalibration();
  goho::platform::UserDataResult LoadSharedHardwareCalibration(
      goho::platform::UserDataPayload* payload) const;
  goho::platform::UserDataResult SaveSharedHardwareCalibration(
      const goho::platform::UserDataPayload& payload);
  goho::platform::UserDataResult GetStorageStatus(
      goho::platform::UserDataNamespace name_space,
      goho::board::h743::H743UserDataStorageStatus* status) const;
#if defined(GOHO_BENNU_ORIGINAL_CAL_INIT_HOST_TEST)
  goho::board::h743::H743UserDataStorageMode storage_mode_for_testing() const noexcept {
    return user_data_store_.storage_mode_for_testing();
  }
#endif
  goho::platform::UserDataResult last_save_result() const noexcept {
    return last_save_result_.load(std::memory_order_relaxed);
  }
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  std::uint32_t persistent_save_attempts_since_boot() const noexcept {
    return persistent_save_attempts_since_boot_.load(
        std::memory_order_relaxed);
  }
#endif
  bool state_save_pending() const noexcept {
    return state_save_request_.pending();
  }
  
  inline State* mutable_state() {
    return &state_;
  }
  
  inline const State& state() const {
    return state_;
  }
  
  inline PersistentData* mutable_persistent_data() {
    return &persistent_data_;
  }

  inline const PersistentData& persistent_data() const {
    return persistent_data_;
  }

  inline goho::platform::UserDataPayload* mutable_user_data() {
    return &persistent_data_.user_data;
  }

  inline const goho::platform::UserDataPayload& user_data() const {
    return persistent_data_.user_data;
  }

 private:
  PersistentData persistent_data_;
  State state_;
  goho::board::h743::H743UserDataService user_data_store_;
  std::atomic<bool> pending_frozen_state_{false};
  std::atomic<bool> frozen_state_save_pending_{false};
  goho::platform::DebouncedSaveRequest state_save_request_;
  bool storage_write_blocked_ = false;
  std::atomic<goho::platform::UserDataResult> last_save_result_{
      goho::platform::UserDataResult::kNoValidRecord};
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  std::atomic<std::uint32_t> persistent_save_attempts_since_boot_{0U};
#endif
  
  DISALLOW_COPY_AND_ASSIGN(Settings);
};

}  // namespace beads

#endif  // BEADS_SETTINGS_H_
