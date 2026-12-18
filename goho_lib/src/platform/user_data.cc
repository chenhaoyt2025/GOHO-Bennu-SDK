#include "goho_lib/platform/user_data.h"

#include <cmath>
#include <cstring>

namespace goho::platform {
namespace {

constexpr std::uint32_t kCrc32Polynomial = 0xEDB88320U;

std::uint32_t Crc32(const std::uint8_t* bytes, std::size_t size) noexcept {
  std::uint32_t crc = 0xFFFFFFFFU;
  for (std::size_t i = 0; i < size; ++i) {
    crc ^= bytes[i];
    for (std::uint8_t bit = 0U; bit < 8U; ++bit) {
      const std::uint32_t mask = -(crc & 1U);
      crc = (crc >> 1U) ^ (kCrc32Polynomial & mask);
    }
  }
  return ~crc;
}

bool ValidateProfileArray(const CalibrationProfile* profiles,
                          std::size_t count) noexcept {
  for (std::size_t i = 0; i < count; ++i) {
    if (!IsValidCalibrationProfile(profiles[i])) {
      return false;
    }
  }
  return true;
}

bool SamePair(const CalibrationPair& left,
              const CalibrationPair& right) noexcept {
  return left.scale == right.scale && left.offset == right.offset;
}

bool SameProfile(const CalibrationProfile& left,
                 const CalibrationProfile& right) noexcept {
  return SamePair(left.hardware, right.hardware) &&
      SamePair(left.runtime, right.runtime) &&
      left.domain == right.domain && left.valid == right.valid &&
      left.reserved[0] == right.reserved[0] &&
      left.reserved[1] == right.reserved[1];
}

bool SamePayload(const UserDataPayload& left,
                 const UserDataPayload& right) noexcept {
  if (left.schema_version != right.schema_version ||
      left.led.mode != right.led.mode ||
      std::memcmp(left.led.brightness, right.led.brightness,
                  sizeof(left.led.brightness)) != 0 ||
      std::memcmp(left.led.reserved, right.led.reserved,
                  sizeof(left.led.reserved)) != 0 ||
      std::memcmp(left.module_extension, right.module_extension,
                  sizeof(left.module_extension)) != 0 ||
      !SameProfile(left.pitch_input, right.pitch_input) ||
      !SameProfile(left.pitch_output, right.pitch_output)) {
    return false;
  }
  for (std::size_t i = 0U; i < kMaxCvInputChannels; ++i) {
    if (!SameProfile(left.cv_input[i], right.cv_input[i])) return false;
  }
  for (std::size_t i = 0U; i < kMaxCvOutputChannels; ++i) {
    if (!SameProfile(left.cv_output[i], right.cv_output[i])) return false;
  }
  return true;
}

}  // namespace

void SetDefaultUserData(UserDataPayload* payload) noexcept {
  if (payload == nullptr) {
    return;
  }
  *payload = UserDataPayload();
  payload->schema_version = kUserDataSchemaVersion;
  payload->generation = 0U;
  payload->led.mode = 0U;
  for (std::size_t i = 0; i < kUserLedCount; ++i) {
    payload->led.brightness[i] = 0U;
  }
  for (std::size_t i = 0; i < kMaxCvInputChannels; ++i) {
    payload->cv_input[i].hardware = {1.0f, 0.0f};
    payload->cv_input[i].runtime = {1.0f, 0.0f};
    payload->cv_input[i].domain = CalibrationDomain::kLinearCv;
    payload->cv_input[i].valid = 1U;
  }
  for (std::size_t i = 0; i < kMaxCvOutputChannels; ++i) {
    payload->cv_output[i].hardware = {1.0f, 0.0f};
    payload->cv_output[i].runtime = {1.0f, 0.0f};
    payload->cv_output[i].domain = CalibrationDomain::kLinearCv;
    payload->cv_output[i].valid = 1U;
  }
  payload->pitch_input.hardware = {1.0f, 0.0f};
  payload->pitch_input.runtime = {1.0f, 0.0f};
  payload->pitch_input.domain = CalibrationDomain::kPitchInput;
  payload->pitch_input.valid = 1U;
  payload->pitch_output.hardware = {1.0f, 0.0f};
  payload->pitch_output.runtime = {1.0f, 0.0f};
  payload->pitch_output.domain = CalibrationDomain::kPitchOutput;
  payload->pitch_output.valid = 1U;
}

bool ValidateUserData(const UserDataPayload& payload) noexcept {
  return payload.schema_version == kUserDataSchemaVersion &&
         ValidateProfileArray(payload.cv_input, kMaxCvInputChannels) &&
         ValidateProfileArray(payload.cv_output, kMaxCvOutputChannels) &&
         IsValidCalibrationProfile(payload.pitch_input) &&
         IsValidCalibrationProfile(payload.pitch_output);
}

std::uint32_t ComputeUserDataCrc32(const UserDataRecord& record) noexcept {
  return Crc32(reinterpret_cast<const std::uint8_t*>(&record),
               offsetof(UserDataRecord, crc32));
}

void BuildUserDataRecord(const UserDataPayload& payload,
                         std::uint32_t generation,
                         UserDataRecord* record) noexcept {
  if (record == nullptr) {
    return;
  }
  *record = UserDataRecord();
  record->magic = kUserDataMagic;
  record->schema_version = kUserDataSchemaVersion;
  record->generation = generation;
  record->payload = payload;
  record->payload.schema_version = kUserDataSchemaVersion;
  record->payload.generation = generation;
  record->crc32 = ComputeUserDataCrc32(*record);
}

bool ValidateUserDataRecord(const UserDataRecord& record) noexcept {
  return record.magic == kUserDataMagic &&
         record.schema_version == kUserDataSchemaVersion &&
         record.payload.schema_version == kUserDataSchemaVersion &&
         record.payload.generation == record.generation &&
         ValidateUserData(record.payload) &&
         ComputeUserDataCrc32(record) == record.crc32;
}

bool UserDataStore::SelectNewest(UserDataRecord* record,
                                 std::uint8_t* slot) const noexcept {
  if (backend_ == nullptr || record == nullptr || slot == nullptr) {
    return false;
  }
  UserDataRecord candidates[2] = {};
  const bool valid0 = backend_->ReadSlot(0U, &candidates[0]) &&
                      ValidateUserDataRecord(candidates[0]);
  const bool valid1 = backend_->ReadSlot(1U, &candidates[1]) &&
                      ValidateUserDataRecord(candidates[1]);
  if (!valid0 && !valid1) {
    return false;
  }
  const bool slot1_is_newer = valid1 && (!valid0 ||
      static_cast<std::int32_t>(candidates[1].generation -
                                candidates[0].generation) > 0);
  if (slot1_is_newer) {
    *record = candidates[1];
    *slot = 1U;
  } else {
    *record = candidates[0];
    *slot = 0U;
  }
  return true;
}

UserDataResult UserDataStore::Load(UserDataPayload* payload) const noexcept {
  if (payload == nullptr) {
    return UserDataResult::kInvalidArgument;
  }
  UserDataRecord record = {};
  std::uint8_t slot = 0U;
  if (!SelectNewest(&record, &slot)) {
    SetDefaultUserData(payload);
    return UserDataResult::kDefaultsLoaded;
  }
  (void)slot;
  *payload = record.payload;
  return UserDataResult::kOk;
}

UserDataResult UserDataStore::Save(const UserDataPayload& payload) noexcept {
  if (backend_ == nullptr || !ValidateUserData(payload)) {
    return UserDataResult::kInvalidArgument;
  }
  UserDataRecord current = {};
  std::uint8_t current_slot = 0U;
  const bool has_current = SelectNewest(&current, &current_slot);
  if (has_current && SamePayload(payload, current.payload)) {
    return UserDataResult::kOk;
  }
  const std::uint8_t destination = has_current ? static_cast<std::uint8_t>(1U - current_slot) : 0U;
  const std::uint32_t generation = has_current ? current.generation + 1U : 1U;
  UserDataRecord next = {};
  BuildUserDataRecord(payload, generation, &next);
  if (!backend_->WriteSlot(destination, next)) {
    return backend_->StorageFull() ? UserDataResult::kStorageFull
                                   : UserDataResult::kWriteFailed;
  }
  UserDataRecord verify = {};
  if (!backend_->ReadSlot(destination, &verify) ||
      !ValidateUserDataRecord(verify) || verify.generation != generation) {
    return UserDataResult::kWriteFailed;
  }
  return UserDataResult::kOk;
}

UserDataResult UserDataStore::Reset(UserDataPayload* payload) noexcept {
  if (payload == nullptr) {
    return UserDataResult::kInvalidArgument;
  }
  SetDefaultUserData(payload);
  return Save(*payload);
}

}  // namespace goho::platform
