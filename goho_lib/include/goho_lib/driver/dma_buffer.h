#ifndef GOHO_LIB_DRIVER_DMA_BUFFER_H_
#define GOHO_LIB_DRIVER_DMA_BUFFER_H_

#include <cstddef>
#include <cstdint>
#include <limits>

namespace goho::driver {

/** Cortex-M7 D-cache line size used by the GOHO DMA buffer contract. */
constexpr std::size_t kDmaCacheLineBytes = 32U;

/** STM32H743 SRAM3 range reserved by the GOHO application linker script. */
constexpr std::uintptr_t kH743DmaSramStart = 0x30040000U;
constexpr std::size_t kH743DmaSramBytes = 32U * 1024U;

/** Returns true when value is aligned to a power-of-two boundary. */
constexpr bool IsAligned(std::uintptr_t value,
                         std::size_t alignment) noexcept {
  return alignment != 0U && (value % alignment) == 0U;
}

/**
 * Describes one DMA-visible storage range without owning the storage.
 *
 * The descriptor is deliberately hardware-neutral: Board code supplies the
 * actual address while host tests can validate range, alignment, and size
 * rules without dereferencing an MCU address.
 */
struct DmaBufferDescriptor {
  std::uintptr_t address = 0U;
  std::size_t bytes = 0U;
  std::size_t element_bytes = 0U;
};

/** Returns whether a descriptor satisfies the H743 GOHO DMA placement rules. */
inline bool ValidateDmaBuffer(
    const DmaBufferDescriptor& descriptor,
    std::uintptr_t region_start = kH743DmaSramStart,
    std::size_t region_bytes = kH743DmaSramBytes) noexcept {
  if (descriptor.address == 0U || descriptor.bytes == 0U ||
      descriptor.element_bytes == 0U || region_bytes == 0U ||
      !IsAligned(descriptor.address, kDmaCacheLineBytes) ||
      !IsAligned(descriptor.bytes, kDmaCacheLineBytes) ||
      (descriptor.bytes % descriptor.element_bytes) != 0U) {
    return false;
  }
  if (descriptor.address < region_start ||
      descriptor.address - region_start > region_bytes) {
    return false;
  }
  const std::size_t offset =
      static_cast<std::size_t>(descriptor.address - region_start);
  return descriptor.bytes <= region_bytes - offset;
}

/** Returns a cache-line-padded byte count, or zero on overflow. */
inline std::size_t PaddedDmaBytes(std::size_t bytes) noexcept {
  if (bytes == 0U || bytes > std::numeric_limits<std::size_t>::max() -
                              (kDmaCacheLineBytes - 1U)) {
    return 0U;
  }
  return (bytes + kDmaCacheLineBytes - 1U) &
      ~(kDmaCacheLineBytes - 1U);
}

/** Transfer events observed by an interrupt-driven DMA owner. */
enum class DmaTransferEvent : std::uint8_t {
  kStopped = 0,
  kRunning,
  kHalf,
  kComplete,
  kError,
};

/** Small, allocation-free state tracker for a circular DMA stream. */
struct DmaTransferState {
  DmaTransferEvent last_event = DmaTransferEvent::kStopped;
  std::uint32_t half_count = 0U;
  std::uint32_t complete_count = 0U;
  std::uint32_t error_count = 0U;
};

class DmaTransferTracker final {
 public:
  constexpr DmaTransferTracker() noexcept = default;

  void Start() noexcept {
    state_.last_event = DmaTransferEvent::kRunning;
  }

  void Stop() noexcept {
    state_.last_event = DmaTransferEvent::kStopped;
  }

  void OnHalf() noexcept {
    ++state_.half_count;
    if (state_.last_event != DmaTransferEvent::kError) {
      state_.last_event = DmaTransferEvent::kHalf;
    }
  }

  void OnComplete() noexcept {
    ++state_.complete_count;
    if (state_.last_event != DmaTransferEvent::kError) {
      state_.last_event = DmaTransferEvent::kComplete;
    }
  }

  void OnError() noexcept {
    ++state_.error_count;
    state_.last_event = DmaTransferEvent::kError;
  }

  /** A restart is explicit so an error cannot be silently hidden. */
  void Restart() noexcept {
    state_.last_event = DmaTransferEvent::kRunning;
  }

  const DmaTransferState& state() const noexcept { return state_; }
  bool running() const noexcept {
    return state_.last_event != DmaTransferEvent::kStopped &&
        state_.last_event != DmaTransferEvent::kError;
  }
  bool failed() const noexcept {
    return state_.last_event == DmaTransferEvent::kError;
  }

 private:
  DmaTransferState state_;
};

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_DMA_BUFFER_H_
