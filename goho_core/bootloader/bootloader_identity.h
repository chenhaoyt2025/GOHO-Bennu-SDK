#ifndef GOHO_CORE_BOOTLOADER_BOOTLOADER_IDENTITY_H_
#define GOHO_CORE_BOOTLOADER_BOOTLOADER_IDENTITY_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace goho {
namespace bootloader {

constexpr std::uint32_t kMetadataAddress = 0x0801FFE0UL;
constexpr std::uint32_t kMetadataMagic = 0x4F484F47UL;  // "GOHO" in LE.
constexpr std::uint8_t kMetadataFormatVersion = 1U;
constexpr std::uint8_t kMinBootloaderId = 1U;
constexpr std::uint8_t kMaxBootloaderId = 4U;
constexpr std::uint8_t kMaxVersionComponent = 9U;
constexpr std::uint8_t kMetadataBytes = 32U;
constexpr char kReadmeFatShortName[] = "README  TXT";

/** Fixed on-flash identity record shared by the bootloader and applications. */
struct BootloaderMetadata {
  std::uint32_t magic;
  std::uint8_t format_version;
  std::uint8_t bootloader_id;
  std::uint16_t capacity_kib;
  std::uint8_t version_major;
  std::uint8_t version_minor;
  std::uint8_t version_patch;
  std::uint8_t reserved[17];
  std::uint32_t crc32;
};

static_assert(sizeof(BootloaderMetadata) == kMetadataBytes,
              "Bootloader identity must occupy exactly one H743 flash word");
static_assert(offsetof(BootloaderMetadata, capacity_kib) == 6U,
              "Bootloader metadata field offset changed");
static_assert(offsetof(BootloaderMetadata, version_major) == 8U,
              "Bootloader metadata field offset changed");
static_assert(offsetof(BootloaderMetadata, reserved) == 11U,
              "Bootloader metadata field offset changed");
static_assert(offsetof(BootloaderMetadata, crc32) == 28U,
              "Bootloader metadata CRC must cover the first 28 bytes");
static_assert((kMetadataAddress % kMetadataBytes) == 0U,
              "Bootloader metadata address must be flash-word aligned");

enum BootloaderMetadataStatus : std::uint8_t {
  kValidBootloader = 0U,
  UNKNOWN_BOOTLOADER = 1U,
};

constexpr bool IsValidVersionComponent(std::uint8_t value) noexcept {
  return value <= kMaxVersionComponent;
}

constexpr bool IsValidBootloaderIdCapacity(std::uint8_t id,
                                           std::uint16_t capacity_kib) noexcept {
  return (id == 1U || id == 2U) ? capacity_kib == 768U
                                : ((id == 3U || id == 4U) &&
                                   capacity_kib == 512U);
}

constexpr std::uint32_t Crc32Bits(std::uint32_t crc,
                                  std::uint8_t remaining) noexcept {
  return remaining == 0U
             ? crc
             : Crc32Bits((crc >> 1U) ^
                             ((crc & 1U) != 0U ? 0xEDB88320UL : 0U),
                         static_cast<std::uint8_t>(remaining - 1U));
}

constexpr std::uint32_t Crc32Byte(std::uint32_t crc,
                                  std::uint8_t value) noexcept {
  return Crc32Bits(crc ^ value, 8U);
}

constexpr std::uint32_t Crc32ZeroBytes(std::uint32_t crc,
                                       std::uint8_t count) noexcept {
  return count == 0U ? crc
                     : Crc32ZeroBytes(Crc32Byte(crc, 0U),
                                      static_cast<std::uint8_t>(count - 1U));
}

constexpr std::uint32_t Crc32U32LittleEndian(std::uint32_t crc,
                                             std::uint32_t value) noexcept {
  return Crc32Byte(
      Crc32Byte(Crc32Byte(Crc32Byte(crc,
                                    static_cast<std::uint8_t>(value)),
                                  static_cast<std::uint8_t>(value >> 8U)),
                        static_cast<std::uint8_t>(value >> 16U)),
                   static_cast<std::uint8_t>(value >> 24U));
}

constexpr std::uint32_t BuildMetadataCrc(std::uint8_t id,
                                         std::uint16_t capacity_kib,
                                         std::uint8_t major,
                                         std::uint8_t minor,
                                         std::uint8_t patch) noexcept {
  return Crc32ZeroBytes(
             Crc32Byte(
                 Crc32Byte(
                     Crc32Byte(
                         Crc32Byte(
                             Crc32Byte(
                                 Crc32Byte(
                                     Crc32Byte(
                                         Crc32Byte(
                                             Crc32U32LittleEndian(
                                                 0xFFFFFFFFUL,
                                                 kMetadataMagic),
                                             kMetadataFormatVersion),
                                         id),
                                     static_cast<std::uint8_t>(capacity_kib)),
                                 static_cast<std::uint8_t>(capacity_kib >> 8U)),
                             major),
                         minor),
                     patch),
                 0U),
             16U) ^
         0xFFFFFFFFUL;
}

inline std::uint32_t ComputeMetadataCrc(
    const BootloaderMetadata& metadata) noexcept {
  std::uint32_t crc = 0xFFFFFFFFUL;
  const std::uint8_t prefix[] = {
      static_cast<std::uint8_t>(metadata.magic),
      static_cast<std::uint8_t>(metadata.magic >> 8U),
      static_cast<std::uint8_t>(metadata.magic >> 16U),
      static_cast<std::uint8_t>(metadata.magic >> 24U),
      metadata.format_version,
      metadata.bootloader_id,
      static_cast<std::uint8_t>(metadata.capacity_kib),
      static_cast<std::uint8_t>(metadata.capacity_kib >> 8U),
      metadata.version_major,
      metadata.version_minor,
      metadata.version_patch};
  for (std::size_t i = 0U; i < sizeof(prefix); ++i) {
    crc = Crc32Bits(crc ^ prefix[i], 8U);
  }
  for (std::size_t i = 0U; i < sizeof(metadata.reserved); ++i) {
    crc = Crc32Bits(crc ^ metadata.reserved[i], 8U);
  }
  return crc ^ 0xFFFFFFFFUL;
}

inline bool ValidateMetadata(const BootloaderMetadata& metadata) noexcept {
  if (metadata.magic != kMetadataMagic ||
      metadata.format_version != kMetadataFormatVersion ||
      metadata.bootloader_id < kMinBootloaderId ||
      metadata.bootloader_id > kMaxBootloaderId ||
      !IsValidBootloaderIdCapacity(metadata.bootloader_id,
                                   metadata.capacity_kib) ||
      !IsValidVersionComponent(metadata.version_major) ||
      !IsValidVersionComponent(metadata.version_minor) ||
      !IsValidVersionComponent(metadata.version_patch)) {
    return false;
  }
  for (std::size_t i = 0U; i < sizeof(metadata.reserved); ++i) {
    if (metadata.reserved[i] != 0U) {
      return false;
    }
  }
  return ComputeMetadataCrc(metadata) == metadata.crc32;
}

inline BootloaderMetadataStatus ReadBootloaderMetadata(
    BootloaderMetadata* result) noexcept {
  if (result == nullptr) {
    return UNKNOWN_BOOTLOADER;
  }
  const volatile std::uint8_t* source =
      reinterpret_cast<const volatile std::uint8_t*>(kMetadataAddress);
  std::uint8_t* destination = reinterpret_cast<std::uint8_t*>(result);
  for (std::size_t i = 0U; i < sizeof(*result); ++i) {
    destination[i] = source[i];
  }
  return ValidateMetadata(*result) ? kValidBootloader : UNKNOWN_BOOTLOADER;
}

inline const char* BootloaderName(std::uint8_t id) noexcept {
  switch (id) {
    case 1U: return "GOHO bootloader";
    case 2U: return "GOHO bootloader EX";
    case 3U: return "GOHO 512 bootloader";
    case 4U: return "GOHO 512 EX bootloader";
    default: return nullptr;
  }
}

/** Formats the stable ASCII identity line shown as the first README.TXT line. */
inline int FormatReadmeIdentityLine(const BootloaderMetadata& metadata,
                                    char* output,
                                    std::size_t capacity) noexcept {
  const char* name = BootloaderName(metadata.bootloader_id);
  if (output == nullptr || capacity == 0U || name == nullptr ||
      !ValidateMetadata(metadata)) {
    return -1;
  }
  return std::snprintf(
      output, capacity,
      "GOHO_BOOTLOADER|id=%u|name=%s|capacity_kib=%u|version=%u.%u.%u",
      static_cast<unsigned>(metadata.bootloader_id), name,
      static_cast<unsigned>(metadata.capacity_kib),
      static_cast<unsigned>(metadata.version_major),
      static_cast<unsigned>(metadata.version_minor),
      static_cast<unsigned>(metadata.version_patch));
}

}  // namespace bootloader
}  // namespace goho

#endif  // GOHO_CORE_BOOTLOADER_BOOTLOADER_IDENTITY_H_
