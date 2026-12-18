#ifndef GOHO_CORE_IDENTITY_FIRMWARE_VERSION_H_
#define GOHO_CORE_IDENTITY_FIRMWARE_VERSION_H_

#ifdef __cplusplus
#include <cstdint>
#endif

#if !defined(GOHO_FIRMWARE_VERSION_MAJOR) || \
    !defined(GOHO_FIRMWARE_VERSION_MINOR) || \
    !defined(GOHO_FIRMWARE_VERSION_PATCH)
#error "Set GOHO firmware major, minor, and patch fields in the target build"
#endif

#if GOHO_FIRMWARE_VERSION_MAJOR < 0 || GOHO_FIRMWARE_VERSION_MAJOR > 9 || \
    GOHO_FIRMWARE_VERSION_MINOR < 0 || GOHO_FIRMWARE_VERSION_MINOR > 9 || \
    GOHO_FIRMWARE_VERSION_PATCH < 0 || GOHO_FIRMWARE_VERSION_PATCH > 9
#error "Each GOHO firmware version field must be one decimal digit (0-9)"
#endif

#define GOHO_VERSION_STRINGIFY_INNER(value) #value
#define GOHO_VERSION_STRINGIFY(value) GOHO_VERSION_STRINGIFY_INNER(value)
#define GOHO_FIRMWARE_VERSION \
  GOHO_VERSION_STRINGIFY(GOHO_FIRMWARE_VERSION_MAJOR) "." \
  GOHO_VERSION_STRINGIFY(GOHO_FIRMWARE_VERSION_MINOR) "." \
  GOHO_VERSION_STRINGIFY(GOHO_FIRMWARE_VERSION_PATCH)

#if defined(GOHO_FIRMWARE_BETA_SUFFIX)
#define GOHO_FIRMWARE_VERSION_LABEL \
  GOHO_FIRMWARE_VERSION GOHO_FIRMWARE_BETA_SUFFIX
#elif defined(GOHO_FIRMWARE_BETA) && defined(GOHO_FIRMWARE_CHANNEL)
#define GOHO_FIRMWARE_VERSION_LABEL \
  GOHO_FIRMWARE_VERSION "-" GOHO_FIRMWARE_BETA "-" GOHO_FIRMWARE_CHANNEL
#elif defined(GOHO_FIRMWARE_BETA)
#define GOHO_FIRMWARE_VERSION_LABEL \
  GOHO_FIRMWARE_VERSION "-" GOHO_FIRMWARE_BETA
#else
#define GOHO_FIRMWARE_VERSION_LABEL GOHO_FIRMWARE_VERSION
#endif

#ifdef __cplusplus
namespace goho {
namespace identity {

struct FirmwareVersion {
  std::uint8_t major;
  std::uint8_t minor;
  std::uint8_t patch;
};

constexpr bool IsValidFirmwareVersion(FirmwareVersion version) noexcept {
  return version.major <= 9U && version.minor <= 9U && version.patch <= 9U;
}

constexpr FirmwareVersion kFirmwareVersion = {
    GOHO_FIRMWARE_VERSION_MAJOR,
    GOHO_FIRMWARE_VERSION_MINOR,
    GOHO_FIRMWARE_VERSION_PATCH};

static_assert(IsValidFirmwareVersion(kFirmwareVersion),
              "GOHO firmware version fields must each be 0-9");

}  // namespace identity
}  // namespace goho
#endif

#endif  // GOHO_CORE_IDENTITY_FIRMWARE_VERSION_H_
