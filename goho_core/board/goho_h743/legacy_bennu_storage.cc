#include "goho_core/board/goho_h743/user_data_flash.h"

#include <cstring>

namespace goho::board::h743 {
namespace {

constexpr std::uint32_t kLegacyPersistentTag = 0x494C4143U;
constexpr std::uint32_t kLegacyStateTag = 0x54415453U;
constexpr std::size_t kFlashWordBytes =
    goho::platform::kFlashProgramWordBytes;

struct LegacyChunkHeader {
  std::uint32_t tag;
  std::uint16_t size;
  std::uint16_t checksum;
};

constexpr std::size_t AlignToFlashWord(std::size_t size) noexcept {
  return (size + kFlashWordBytes - 1U) & ~(kFlashWordBytes - 1U);
}

std::uint16_t LegacyChecksum(const void* data, std::size_t size) noexcept {
  // The historical STM32H7 toolchain uses unsigned plain char. Spell that out
  // so Host fixtures reproduce the actual persisted checksum on every host.
  const std::uint8_t* bytes = static_cast<const std::uint8_t*>(data);
  std::uint16_t sum = 0U;
  while (size-- != 0U) sum = static_cast<std::uint16_t>(sum + *bytes++);
  return static_cast<std::uint16_t>(sum ^ 0xFFFFU);
}

bool IsErased(const std::uint8_t* bytes, std::size_t size) noexcept {
  for (std::size_t i = 0U; i < size; ++i) {
    if (bytes[i] != 0xFFU) return false;
  }
  return true;
}

bool ReadChunk(const goho::platform::FlashWordDevice& flash,
               std::size_t offset, std::uint32_t expected_tag,
               void* destination, std::size_t expected_size
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
               , LegacyBennuChunkDiagnostics* diagnostics
#endif
               ) noexcept {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (diagnostics != nullptr) {
    *diagnostics = LegacyBennuChunkDiagnostics();
  }
#endif
  LegacyChunkHeader header = {};
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (offset > flash.Capacity() ||
      sizeof(header) + expected_size > flash.Capacity() - offset) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kOutOfRange;
    }
    return false;
  }
  if (!flash.Read(offset, reinterpret_cast<std::uint8_t*>(&header),
                  sizeof(header))) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kHeaderReadFailed;
    }
    return false;
  }
  if (diagnostics != nullptr) {
    diagnostics->header_read = true;
    diagnostics->tag = header.tag;
    diagnostics->size = header.size;
    diagnostics->stored_checksum = header.checksum;
  }
  if (header.tag != expected_tag) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kTagMismatch;
    }
    return false;
  }
  if (header.size != expected_size) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kSizeMismatch;
    }
    return false;
  }
  if (!flash.Read(offset + sizeof(header),
                  static_cast<std::uint8_t*>(destination), expected_size)) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kPayloadReadFailed;
    }
    return false;
  }
  const std::uint16_t computed = LegacyChecksum(destination, expected_size);
  if (diagnostics != nullptr) {
    diagnostics->checksum_computed = true;
    diagnostics->computed_checksum = computed;
  }
  if (computed != header.checksum) {
    if (diagnostics != nullptr) {
      diagnostics->issue = LegacyBennuChunkIssue::kChecksumMismatch;
    }
    return false;
  }
  return true;
#else
  if (offset > flash.Capacity() ||
      sizeof(header) + expected_size > flash.Capacity() - offset ||
      !flash.Read(offset, reinterpret_cast<std::uint8_t*>(&header),
                  sizeof(header)) ||
      header.tag != expected_tag || header.size != expected_size ||
      !flash.Read(offset + sizeof(header),
                  static_cast<std::uint8_t*>(destination), expected_size)) {
    return false;
  }
  return LegacyChecksum(destination, expected_size) == header.checksum;
#endif
}

#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
LegacyBennuScanStage ScanStageForChunkIssue(
    LegacyBennuChunkIssue issue) noexcept {
  switch (issue) {
    case LegacyBennuChunkIssue::kOutOfRange:
      return LegacyBennuScanStage::kLegacyOutOfRange;
    case LegacyBennuChunkIssue::kHeaderReadFailed:
      return LegacyBennuScanStage::kLegacyHeaderReadFailed;
    case LegacyBennuChunkIssue::kTagMismatch:
      return LegacyBennuScanStage::kLegacyTagMismatch;
    case LegacyBennuChunkIssue::kSizeMismatch:
      return LegacyBennuScanStage::kLegacySizeMismatch;
    case LegacyBennuChunkIssue::kPayloadReadFailed:
      return LegacyBennuScanStage::kLegacyPayloadReadFailed;
    case LegacyBennuChunkIssue::kChecksumMismatch:
      return LegacyBennuScanStage::kLegacyChecksumMismatch;
    case LegacyBennuChunkIssue::kNone:
    default:
      return LegacyBennuScanStage::kNotRun;
  }
}
#endif

}  // namespace

namespace {

bool ScanLegacyBennuStorageImpl(
    const goho::platform::FlashWordDevice& flash,
    LegacyBennuSnapshot* snapshot
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    , LegacyBennuScanDiagnostics* diagnostics
#endif
    ) noexcept {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (diagnostics != nullptr) {
    *diagnostics = LegacyBennuScanDiagnostics();
    diagnostics->expected_persistent_size = static_cast<std::uint16_t>(
        sizeof(LegacyBennuPersistentData));
  }
#endif
  if (snapshot == nullptr) {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    if (diagnostics != nullptr) {
      diagnostics->stage = LegacyBennuScanStage::kNullSnapshot;
    }
#endif
    return false;
  }
  *snapshot = LegacyBennuSnapshot();
  snapshot->state = LegacyBennuState();
  snapshot->journal_offset = 0U;

  std::uint32_t first_word = 0xFFFFFFFFU;
  if (!flash.Read(0U, reinterpret_cast<std::uint8_t*>(&first_word),
                  sizeof(first_word))) {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    if (diagnostics != nullptr) {
      diagnostics->stage = LegacyBennuScanStage::kFirstWordReadFailed;
      diagnostics->offset = 0U;
    }
#endif
    return false;
  }
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (diagnostics != nullptr) {
    diagnostics->first_word_read = true;
    diagnostics->first_word = first_word;
  }
#endif
  if (first_word == 0xFFFFFFFFU ||
      first_word == goho::platform::kUserDataJournalMagic) {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    if (diagnostics != nullptr) {
      diagnostics->stage = first_word == 0xFFFFFFFFU
          ? LegacyBennuScanStage::kErasedFirstWord
          : LegacyBennuScanStage::kJournalAtStart;
      diagnostics->scan_success = true;
    }
#endif
    return true;
  }
  if (first_word != kLegacyPersistentTag) {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    if (diagnostics != nullptr) {
      diagnostics->stage = LegacyBennuScanStage::kUnknownFirstWord;
      diagnostics->offset = 0U;
    }
#endif
    return false;
  }
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  LegacyBennuChunkDiagnostics persistent_chunk = {};
  if (!ReadChunk(flash, 0U, kLegacyPersistentTag, &snapshot->persistent,
                 sizeof(snapshot->persistent), &persistent_chunk)) {
    if (diagnostics != nullptr) {
      diagnostics->stage = ScanStageForChunkIssue(persistent_chunk.issue);
      diagnostics->offset = 0U;
      diagnostics->persistent_chunk = persistent_chunk;
    }
    return false;
  }
  if (diagnostics != nullptr) {
    diagnostics->persistent_chunk = persistent_chunk;
  }
#else
  if (!ReadChunk(flash, 0U, kLegacyPersistentTag, &snapshot->persistent,
                 sizeof(snapshot->persistent))) {
    return false;
  }
#endif
  snapshot->legacy_valid = true;
  snapshot->persistent_format =
      LegacyBennuSnapshot::PersistentFormat::kGoho508;

  constexpr std::size_t kPersistentChunkBytes = AlignToFlashWord(
      sizeof(LegacyChunkHeader) + sizeof(LegacyBennuPersistentData));
  constexpr std::size_t kStateChunkBytes = AlignToFlashWord(
      sizeof(LegacyChunkHeader) + sizeof(LegacyBennuState));
  std::size_t cursor = kPersistentChunkBytes;
  while (cursor + kStateChunkBytes <= flash.Capacity()) {
    std::uint8_t first_state_word[kFlashWordBytes];
    if (!flash.Read(cursor, first_state_word, sizeof(first_state_word))) {
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
      if (diagnostics != nullptr) {
        diagnostics->stage = LegacyBennuScanStage::kStateWordReadFailed;
        diagnostics->offset = cursor;
      }
#endif
      return false;
    }
    std::uint32_t tag = 0xFFFFFFFFU;
    std::memcpy(&tag, first_state_word, sizeof(tag));
    if (tag == goho::platform::kUserDataJournalMagic ||
        IsErased(first_state_word, sizeof(first_state_word))) {
      snapshot->journal_offset = cursor;
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
      if (diagnostics != nullptr) {
        diagnostics->stage = tag == goho::platform::kUserDataJournalMagic
            ? LegacyBennuScanStage::kJournalMarker
            : LegacyBennuScanStage::kErasedMarker;
        diagnostics->offset = cursor;
        diagnostics->scan_success = true;
      }
#endif
      return true;
    }
    LegacyBennuState state = {};
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    LegacyBennuChunkDiagnostics state_chunk = {};
    if (ReadChunk(flash, cursor, kLegacyStateTag, &state, sizeof(state),
                  &state_chunk)) {
#else
    if (ReadChunk(flash, cursor, kLegacyStateTag, &state, sizeof(state))) {
#endif
      snapshot->state = state;
      snapshot->state_valid = true;
      cursor += kStateChunkBytes;
      continue;
    }
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
    if (diagnostics != nullptr) {
      ++diagnostics->skipped_state_records;
      diagnostics->last_skipped_state_offset = cursor;
      diagnostics->last_skipped_state_issue = state_chunk.issue;
    }
#endif
    // A failed old state append consumed this physical flash word. Skip it
    // once, then recognize the first GOHO journal marker or erased entry.
    cursor += kStateChunkBytes;
  }
  snapshot->journal_offset = flash.Capacity() -
      (flash.Capacity() % kFlashWordBytes);
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
  if (diagnostics != nullptr) {
    diagnostics->stage = LegacyBennuScanStage::kCapacityEnd;
    diagnostics->offset = snapshot->journal_offset;
    diagnostics->scan_success = true;
  }
#endif
  return true;
}

}  // namespace

bool ScanLegacyBennuStorage(const goho::platform::FlashWordDevice& flash,
                            LegacyBennuSnapshot* snapshot) noexcept {
  return ScanLegacyBennuStorageImpl(flash, snapshot
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
                                    , nullptr
#endif
                                    );
}

#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
bool ScanLegacyBennuStorage(
    const goho::platform::FlashWordDevice& flash,
    LegacyBennuSnapshot* snapshot,
    LegacyBennuScanDiagnostics* diagnostics) noexcept {
  return ScanLegacyBennuStorageImpl(flash, snapshot, diagnostics);
}
#endif

bool ScanBennuStorageCompatible(
    const goho::platform::FlashWordDevice& flash,
    LegacyBennuSnapshot* snapshot) noexcept {
  if (snapshot == nullptr) return false;
  *snapshot = LegacyBennuSnapshot();
  snapshot->state = LegacyBennuState();

  std::uint32_t first_word = 0xFFFFFFFFU;
  if (!flash.Read(0U, reinterpret_cast<std::uint8_t*>(&first_word),
                  sizeof(first_word))) {
    return false;
  }
  if (first_word == 0xFFFFFFFFU ||
      first_word == goho::platform::kUserDataJournalMagic) {
    return true;
  }
  if (first_word != kLegacyPersistentTag) return false;

  LegacyChunkHeader header = {};
  if (!flash.Read(0U, reinterpret_cast<std::uint8_t*>(&header),
                  sizeof(header))) {
    return false;
  }
  if (header.size == sizeof(LegacyBennuPersistentData)) {
    return ScanLegacyBennuStorage(flash, snapshot);
  }
  if (header.size != sizeof(LegacyBennuOriginalPersistentData)) {
    return false;
  }
  if (!ReadChunk(flash, 0U, kLegacyPersistentTag,
                 &snapshot->original_persistent,
                 sizeof(snapshot->original_persistent)
#if defined(GOHO_BENNU_STORAGE_READ_DIAG)
                 , nullptr
#endif
                 )) {
    return false;
  }

  snapshot->legacy_valid = true;
  snapshot->persistent_format =
      LegacyBennuSnapshot::PersistentFormat::kOriginalBeads120;
  constexpr std::size_t kOriginalPersistentChunkBytes = AlignToFlashWord(
      sizeof(LegacyChunkHeader) + sizeof(LegacyBennuOriginalPersistentData));
  constexpr std::size_t kStateChunkBytes = AlignToFlashWord(
      sizeof(LegacyChunkHeader) + sizeof(LegacyBennuState));
  static_assert(sizeof(LegacyChunkHeader) == 8U,
                "Original Beads chunk header must be 8 bytes");
  static_assert(kOriginalPersistentChunkBytes == 128U,
                "Original Beads CALI chunk must align to 128 bytes");
  static_assert(kStateChunkBytes == 32U,
                "Original Beads STAT chunk must align to 32 bytes");

  std::size_t cursor = kOriginalPersistentChunkBytes;
  while (cursor <= flash.Capacity() &&
         kStateChunkBytes <= flash.Capacity() - cursor) {
    std::uint8_t slot[kStateChunkBytes];
    if (!flash.Read(cursor, slot, sizeof(slot))) return false;
    if (IsErased(slot, sizeof(slot))) {
      snapshot->journal_offset = cursor;
      return true;
    }
    std::uint32_t tag = 0U;
    std::memcpy(&tag, slot, sizeof(tag));
    if (tag == goho::platform::kUserDataJournalMagic) {
      snapshot->journal_offset = cursor;
      return true;
    }

    LegacyChunkHeader state_header = {};
    std::memcpy(&state_header, slot, sizeof(state_header));
    if (state_header.tag != kLegacyStateTag ||
        state_header.size != sizeof(LegacyBennuState)) {
      // Unknown or partially written headers do not establish a safe append
      // boundary. Never search past them for a later erased slot.
      return false;
    }
    const std::uint8_t* state_payload = slot + sizeof(state_header);
    if (LegacyChecksum(state_payload, state_header.size) ==
        state_header.checksum) {
      std::memcpy(&snapshot->state, state_payload,
                  sizeof(snapshot->state));
      snapshot->state_valid = true;
    }
    // A recognized STAT with a damaged payload/checksum is consumed and kept
    // intact; continue at the next fixed 32-byte append boundary.
    cursor += kStateChunkBytes;
  }
  snapshot->journal_offset = flash.Capacity() -
      (flash.Capacity() % kFlashWordBytes);
  return true;
}

}  // namespace goho::board::h743
