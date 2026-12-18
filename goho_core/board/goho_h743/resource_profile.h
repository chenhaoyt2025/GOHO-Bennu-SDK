#ifndef GOHO_CORE_BOARD_H743_RESOURCE_PROFILE_H_
#define GOHO_CORE_BOARD_H743_RESOURCE_PROFILE_H_

#include <cstddef>
#include <cstdint>

#include "goho_lib/driver/resources.h"

namespace goho::board::h743 {

// Resource identifiers use separate ranges for GPIO, timer, DMA, and serial
// peripherals so host checks can detect collisions without including HAL.
enum : std::uint32_t {
  kResourcePa11 = 0x100BU,
  kResourcePa12 = 0x100CU,
};

// PA11 and PA12 are intentionally shared between USB D-/D+ and the original
// Freeze/Seed inputs. The application must choose USB mode on this assembly.
static const goho::driver::ResourceBinding kSharedPinBindings[] = {
    {kResourcePa11, "usb.d_minus", "beads.freeze_button",
     goho::driver::ResourceBindingMode::kExplicitMultiplexed},
    {kResourcePa12, "usb.d_plus", "beads.seed_button",
     goho::driver::ResourceBindingMode::kExplicitMultiplexed},
};

inline bool ValidateResourceProfile() noexcept {
  for (std::size_t i = 0U;
       i < sizeof(kSharedPinBindings) / sizeof(kSharedPinBindings[0]);
       ++i) {
    if (!goho::driver::ValidateResourceBinding(kSharedPinBindings[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace goho::board::h743

#endif  // GOHO_CORE_BOARD_H743_RESOURCE_PROFILE_H_
