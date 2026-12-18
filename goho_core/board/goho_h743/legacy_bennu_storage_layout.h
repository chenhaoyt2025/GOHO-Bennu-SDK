#ifndef GOHO_CORE_BOARD_GOHO_H743_LEGACY_BENNU_STORAGE_LAYOUT_H_
#define GOHO_CORE_BOARD_GOHO_H743_LEGACY_BENNU_STORAGE_LAYOUT_H_

#include <cstdint>
#include <limits>

#include "goho_lib/platform/user_data.h"

namespace goho::board::h743 {

/** Exact GOHO Bennu payload shape used by the former stmlib ChunkStorage. */
struct LegacyBennuPersistentData {
  goho::platform::UserDataPayload user_data;
  std::uint8_t padding[64];
  enum { tag = 0x494C4143 };
};

/** Exact 120-byte CALI payload used by the original Mutable Instruments Beads. */
struct LegacyBennuOriginalCalibration {
  float scale;
  float offset;
};

struct LegacyBennuOriginalPersistentData {
  LegacyBennuOriginalCalibration calibration[6];
  std::uint8_t padding[72];
  enum { tag = 0x494C4143 };
};

/** Exact GOHO Bennu state shape used by the former stmlib ChunkStorage. */
struct LegacyBennuState {
  std::uint8_t media;
  std::uint8_t assignable_cv_destination;
  std::uint8_t assignable_cv_amount[3];
  std::uint8_t gain;
  std::uint8_t gate_output_mode;
  std::uint8_t frozen;
  std::uint8_t disable_autosave;
  std::uint8_t monophonic_mode;
  std::uint8_t padding[14];
  enum { tag = 0x54415453 };
};

static_assert(sizeof(LegacyBennuState) == 24U,
              "Legacy Bennu state layout changed");
static_assert(sizeof(float) == 4U, "Legacy Beads requires IEEE-754 binary32");
static_assert(std::numeric_limits<float>::is_iec559,
              "Legacy Beads requires IEEE-754 floating-point values");
static_assert(sizeof(LegacyBennuOriginalCalibration) == 8U,
              "Legacy Beads calibration pair layout changed");
static_assert(sizeof(LegacyBennuOriginalPersistentData) == 120U,
              "Legacy Beads CALI payload must remain 120 bytes");
static_assert(offsetof(LegacyBennuOriginalPersistentData, padding) == 48U,
              "Legacy Beads CALI padding offset changed");

}  // namespace goho::board::h743

#endif  // GOHO_CORE_BOARD_GOHO_H743_LEGACY_BENNU_STORAGE_LAYOUT_H_
