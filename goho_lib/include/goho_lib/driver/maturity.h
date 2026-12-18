#ifndef GOHO_LIB_DRIVER_MATURITY_H_
#define GOHO_LIB_DRIVER_MATURITY_H_

#include <cstddef>
#include <cstdint>

namespace goho::driver {

/**
 * Declares the software maturity of a GOHO-owned driver boundary.
 *
 * Maturity is a release decision, not a claim of hardware verification. A
 * driver can be target-built while remaining below STABLE until its electrical
 * behavior is checked on the intended board.
 */
enum class Maturity : std::uint8_t {
  kExperimental = 0,
  kAlpha,
  kBeta,
  kStable,
};

/** Describes one independent verification dimension for a driver. */
enum class VerificationState : std::uint8_t {
  kNotRun = 0,
  kPass,
  kFail,
  kBlocked,
};

/**
 * Immutable evidence record for one driver.
 *
 * The strings are borrowed documentation metadata. The record owns no memory
 * and is safe to expose from a static manifest.
 */
struct MaturityRecord {
  const char* id;
  const char* source;
  const char* license;
  const char* hardware_scope;
  const char* limitations;
  Maturity maturity;
  bool included_in_default_target;
  VerificationState host_test;
  VerificationState target_build;
  VerificationState hardware_test;
};

/** Returns whether the maturity value is a known enum member. */
inline bool IsKnownMaturity(Maturity maturity) noexcept {
  switch (maturity) {
    case Maturity::kExperimental:
    case Maturity::kAlpha:
    case Maturity::kBeta:
    case Maturity::kStable:
      return true;
  }
  return false;
}

/** Experimental drivers are opt-in and never enter the default target. */
inline bool IsDefaultBuildEligible(Maturity maturity) noexcept {
  return maturity != Maturity::kExperimental;
}

/** Returns a stable diagnostic name for reports and host tests. */
inline const char* MaturityName(Maturity maturity) noexcept {
  switch (maturity) {
    case Maturity::kExperimental:
      return "EXPERIMENTAL";
    case Maturity::kAlpha:
      return "ALPHA";
    case Maturity::kBeta:
      return "BETA";
    case Maturity::kStable:
      return "STABLE";
  }
  return "UNKNOWN";
}

/** Returns a stable diagnostic name for verification reports. */
inline const char* VerificationStateName(VerificationState state) noexcept {
  switch (state) {
    case VerificationState::kNotRun:
      return "NOT_RUN";
    case VerificationState::kPass:
      return "PASS";
    case VerificationState::kFail:
      return "FAIL";
    case VerificationState::kBlocked:
      return "BLOCKED";
  }
  return "UNKNOWN";
}

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_MATURITY_H_
