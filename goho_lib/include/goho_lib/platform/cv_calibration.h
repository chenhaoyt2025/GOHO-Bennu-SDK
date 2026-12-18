#ifndef GOHO_LIB_PLATFORM_CV_CALIBRATION_H_
#define GOHO_LIB_PLATFORM_CV_CALIBRATION_H_

#include <cstddef>
#include <cstdint>

namespace goho::platform {

/** A two-point affine transfer function: physical = raw * scale + offset. */
struct CalibrationPair {
  constexpr CalibrationPair() : scale(1.0f), offset(0.0f) { }
  constexpr CalibrationPair(float scale_value, float offset_value)
      : scale(scale_value), offset(offset_value) { }

  float scale;
  float offset;
};

enum class CalibrationDomain : std::uint8_t {
  kLinearCv = 0,
  kPitchInput,
  kPitchOutput,
};

/** Hardware and user calibration are stored separately and composed in order.
 * `valid` is non-zero only when both pairs are finite and non-zero-gain. */
struct CalibrationProfile {
  CalibrationPair hardware;
  CalibrationPair runtime;
  CalibrationDomain domain = CalibrationDomain::kLinearCv;
  std::uint8_t valid = 1U;
  std::uint8_t reserved[2] = {0U, 0U};
};

struct CalibrationPoint {
  constexpr CalibrationPoint() : raw(0.0f), physical(0.0f) { }
  constexpr CalibrationPoint(float raw_value, float physical_value)
      : raw(raw_value), physical(physical_value) { }

  float raw;
  float physical;
};

/** Fits an affine transfer from two distinct raw/physical measurements. */
bool FitCalibration(const CalibrationPoint& first,
                    const CalibrationPoint& second,
                    CalibrationPair* result) noexcept;

/** Rejects NaN, infinity, zero gain, and non-finite calibration values. */
bool IsValidCalibrationPair(const CalibrationPair& pair) noexcept;
bool IsValidCalibrationProfile(const CalibrationProfile& profile) noexcept;

/** Applies hardware calibration followed by runtime/user calibration. */
float ApplyInputCalibration(const CalibrationProfile& profile,
                            float raw_value) noexcept;

/**
 * Converts a desired physical output to the converter-domain value.
 * Output calibration is inverted because the stored transfer describes the
 * measured physical result produced by a converter command.
 */
bool CompensateOutputCalibration(const CalibrationProfile& profile,
                                 float desired_physical,
                                 float* converter_value) noexcept;

/** 1 V/octave pitch conversions. Values are semitones relative to 0 V. */
float VoltsToSemitones(float volts) noexcept;
float SemitonesToVolts(float semitones) noexcept;

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_CV_CALIBRATION_H_
