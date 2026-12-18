#ifndef GOHO_LIB_DRIVER_RESOURCES_H_
#define GOHO_LIB_DRIVER_RESOURCES_H_

#include <cstddef>
#include <cstdint>

namespace goho::driver {

/** How two board functions are allowed to share one physical resource. */
enum class ResourceBindingMode : std::uint8_t {
  kExclusive = 0,
  kExplicitMultiplexed,
};

/** Board-owned description of one physical resource binding. */
struct ResourceBinding {
  std::uint32_t resource_id;
  const char* primary_owner;
  const char* alternate_owner;
  ResourceBindingMode mode;
};

/** Validates that an intentional sharing entry has two named owners. */
inline bool ValidateResourceBinding(
    const ResourceBinding& binding) noexcept {
  if (binding.resource_id == 0U || binding.primary_owner == nullptr) {
    return false;
  }
  if (binding.mode == ResourceBindingMode::kExclusive) {
    return binding.alternate_owner == nullptr;
  }
  return binding.alternate_owner != nullptr;
}

/** Detects duplicate exclusive claims in a bounded claim table. */
inline bool HasExclusiveResourceConflict(
    const std::uint32_t* resource_ids,
    std::size_t count) noexcept {
  if (resource_ids == nullptr) {
    return false;
  }
  for (std::size_t i = 0U; i < count; ++i) {
    if (resource_ids[i] == 0U) {
      return true;
    }
    for (std::size_t j = i + 1U; j < count; ++j) {
      if (resource_ids[i] == resource_ids[j]) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_RESOURCES_H_
