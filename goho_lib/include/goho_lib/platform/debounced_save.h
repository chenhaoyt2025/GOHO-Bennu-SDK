#ifndef GOHO_LIB_PLATFORM_DEBOUNCED_SAVE_H_
#define GOHO_LIB_PLATFORM_DEBOUNCED_SAVE_H_

#include <atomic>
#include <cstdint>

namespace goho {
namespace platform {

/** Coalesces bursty save requests until a quiet interval has elapsed. */
class DebouncedSaveRequest final {
 public:
  DebouncedSaveRequest() noexcept : requested_{0U}, saved_{0U}, last_request_ms_{0U} {}

  void Request(std::uint32_t now_ms) noexcept {
    last_request_ms_.store(now_ms, std::memory_order_relaxed);
    requested_.fetch_add(1U, std::memory_order_release);
  }

  /** Consumes only the request generation observed before the delay check. */
  bool TakeIfDue(std::uint32_t now_ms, std::uint32_t delay_ms) noexcept {
    const std::uint32_t request = requested_.load(std::memory_order_acquire);
    if (request == saved_.load(std::memory_order_relaxed)) return false;
    const std::uint32_t last = last_request_ms_.load(std::memory_order_relaxed);
    if (now_ms - last < delay_ms) return false;
    saved_.store(request, std::memory_order_release);
    return true;
  }

  bool pending() const noexcept {
    return requested_.load(std::memory_order_acquire) !=
        saved_.load(std::memory_order_acquire);
  }

  void Clear() noexcept {
    saved_.store(requested_.load(std::memory_order_acquire),
                 std::memory_order_release);
  }

 private:
  std::atomic<std::uint32_t> requested_;
  std::atomic<std::uint32_t> saved_;
  std::atomic<std::uint32_t> last_request_ms_;
};

}  // namespace platform
}  // namespace goho

#endif  // GOHO_LIB_PLATFORM_DEBOUNCED_SAVE_H_
