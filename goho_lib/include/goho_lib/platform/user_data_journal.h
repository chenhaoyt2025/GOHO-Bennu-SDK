#ifndef GOHO_LIB_PLATFORM_USER_DATA_JOURNAL_H_
#define GOHO_LIB_PLATFORM_USER_DATA_JOURNAL_H_

#include <cstddef>
#include <cstdint>

#include "goho_lib/platform/user_data.h"

namespace goho::platform {

constexpr std::uint32_t kUserDataJournalMagic = 0x474A4E4CU;  // GOHO journal.
constexpr std::uint16_t kUserDataJournalFormat = 1U;
constexpr std::size_t kFlashProgramWordBytes = 32U;

enum class UserDataNamespace : std::uint8_t {
  kSharedCalibration = 1U,
  kBennu = 2U,
  kPluto = 3U,
  kRhea = 4U,
  kElements = 5U,
};

/** Read-only capacity summary; torn entries count as consumed. */
struct JournalCapacityStatus {
  std::size_t total_entries;
  std::size_t free_entries;
  std::size_t namespace_records;
  std::uint32_t newest_generation;
  bool has_record;
};

/** Physical flash operations required by the append-only user-data journal. */
class FlashWordDevice {
 public:
  virtual std::size_t Capacity() const noexcept = 0;
  virtual bool Read(std::size_t offset, std::uint8_t* destination,
                    std::size_t size) const noexcept = 0;
  virtual bool ProgramWord(std::size_t offset,
                           const std::uint8_t* aligned_word) noexcept = 0;
  virtual bool EraseSector() noexcept = 0;

 protected:
  // Flash devices are statically owned and are never destroyed through this interface.
  ~FlashWordDevice() = default;
};

/** Maps logical UserDataStore slots to a 32-byte-programmed append journal.
 * Each physical entry is written once; a torn entry is skipped and earlier
 * valid generations remain readable. The backend never erases automatically.
 */
class JournalUserDataBackend final : public UserDataBackend {
 public:
  JournalUserDataBackend(FlashWordDevice* device,
                         UserDataNamespace name_space,
                         std::size_t first_entry_offset = 0U) noexcept;

  bool ReadSlot(std::uint8_t slot,
                UserDataRecord* record) const noexcept override;
  bool WriteSlot(std::uint8_t slot,
                 const UserDataRecord& record) noexcept override;
  bool StorageFull() const noexcept override { return storage_full_; }
  bool GetCapacityStatus(JournalCapacityStatus* status) const noexcept;

  static constexpr std::size_t EntrySize() noexcept {
    return kFlashProgramWordBytes +
        ((sizeof(UserDataRecord) + kFlashProgramWordBytes - 1U) /
         kFlashProgramWordBytes) * kFlashProgramWordBytes +
        kFlashProgramWordBytes;
  }

 private:
  bool FindFreeEntry(std::size_t* offset,
                     bool* storage_full) const noexcept;
  bool ReadEntry(std::size_t offset, std::uint8_t* name_space,
                 std::uint8_t* slot, UserDataRecord* record) const noexcept;

  FlashWordDevice* device_;
  UserDataNamespace name_space_;
  std::size_t first_entry_offset_;
  bool storage_full_;
};

/** Copies only board-level affine calibration into a module payload. */
void ApplySharedHardwareCalibration(const UserDataPayload& shared,
                                    UserDataPayload* module) noexcept;

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_USER_DATA_JOURNAL_H_
