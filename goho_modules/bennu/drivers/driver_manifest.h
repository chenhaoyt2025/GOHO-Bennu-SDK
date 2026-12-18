#ifndef GOHO_MODULES_BEADS_DRIVERS_DRIVER_MANIFEST_H_
#define GOHO_MODULES_BEADS_DRIVERS_DRIVER_MANIFEST_H_

#include <cstddef>

#include "goho_lib/driver/maturity.h"

namespace beads::goho_hw {

/** Returns the immutable driver maturity records used by the BEADS target. */
const goho::driver::MaturityRecord* DriverMaturityManifest(
    std::size_t* count) noexcept;

}  // namespace beads::goho_hw

#endif  // GOHO_MODULES_BEADS_DRIVERS_DRIVER_MANIFEST_H_
