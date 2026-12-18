#ifndef GOHO_LIB_PLATFORM_USER_DATA_H_
#define GOHO_LIB_PLATFORM_USER_DATA_H_

#include <cstddef>
#include <cstdint>

#include "goho_lib/platform/cv_calibration.h"

namespace goho::platform {

constexpr std::uint32_t kUserDataSchemaVersion = 1U;
constexpr std::uint32_t kUserDataMagic = 0x474F484FU;  // GOHO.
constexpr std::size_t kUserLedCount = 8U;
constexpr std::size_t kMaxCvInputChannels = 8U;
constexpr std::size_t kMaxCvOutputChannels = 8U;
constexpr std::size_t kModuleExtensionBytes = 64U;

enum class UserDataResult : std::uint8_t {
  kOk = 0,
  kDefaultsLoaded,
  kNoValidRecord,
  kInvalidArgument,
  kWriteFailed,
  kStorageFull,
};

/** Persisted brightness and display mode for the eight-LED user state. */
struct LedUserState {
  std::uint8_t brightness[kUserLedCount];
  std::uint8_t mode;
  std::uint8_t reserved[3];
};

/** Fixed-size, allocation-free state shared by modules and the Platform.
 * Calibration values are affine transfers; all arrays are channel-indexed. */
struct UserDataPayload {
  std::uint32_t schema_version;
  std::uint32_t generation;
  LedUserState led;
  CalibrationProfile cv_input[kMaxCvInputChannels];
  CalibrationProfile cv_output[kMaxCvOutputChannels];
  CalibrationProfile pitch_input;
  CalibrationProfile pitch_output;
  std::uint8_t module_extension[kModuleExtensionBytes];
};

/** Two-slot record format used by host backends and future Board backends. */
struct UserDataRecord {
  std::uint32_t magic;
  std::uint32_t schema_version;
  std::uint32_t generation;
  UserDataPayload payload;
  std::uint32_t crc32;
};

void SetDefaultUserData(UserDataPayload* payload) noexcept;
bool ValidateUserData(const UserDataPayload& payload) noexcept;
std::uint32_t ComputeUserDataCrc32(const UserDataRecord& record) noexcept;
void BuildUserDataRecord(const UserDataPayload& payload,
                         std::uint32_t generation,
                         UserDataRecord* record) noexcept;
bool ValidateUserDataRecord(const UserDataRecord& record) noexcept;

/** Minimal backend contract; implementations own the physical storage. */
class UserDataBackend {
 public:
  virtual bool ReadSlot(std::uint8_t slot, UserDataRecord* record) const noexcept = 0;
  virtual bool WriteSlot(std::uint8_t slot,
                         const UserDataRecord& record) noexcept = 0;
  virtual bool StorageFull() const noexcept { return false; }

 protected:
  // Backends have static ownership; deleting one through this interface is unsupported.
  ~UserDataBackend() = default;
};

/** Selects the newest valid record and writes the inactive slot first. */
class UserDataStore {
 public:
  explicit UserDataStore(UserDataBackend* backend) noexcept : backend_(backend) { }

  // Loads the newest valid slot or writes defaults to the caller on blank data.
  UserDataResult Load(UserDataPayload* payload) const noexcept;
  // Writes the inactive slot and verifies its CRC before returning success.
  UserDataResult Save(const UserDataPayload& payload) noexcept;
  // Replaces the caller payload with defaults and persists it as a new record.
  UserDataResult Reset(UserDataPayload* payload) noexcept;

 private:
  bool SelectNewest(UserDataRecord* record, std::uint8_t* slot) const noexcept;

  UserDataBackend* backend_;
};

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_USER_DATA_H_
