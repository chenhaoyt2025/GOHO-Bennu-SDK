#ifndef GOHO_MODULES_BENNU_ORIGINAL_CALIBRATION_COMPAT_H_
#define GOHO_MODULES_BENNU_ORIGINAL_CALIBRATION_COMPAT_H_

#include <cmath>

#include "goho_core/board/goho_h743/legacy_bennu_storage_layout.h"
#include "goho_lib/platform/user_data.h"

namespace beads {

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "Legacy Beads CALI storage is little-endian");
#endif

constexpr std::uint8_t kBennuCvCoordinateVersion = 2U;
constexpr float kOriginalBeadsPitchScale = -120.0f;
constexpr float kOriginalBeadsDensityScale = -2.0f;
constexpr float kOriginalBeadsScaleTolerance = 0.1f;

inline bool ConvertOriginalBeadsCalibration(
    const goho::board::h743::LegacyBennuOriginalPersistentData& source,
    goho::platform::UserDataPayload* destination) noexcept {
  if (destination == nullptr) return false;
  goho::platform::UserDataPayload converted = *destination;
  for (std::size_t i = 0U; i < 6U; ++i) {
    const float source_scale = source.calibration[i].scale;
    const float source_offset = source.calibration[i].offset;
    if (!std::isfinite(source_scale) || !std::isfinite(source_offset) ||
        source_scale == 0.0f) {
      return false;
    }
    if (i == 1U || i == 2U) {
      const float expected = i == 1U ? kOriginalBeadsDensityScale
                                     : kOriginalBeadsPitchScale;
      if (std::fabs((source_scale - expected) / expected) >
          kOriginalBeadsScaleTolerance) {
        return false;
      }
      const double target_low = i == 1U ? 0.2 : 12.0;
      const double target_high = i == 1U ? 0.6 : 36.0;
      const double minimum_offset = target_high;
      const double maximum_offset = target_low +
          std::fabs(static_cast<double>(source_scale));
      if (source_offset < minimum_offset - 1.0e-5 ||
          source_offset > maximum_offset + 1.0e-5) {
        return false;
      }
    } else {
      const float expected = i == 0U ? -2.0f : -3.2f;
      if (source_scale != expected || source_offset < 0.0f ||
          source_offset > -source_scale) {
        return false;
      }
    }

    goho::platform::CalibrationProfile& profile = converted.cv_input[i];
    const double hardware_scale = profile.hardware.scale;
    const double hardware_offset = profile.hardware.offset;
    if (!std::isfinite(hardware_scale) || hardware_scale == 0.0 ||
        !std::isfinite(hardware_offset)) {
      return false;
    }
    const double runtime_scale =
        -static_cast<double>(source_scale) / hardware_scale;
    const double runtime_offset = static_cast<double>(source_scale) +
        static_cast<double>(source_offset) +
        static_cast<double>(source_scale) * hardware_offset /
            hardware_scale;
    const float converted_scale = static_cast<float>(runtime_scale);
    const float converted_offset = static_cast<float>(runtime_offset);
    if (!std::isfinite(runtime_scale) || !std::isfinite(runtime_offset) ||
        !std::isfinite(converted_scale) || !std::isfinite(converted_offset) ||
        converted_scale == 0.0f) {
      return false;
    }
    profile.runtime.scale = converted_scale;
    profile.runtime.offset = converted_offset;
    profile.valid = 1U;
  }
  converted.module_extension[0] = kBennuCvCoordinateVersion;
  if (!goho::platform::ValidateUserData(converted)) return false;
  *destination = converted;
  return true;
}

}  // namespace beads

#endif  // GOHO_MODULES_BENNU_ORIGINAL_CALIBRATION_COMPAT_H_
