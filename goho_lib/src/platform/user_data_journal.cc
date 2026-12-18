#include "goho_lib/platform/user_data_journal.h"

#include <cstring>

namespace goho::platform {
namespace {

constexpr std::uint32_t kCommitMagic = 0x434F4D54U;
constexpr std::size_t kHeaderBytes = kFlashProgramWordBytes;
constexpr std::size_t kRecordBytes =
    ((sizeof(UserDataRecord) + kFlashProgramWordBytes - 1U) /
     kFlashProgramWordBytes) * kFlashProgramWordBytes;

struct JournalHeaderFields {
  std::uint32_t magic;
  std::uint16_t format;
  std::uint8_t name_space;
  std::uint8_t slot;
  std::uint32_t generation;
  std::uint32_t record_size;
  std::uint32_t record_crc;
  std::uint32_t header_crc;
  std::uint32_t reserved[2];
};

struct JournalCommitFields {
  std::uint32_t magic;
  std::uint32_t generation;
  std::uint32_t record_crc;
  std::uint8_t name_space;
  std::uint8_t slot;
  std::uint8_t reserved[18];
};

static_assert(sizeof(JournalHeaderFields) == kHeaderBytes,
              "Journal header must be one H743 flash word");
static_assert(sizeof(JournalCommitFields) == kFlashProgramWordBytes,
              "Journal commit marker must be one H743 flash word");

std::uint32_t Crc32(const std::uint8_t* bytes, std::size_t size) noexcept {
  std::uint32_t crc = 0xFFFFFFFFU;
  for (std::size_t i = 0U; i < size; ++i) {
    crc ^= bytes[i];
    for (std::uint8_t bit = 0U; bit < 8U; ++bit) {
      const std::uint32_t mask = -(crc & 1U);
      crc = (crc >> 1U) ^ (0xEDB88320U & mask);
    }
  }
  return ~crc;
}

bool IsErased(const std::uint8_t* bytes, std::size_t size) noexcept {
  for (std::size_t i = 0U; i < size; ++i) {
    if (bytes[i] != 0xFFU) return false;
  }
  return true;
}

bool IsNewer(std::uint32_t candidate, std::uint32_t current) noexcept {
  return static_cast<std::int32_t>(candidate - current) > 0;
}

}  // namespace

JournalUserDataBackend::JournalUserDataBackend(
    FlashWordDevice* device, UserDataNamespace name_space,
    std::size_t first_entry_offset) noexcept
    : device_(device),
      name_space_(name_space),
      first_entry_offset_(first_entry_offset),
      storage_full_(false) { }

bool JournalUserDataBackend::ReadEntry(
    std::size_t offset, std::uint8_t* name_space, std::uint8_t* slot,
    UserDataRecord* record) const noexcept {
  if (device_ == nullptr || name_space == nullptr || slot == nullptr ||
      record == nullptr || offset > device_->Capacity() ||
      EntrySize() > device_->Capacity() - offset) {
    return false;
  }

  alignas(kFlashProgramWordBytes) std::uint8_t header_word[kHeaderBytes];
  alignas(kFlashProgramWordBytes) std::uint8_t record_words[kRecordBytes];
  alignas(kFlashProgramWordBytes) std::uint8_t commit_word[kFlashProgramWordBytes];
  if (!device_->Read(offset, header_word, sizeof(header_word))) return false;
  if (IsErased(header_word, sizeof(header_word))) return false;

  JournalHeaderFields header = {};
  std::memcpy(&header, header_word, sizeof(header));
  if (header.magic != kUserDataJournalMagic ||
      header.format != kUserDataJournalFormat ||
      header.record_size != sizeof(UserDataRecord) ||
      header.header_crc != Crc32(header_word,
          offsetof(JournalHeaderFields, header_crc))) {
    return false;
  }

  const std::size_t record_offset = offset + kHeaderBytes;
  const std::size_t commit_offset = record_offset + kRecordBytes;
  if (!device_->Read(record_offset, record_words, sizeof(record_words)) ||
      !device_->Read(commit_offset, commit_word, sizeof(commit_word))) {
    return false;
  }
  JournalCommitFields commit = {};
  std::memcpy(&commit, commit_word, sizeof(commit));
  if (commit.magic != kCommitMagic ||
      commit.generation != header.generation ||
      commit.record_crc != header.record_crc ||
      commit.name_space != header.name_space || commit.slot != header.slot) {
    return false;
  }

  UserDataRecord candidate = {};
  std::memcpy(&candidate, record_words, sizeof(candidate));
  if (candidate.generation != header.generation ||
      candidate.crc32 != header.record_crc ||
      !ValidateUserDataRecord(candidate)) {
    return false;
  }
  *name_space = header.name_space;
  *slot = header.slot;
  *record = candidate;
  return true;
}

bool JournalUserDataBackend::ReadSlot(
    std::uint8_t requested_slot, UserDataRecord* record) const noexcept {
  if (device_ == nullptr || record == nullptr || requested_slot > 1U ||
      first_entry_offset_ % kFlashProgramWordBytes != 0U ||
      first_entry_offset_ > device_->Capacity()) {
    return false;
  }
  bool found = false;
  UserDataRecord newest = {};
  std::uint8_t* ignored_namespace = nullptr;
  (void)ignored_namespace;
  for (std::size_t offset = first_entry_offset_;
       EntrySize() <= device_->Capacity() - offset;
       offset += EntrySize()) {
    std::uint8_t entry_namespace = 0U;
    std::uint8_t entry_slot = 0U;
    UserDataRecord candidate = {};
    if (!ReadEntry(offset, &entry_namespace, &entry_slot, &candidate) ||
        entry_namespace != static_cast<std::uint8_t>(name_space_) ||
        entry_slot != requested_slot) {
      continue;
    }
    if (!found || IsNewer(candidate.generation, newest.generation)) {
      newest = candidate;
      found = true;
    }
  }
  if (found) *record = newest;
  return found;
}

bool JournalUserDataBackend::FindFreeEntry(
    std::size_t* free_offset, bool* storage_full) const noexcept {
  if (storage_full != nullptr) *storage_full = false;
  if (device_ == nullptr || free_offset == nullptr || storage_full == nullptr ||
      first_entry_offset_ % kFlashProgramWordBytes != 0U ||
      first_entry_offset_ > device_->Capacity()) {
    return false;
  }
  alignas(kFlashProgramWordBytes) std::uint8_t entry[EntrySize()];
  for (std::size_t offset = first_entry_offset_;
       EntrySize() <= device_->Capacity() - offset;
       offset += EntrySize()) {
    if (!device_->Read(offset, entry, sizeof(entry))) return false;
    if (IsErased(entry, sizeof(entry))) {
      *free_offset = offset;
      return true;
    }
  }
  *storage_full = true;
  return false;
}

bool JournalUserDataBackend::GetCapacityStatus(
    JournalCapacityStatus* status) const noexcept {
  if (device_ == nullptr || status == nullptr ||
      first_entry_offset_ % kFlashProgramWordBytes != 0U ||
      first_entry_offset_ > device_->Capacity()) {
    return false;
  }
  JournalCapacityStatus result = {};
  result.total_entries =
      (device_->Capacity() - first_entry_offset_) / EntrySize();
  alignas(kFlashProgramWordBytes) std::uint8_t entry[EntrySize()];
  for (std::size_t offset = first_entry_offset_;
       EntrySize() <= device_->Capacity() - offset;
       offset += EntrySize()) {
    if (!device_->Read(offset, entry, sizeof(entry))) return false;
    if (IsErased(entry, sizeof(entry))) {
      ++result.free_entries;
      continue;
    }
    std::uint8_t entry_namespace = 0U;
    std::uint8_t entry_slot = 0U;
    UserDataRecord record = {};
    if (ReadEntry(offset, &entry_namespace, &entry_slot, &record) &&
        entry_namespace == static_cast<std::uint8_t>(name_space_)) {
      ++result.namespace_records;
      if (!result.has_record || IsNewer(record.generation,
                                        result.newest_generation)) {
        result.newest_generation = record.generation;
        result.has_record = true;
      }
    }
  }
  *status = result;
  return true;
}

bool JournalUserDataBackend::WriteSlot(
    std::uint8_t slot, const UserDataRecord& record) noexcept {
  storage_full_ = false;
  if (device_ == nullptr || slot > 1U || !ValidateUserDataRecord(record)) {
    return false;
  }
  std::size_t offset = 0U;
  if (!FindFreeEntry(&offset, &storage_full_)) {
    return false;
  }

  alignas(kFlashProgramWordBytes) std::uint8_t header_word[kHeaderBytes];
  alignas(kFlashProgramWordBytes) std::uint8_t record_words[kRecordBytes];
  alignas(kFlashProgramWordBytes) std::uint8_t commit_word[kFlashProgramWordBytes];
  std::memset(header_word, 0xFF, sizeof(header_word));
  std::memset(record_words, 0xFF, sizeof(record_words));
  std::memset(commit_word, 0xFF, sizeof(commit_word));

  JournalHeaderFields header = {};
  header.magic = kUserDataJournalMagic;
  header.format = kUserDataJournalFormat;
  header.name_space = static_cast<std::uint8_t>(name_space_);
  header.slot = slot;
  header.generation = record.generation;
  header.record_size = sizeof(UserDataRecord);
  header.record_crc = record.crc32;
  header.header_crc = Crc32(reinterpret_cast<const std::uint8_t*>(&header),
      offsetof(JournalHeaderFields, header_crc));
  std::memcpy(header_word, &header, sizeof(header));
  std::memcpy(record_words, &record, sizeof(record));

  JournalCommitFields commit = {};
  commit.magic = kCommitMagic;
  commit.generation = record.generation;
  commit.record_crc = record.crc32;
  commit.name_space = static_cast<std::uint8_t>(name_space_);
  commit.slot = slot;
  std::memcpy(commit_word, &commit, sizeof(commit));

  if (!device_->ProgramWord(offset, header_word)) return false;
  for (std::size_t word = 0U; word < kRecordBytes / kFlashProgramWordBytes;
       ++word) {
    if (!device_->ProgramWord(offset + kHeaderBytes +
                                  word * kFlashProgramWordBytes,
                              record_words + word * kFlashProgramWordBytes)) {
      return false;
    }
  }
  return device_->ProgramWord(offset + kHeaderBytes + kRecordBytes,
                              commit_word);
}

void ApplySharedHardwareCalibration(const UserDataPayload& shared,
                                    UserDataPayload* module) noexcept {
  if (module == nullptr || !ValidateUserData(shared)) return;
  for (std::size_t i = 0U; i < kMaxCvInputChannels; ++i) {
    module->cv_input[i].hardware = shared.cv_input[i].hardware;
  }
  for (std::size_t i = 0U; i < kMaxCvOutputChannels; ++i) {
    module->cv_output[i].hardware = shared.cv_output[i].hardware;
  }
  module->pitch_input.hardware = shared.pitch_input.hardware;
  module->pitch_output.hardware = shared.pitch_output.hardware;
}

}  // namespace goho::platform
