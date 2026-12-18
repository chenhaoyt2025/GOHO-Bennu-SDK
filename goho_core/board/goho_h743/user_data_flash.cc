#include "goho_core/board/goho_h743/user_data_flash.h"

#include <cstring>

#include "stm32h7xx_hal.h"

namespace goho::board::h743 {
namespace {

#if defined(GOHO_GRAPH_PROTOTYPE_BUILD)
constexpr auto kGraphPrototypeNamespace =
    static_cast<goho::platform::UserDataNamespace>(6U);
#endif

constexpr std::size_t kFlashSectorBytes = kUserDataFlashEnd - kUserDataFlashStart;

bool IsErased(const std::uint8_t* bytes, std::size_t size) noexcept {
  for (std::size_t i = 0U; i < size; ++i) {
    if (bytes[i] != 0xFFU) return false;
  }
  return true;
}

bool IsKnownModule(goho::platform::UserDataNamespace module) noexcept {
  return module == goho::platform::UserDataNamespace::kBennu ||
      module == goho::platform::UserDataNamespace::kPluto ||
      module == goho::platform::UserDataNamespace::kRhea ||
      module == goho::platform::UserDataNamespace::kElements ||
#if defined(GOHO_GRAPH_PROTOTYPE_BUILD)
      module == kGraphPrototypeNamespace;
#else
      false;
#endif
}

bool IsKnownNamespace(goho::platform::UserDataNamespace name_space) noexcept {
  return name_space == goho::platform::UserDataNamespace::kSharedCalibration ||
      IsKnownModule(name_space);
}

}  // namespace

H743UserDataService::H743UserDataService() noexcept
    : mode_(H743UserDataStorageMode::kExisting), injected_device_(nullptr) { }

H743UserDataService::H743UserDataService(
    H743UserDataStorageMode mode,
    goho::platform::FlashWordDevice* injected_device) noexcept
    : mode_(mode), injected_device_(injected_device) { }

goho::platform::FlashWordDevice* H743UserDataService::Device(
    H743UserDataFlash* hardware_flash) const noexcept {
  return injected_device_ != nullptr ? injected_device_ : hardware_flash;
}

std::size_t H743UserDataFlash::Capacity() const noexcept {
  return kFlashSectorBytes;
}

bool H743UserDataFlash::Read(std::size_t offset,
                             std::uint8_t* destination,
                             std::size_t size) const noexcept {
  if (destination == nullptr || offset > Capacity() ||
      size > Capacity() - offset) {
    return false;
  }
  if (size != 0U) {
    const std::uintptr_t address = kUserDataFlashStart + offset;
    const std::uintptr_t aligned = address & ~std::uintptr_t(31U);
    const std::uintptr_t end = (address + size + 31U) & ~std::uintptr_t(31U);
    SCB_InvalidateDCache_by_Addr(
        reinterpret_cast<std::uint32_t*>(aligned),
        static_cast<std::int32_t>(end - aligned));
  }
  std::memcpy(destination,
              reinterpret_cast<const void*>(kUserDataFlashStart + offset),
              size);
  return true;
}

bool H743UserDataFlash::ProgramWord(
    std::size_t offset, const std::uint8_t* aligned_word) noexcept {
  if (__get_IPSR() != 0U || aligned_word == nullptr ||
      reinterpret_cast<std::uintptr_t>(aligned_word) %
          goho::platform::kFlashProgramWordBytes != 0U ||
      offset % goho::platform::kFlashProgramWordBytes != 0U ||
      offset > Capacity() ||
      goho::platform::kFlashProgramWordBytes > Capacity() - offset) {
    return false;
  }
  std::uint8_t previous[goho::platform::kFlashProgramWordBytes];
  if (!Read(offset, previous, sizeof(previous)) || !IsErased(previous, sizeof(previous))) {
    return false;
  }

  const HAL_StatusTypeDef unlock_status = HAL_FLASH_Unlock();
  if (unlock_status != HAL_OK) return false;
  __HAL_FLASH_CLEAR_FLAG_BANK2(FLASH_FLAG_ALL_ERRORS_BANK2 |
                               FLASH_FLAG_EOP_BANK2);
  const std::uint32_t address =
      static_cast<std::uint32_t>(kUserDataFlashStart + offset);
  const HAL_StatusTypeDef status = HAL_FLASH_Program(
      FLASH_TYPEPROGRAM_FLASHWORD, address,
      static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(aligned_word)));
  const std::uint32_t flash_error = HAL_FLASH_GetError();
  (void)HAL_FLASH_Lock();
  if (status != HAL_OK || flash_error != HAL_FLASH_ERROR_NONE) return false;

  SCB_InvalidateDCache_by_Addr(
      reinterpret_cast<std::uint32_t*>(kUserDataFlashStart + offset),
      static_cast<std::int32_t>(goho::platform::kFlashProgramWordBytes));
  std::uint8_t verify[goho::platform::kFlashProgramWordBytes];
  return Read(offset, verify, sizeof(verify)) &&
      std::memcmp(verify, aligned_word, sizeof(verify)) == 0;
}

bool H743UserDataFlash::EraseSector() noexcept {
  const HAL_StatusTypeDef unlock_status = HAL_FLASH_Unlock();
  if (unlock_status != HAL_OK) return false;
  __HAL_FLASH_CLEAR_FLAG_BANK2(FLASH_FLAG_ALL_ERRORS_BANK2 |
                               FLASH_FLAG_EOP_BANK2);
  FLASH_EraseInitTypeDef erase = {};
  erase.TypeErase = FLASH_TYPEERASE_SECTORS;
  erase.Banks = FLASH_BANK_2;
  erase.Sector = FLASH_SECTOR_7;
  erase.NbSectors = 1U;
  erase.VoltageRange = FLASH_VOLTAGE_RANGE_4;
  std::uint32_t sector_error = 0xFFFFFFFFU;
  const HAL_StatusTypeDef status = HAL_FLASHEx_Erase(&erase, &sector_error);
  const std::uint32_t flash_error = HAL_FLASH_GetError();
  (void)HAL_FLASH_Lock();
  if (status != HAL_OK || flash_error != HAL_FLASH_ERROR_NONE ||
      sector_error != 0xFFFFFFFFU) {
    return false;
  }
  SCB_InvalidateDCache_by_Addr(
      reinterpret_cast<std::uint32_t*>(kUserDataFlashStart),
      static_cast<std::int32_t>(Capacity()));
  std::uint8_t verify[goho::platform::kFlashProgramWordBytes];
  for (std::size_t offset = 0U; offset < Capacity();
       offset += sizeof(verify)) {
    if (!Read(offset, verify, sizeof(verify)) ||
        !IsErased(verify, sizeof(verify))) {
      return false;
    }
  }
  return true;
}

bool H743UserDataService::JournalStartOffset(
    const goho::platform::FlashWordDevice& flash,
    std::size_t* offset) const noexcept {
  if (offset == nullptr) return false;
  LegacyBennuSnapshot snapshot = {};
  const bool scanned = mode_ == H743UserDataStorageMode::kBennuOriginalCompatible
      ? ScanBennuStorageCompatible(flash, &snapshot)
      : ScanLegacyBennuStorage(flash, &snapshot);
  if (!scanned) return false;
  *offset = snapshot.journal_offset;
  return true;
}

goho::platform::UserDataResult H743UserDataService::LoadModule(
    goho::platform::UserDataNamespace module,
    goho::platform::UserDataPayload* payload) const noexcept {
  using namespace goho::platform;
  if (!IsKnownModule(module) || payload == nullptr) {
    return UserDataResult::kInvalidArgument;
  }
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  std::size_t first_entry = 0U;
  if (!JournalStartOffset(*flash, &first_entry)) {
    return UserDataResult::kNoValidRecord;
  }
  JournalUserDataBackend module_backend(
      flash, module, first_entry);
  UserDataStore module_store(&module_backend);
  UserDataPayload module_data = *payload;
  const UserDataResult module_result = module_store.Load(&module_data);
  if (module_result == UserDataResult::kOk) *payload = module_data;

  JournalUserDataBackend shared_backend(
      flash,
      UserDataNamespace::kSharedCalibration, first_entry);
  UserDataStore shared_store(&shared_backend);
  UserDataPayload shared = {};
  const UserDataResult shared_result = shared_store.Load(&shared);
  if (shared_result == UserDataResult::kOk) {
    ApplySharedHardwareCalibration(shared, payload);
  }
  return module_result;
}

goho::platform::UserDataResult H743UserDataService::SaveModule(
    goho::platform::UserDataNamespace module,
    const goho::platform::UserDataPayload& payload) noexcept {
  using namespace goho::platform;
  if (!IsKnownModule(module)) return UserDataResult::kInvalidArgument;
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  std::size_t first_entry = 0U;
  if (!JournalStartOffset(*flash, &first_entry)) {
    return UserDataResult::kWriteFailed;
  }
  JournalUserDataBackend backend(flash, module, first_entry);
  UserDataStore store(&backend);
  return store.Save(payload);
}

goho::platform::UserDataResult H743UserDataService::LoadSharedCalibration(
    goho::platform::UserDataPayload* payload) const noexcept {
  using namespace goho::platform;
  if (payload == nullptr) return UserDataResult::kInvalidArgument;
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  std::size_t first_entry = 0U;
  if (!JournalStartOffset(*flash, &first_entry)) {
    return UserDataResult::kNoValidRecord;
  }
  JournalUserDataBackend backend(
      flash,
      UserDataNamespace::kSharedCalibration, first_entry);
  UserDataStore store(&backend);
  return store.Load(payload);
}

goho::platform::UserDataResult H743UserDataService::SaveSharedCalibration(
    const goho::platform::UserDataPayload& payload) noexcept {
  using namespace goho::platform;
  if (!ValidateUserData(payload)) return UserDataResult::kInvalidArgument;
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  std::size_t first_entry = 0U;
  if (!JournalStartOffset(*flash, &first_entry)) {
    return UserDataResult::kWriteFailed;
  }
  UserDataPayload shared = {};
  SetDefaultUserData(&shared);
  ApplySharedHardwareCalibration(payload, &shared);
  JournalUserDataBackend backend(
      flash, UserDataNamespace::kSharedCalibration, first_entry);
  UserDataStore store(&backend);
  return store.Save(shared);
}

goho::platform::UserDataResult H743UserDataService::GetStorageStatus(
    goho::platform::UserDataNamespace name_space,
    H743UserDataStorageStatus* status) const noexcept {
  using namespace goho::platform;
  if (!IsKnownNamespace(name_space) || status == nullptr) {
    return UserDataResult::kInvalidArgument;
  }
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  std::size_t first_entry = 0U;
  if (!JournalStartOffset(*flash, &first_entry)) {
    return UserDataResult::kNoValidRecord;
  }
  JournalUserDataBackend backend(flash, name_space, first_entry);
  JournalCapacityStatus journal = {};
  if (!backend.GetCapacityStatus(&journal)) {
    return UserDataResult::kWriteFailed;
  }
  status->sector_bytes = flash->Capacity();
  status->journal_start_offset = first_entry;
  status->entry_bytes = JournalUserDataBackend::EntrySize();
  status->total_entries = journal.total_entries;
  status->free_entries = journal.free_entries;
  status->namespace_records = journal.namespace_records;
  status->newest_generation = journal.newest_generation;
  status->has_record = journal.has_record;
  return UserDataResult::kOk;
}

bool H743UserDataService::ReadLegacyBennu(
    LegacyBennuPersistentData* persistent,
    LegacyBennuState* state) const noexcept {
  if (persistent == nullptr || state == nullptr) return false;
  LegacyBennuSnapshot snapshot = {};
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  const bool scanned = mode_ == H743UserDataStorageMode::kBennuOriginalCompatible
      ? ScanBennuStorageCompatible(*flash, &snapshot)
      : ScanLegacyBennuStorage(*flash, &snapshot);
  if (!scanned || !snapshot.legacy_valid ||
      snapshot.persistent_format !=
          LegacyBennuSnapshot::PersistentFormat::kGoho508) {
    return false;
  }
  *persistent = snapshot.persistent;
  if (snapshot.state_valid) *state = snapshot.state;
  return true;
}

bool H743UserDataService::ReadLegacyBennuCompatible(
    LegacyBennuSnapshot* snapshot) const noexcept {
  if (snapshot == nullptr) return false;
  H743UserDataFlash hardware_flash;
  goho::platform::FlashWordDevice* flash = Device(&hardware_flash);
  return ScanBennuStorageCompatible(*flash, snapshot);
}

}  // namespace goho::board::h743
