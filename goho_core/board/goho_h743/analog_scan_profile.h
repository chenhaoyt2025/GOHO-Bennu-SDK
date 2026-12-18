#ifndef GOHO_CORE_BOARD_H743_ANALOG_SCAN_PROFILE_H_
#define GOHO_CORE_BOARD_H743_ANALOG_SCAN_PROFILE_H_

#include <cstddef>
#include <cstdint>

#include "goho_lib/driver/adc.h"

namespace goho {
namespace board {
namespace h743 {

// Scan policy copied from the existing GOHO BEADS H743 path. It records the
// configured logical order and settling behavior, not measured voltage ranges.
static const std::uint8_t kCvAdcLogicalOrder[] = {
    0U, 1U, 2U, 3U, 4U, 5U};
static const goho::driver::AdcScanPlan kCvAdcScanPlan = {
    6U, 16U, 8U, true, true};
static const goho::driver::AdcScanPlan kDirectPotScanPlan = {
    5U, 16U, 8U, true, true};
static const goho::driver::MuxScanPlan kPotMuxScanPlan = {
    7U, 3U, 2U, true};

inline bool ValidateAnalogScanProfile() noexcept {
  return goho::driver::ValidateAdcScanPlan(kCvAdcScanPlan) &&
      goho::driver::ValidateAdcScanPlan(kDirectPotScanPlan) &&
      goho::driver::ValidateMuxScanPlan(kPotMuxScanPlan) &&
      goho::driver::ValidateChannelOrder(
          kCvAdcLogicalOrder, sizeof(kCvAdcLogicalOrder));
}

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_ANALOG_SCAN_PROFILE_H_
