#ifndef GOHO_CORE_USB_USER_DATA_CONSOLE_H_
#define GOHO_CORE_USB_USER_DATA_CONSOLE_H_

#include <cstddef>
#include <cstdint>

#include "goho_core/usb/cdc_service.h"
#include "goho_lib/platform/user_data.h"
#include "goho_lib/platform/user_data_journal.h"

namespace goho {
namespace usb {
namespace cdc {

struct UserDataCapacitySummary {
  std::size_t sector_bytes;
  std::size_t journal_start_offset;
  std::size_t entry_bytes;
  std::size_t total_entries;
  std::size_t free_entries;
  std::size_t namespace_records;
  std::uint32_t newest_generation;
  bool has_record;
  goho::platform::UserDataResult last_write_result;
  bool save_pending;
};

struct UserDataConsoleHooks {
  void* context;
  goho::platform::UserDataNamespace module_namespace;
  goho::platform::UserDataPayload* module_payload;
  goho::platform::UserDataResult (*load_shared)(
      void*, goho::platform::UserDataPayload*);
  goho::platform::UserDataResult (*save_shared)(
      void*, const goho::platform::UserDataPayload&);
  goho::platform::UserDataResult (*read_capacity)(
      void*, goho::platform::UserDataNamespace, UserDataCapacitySummary*);
  bool (*read_cv_sample)(void*, std::size_t, float*);
  LineWriter write_line;
};

/** Shared CDC interface for read-only capacity and explicit board CV calibration. */
class UserDataConsole final {
 public:
  UserDataConsole() noexcept;
  void Init(const UserDataConsoleHooks& hooks) noexcept;
  /** Returns true when a PERSIST or CAL command was consumed. */
  bool HandleCommand(const char* command, const char* argument) noexcept;

 private:
  void Write(const char* line) const noexcept;
  bool WriteCapacity() const noexcept;
  bool WriteCalibrationStatus() noexcept;
  bool BeginChannel(const char* token) noexcept;
  bool AddCalibrationPoint(const char* token) noexcept;
  bool SaveCalibration() noexcept;
  bool StageDefaults() noexcept;
  void CancelCalibration() noexcept;

  UserDataConsoleHooks hooks_;
  goho::platform::UserDataPayload staged_shared_;
  goho::platform::CalibrationPoint points_[2];
  std::uint8_t selected_channel_;
  std::uint8_t point_count_;
  bool staged_valid_;
  bool staged_dirty_;
};

}  // namespace cdc
}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_USER_DATA_CONSOLE_H_
