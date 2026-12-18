#ifndef GOHO_CORE_BOARD_GOHO_H743_USER_DATA_FLASH_H_
#define GOHO_CORE_BOARD_GOHO_H743_USER_DATA_FLASH_H_

#include <cstdint>

#include "goho_core/board/goho_h743/legacy_bennu_storage_layout.h"
#include "goho_lib/platform/user_data_journal.h"

namespace goho::board::h743 {

constexpr std::uint32_t kUserDataFlashStart = 0x081E0000U;
constexpr std::uint32_t kUserDataFlashEnd = 0x08200000U;
constexpr std::uint32_t kApplicationFlashStart = 0x08020000U;

struct LegacyBennuSnapshot {
  bool legacy_valid;
  bool state_valid;
  std::size_t journal_offset;
  enum class PersistentFormat : std::uint8_t {
    kNone = 0U,
    kGoho508,
    kOriginalBeads120,
  } persistent_format;
  LegacyBennuPersistentData persistent;
  LegacyBennuOriginalPersistentData original_persistent;
  LegacyBennuState state;
};

enum class H743UserDataStorageMode : std::uint8_t {
  kExisting = 0U,
  kBennuOriginalCompatible,
};

#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
enum class LegacyBennuChunkIssue : std::uint8_t {
  kNone = 0U,
  kOutOfRange,
  kHeaderReadFailed,
  kTagMismatch,
  kSizeMismatch,
  kPayloadReadFailed,
  kChecksumMismatch,
};

enum class LegacyBennuScanStage : std::uint8_t {
  kNotRun = 0U,
  kNullSnapshot,
  kFirstWordReadFailed,
  kErasedFirstWord,
  kJournalAtStart,
  kUnknownFirstWord,
  kLegacyOutOfRange,
  kLegacyHeaderReadFailed,
  kLegacyTagMismatch,
  kLegacySizeMismatch,
  kLegacyPayloadReadFailed,
  kLegacyChecksumMismatch,
  kStateWordReadFailed,
  kJournalMarker,
  kErasedMarker,
  kCapacityEnd,
};

struct LegacyBennuChunkDiagnostics {
  LegacyBennuChunkIssue issue;
  bool header_read;
  bool checksum_computed;
  std::uint32_t tag;
  std::uint16_t size;
  std::uint16_t stored_checksum;
  std::uint16_t computed_checksum;
};

/** Optional, compile-time diagnostic detail from the production scan path. */
struct LegacyBennuScanDiagnostics {
  LegacyBennuScanStage stage;
  bool scan_success;
  bool first_word_read;
  std::uint32_t first_word;
  std::size_t offset;
  std::uint16_t expected_persistent_size;
  LegacyBennuChunkDiagnostics persistent_chunk;
  std::uint32_t skipped_state_records;
  std::size_t last_skipped_state_offset;
  LegacyBennuChunkIssue last_skipped_state_issue;
};
#endif

struct H743UserDataStorageStatus {
  std::size_t sector_bytes;
  std::size_t journal_start_offset;
  std::size_t entry_bytes;
  std::size_t total_entries;
  std::size_t free_entries;
  std::size_t namespace_records;
  std::uint32_t newest_generation;
  bool has_record;
};

/** Scans the old append-only image without modifying it. */
bool ScanLegacyBennuStorage(const goho::platform::FlashWordDevice& flash,
                            LegacyBennuSnapshot* snapshot) noexcept;
/** Strictly recognizes exact GOHO-508 or original Beads-120 CALI layouts. */
bool ScanBennuStorageCompatible(
    const goho::platform::FlashWordDevice& flash,
    LegacyBennuSnapshot* snapshot) noexcept;
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
/** Same scanner and read order, with optional read-only stage observations. */
bool ScanLegacyBennuStorage(
    const goho::platform::FlashWordDevice& flash,
    LegacyBennuSnapshot* snapshot,
    LegacyBennuScanDiagnostics* diagnostics) noexcept;
#endif

/** H743 bank-2 sector-7 device, restricted to the existing settings sector. */
class H743UserDataFlash final : public goho::platform::FlashWordDevice {
 public:
  std::size_t Capacity() const noexcept override;
  bool Read(std::size_t offset, std::uint8_t* destination,
            std::size_t size) const noexcept override;
  bool ProgramWord(std::size_t offset,
                   const std::uint8_t* aligned_word) noexcept override;
  bool EraseSector() noexcept override;
};

/** Common namespace-aware access to module records and board calibration. */
class H743UserDataService {
 public:
  H743UserDataService() noexcept;
  H743UserDataService(H743UserDataStorageMode mode,
                      goho::platform::FlashWordDevice* injected_device) noexcept;

  /** Selects the storage scan policy without changing the injected device. */
  void SetStorageMode(H743UserDataStorageMode mode) noexcept { mode_ = mode; }
#if defined(GOHO_BENNU_ORIGINAL_CAL_INIT_HOST_TEST)
  H743UserDataStorageMode storage_mode_for_testing() const noexcept {
    return mode_;
  }
#endif

  goho::platform::UserDataResult LoadModule(
      goho::platform::UserDataNamespace module,
      goho::platform::UserDataPayload* payload) const noexcept;
  goho::platform::UserDataResult SaveModule(
      goho::platform::UserDataNamespace module,
      const goho::platform::UserDataPayload& payload) noexcept;
  goho::platform::UserDataResult LoadSharedCalibration(
      goho::platform::UserDataPayload* payload) const noexcept;
  goho::platform::UserDataResult SaveSharedCalibration(
      const goho::platform::UserDataPayload& payload) noexcept;
  goho::platform::UserDataResult GetStorageStatus(
      goho::platform::UserDataNamespace name_space,
      H743UserDataStorageStatus* status) const noexcept;

  /** Reads legacy Bennu records without modifying or erasing the sector. */
  bool ReadLegacyBennu(LegacyBennuPersistentData* persistent,
                       LegacyBennuState* state) const noexcept;
  /** Read-only snapshot API for the explicitly selected Bennu compatibility path. */
  bool ReadLegacyBennuCompatible(LegacyBennuSnapshot* snapshot) const noexcept;

 private:
  goho::platform::FlashWordDevice* Device(
      H743UserDataFlash* hardware_flash) const noexcept;
  bool JournalStartOffset(const goho::platform::FlashWordDevice& flash,
                          std::size_t* offset) const noexcept;

  H743UserDataStorageMode mode_;
  goho::platform::FlashWordDevice* injected_device_;
};

}  // namespace goho::board::h743

#endif  // GOHO_CORE_BOARD_GOHO_H743_USER_DATA_FLASH_H_
