#ifndef GOHO_CORE_CONTROL_ENGINE_CONSOLE_H_
#define GOHO_CORE_CONTROL_ENGINE_CONSOLE_H_

#include <atomic>
#include <cstdint>

namespace goho {
namespace control {

/// Shared selection for the panel, DSP, CDC and indicator. Names are immutable
/// and must remain valid for the lifetime of this object. Mutations are
/// lock-free; audio code reads the selected index once at each block boundary.
class EngineSelection final {
 public:
  // Product startup may not run C++ dynamic initializers. Keep the name
  // table, count and initial index in the flash-backed .data image.
  constexpr EngineSelection(const char* const* names, uint8_t count,
                            uint8_t initial = 0) noexcept
      : names_(names), count_(count),
        current_(count && initial < count ? initial : 0) {}

  uint8_t count() const noexcept { return count_; }
  uint8_t index() const noexcept {
    return static_cast<uint8_t>(current_.load(std::memory_order_relaxed));
  }
  const char* Name(uint8_t current) const noexcept {
    return names_ && current < count_ ? names_[current] : nullptr;
  }
  bool Select(uint8_t index) noexcept {
    if (index >= count_) return false;
    current_.store(index, std::memory_order_relaxed);
    return true;
  }
  void Step(bool next) noexcept {
    if (!count_) return;
    unsigned old = current_.load(std::memory_order_relaxed);
    unsigned target;
    do {
      target = next ? (old + 1U == count_ ? 0U : old + 1U)
                    : (old ? old - 1U : count_ - 1U);
    } while (!current_.compare_exchange_weak(old, target,
                                            std::memory_order_relaxed));
  }
  /// Select an adjacent model inside a panel-selected bank.
  bool StepWithin(uint8_t first, uint8_t end, bool next) noexcept {
    if (first >= end || end > count_) return false;
    unsigned old = current_.load(std::memory_order_relaxed);
    unsigned target;
    do {
      if (old < first || old >= end) {
        target = next ? first : end - 1U;
      } else {
        target = next ? (old + 1U == end ? first : old + 1U)
                      : (old == first ? end - 1U : old - 1U);
      }
    } while (!current_.compare_exchange_weak(old, target,
                                            std::memory_order_relaxed));
    return true;
  }

 private:
  static_assert(ATOMIC_INT_LOCK_FREE == 2, "Engine selection needs a lock-free word");
  const char* const* names_;
  const uint8_t count_;
  std::atomic<unsigned> current_;
};

enum class EngineAction { kNotHandled, kSelect, kNext, kPrevious, kInvalid };
struct EngineCommand {
  EngineAction action;
  uint8_t index;
};

inline bool IsDigit(char c) noexcept { return c >= '0' && c <= '9'; }

/// Reserve unprefixed +/- only inside group 9. A project without an engine
/// list leaves those keys and all existing diagnostic commands unchanged.
inline EngineCommand ParseEngineCommand(const char* line, bool in_engine_group,
                                        uint8_t count) noexcept {
  if (!line || !line[0] || !count) return {EngineAction::kNotHandled, 0};
  if (in_engine_group && !line[1]) {
    if (line[0] == '+') return {EngineAction::kNext, 0};
    if (line[0] == '-') return {EngineAction::kPrevious, 0};
  }
  if (line[0] != 'E' && line[0] != 'e' && line[0] != 'M' && line[0] != 'm')
    return {EngineAction::kNotHandled, 0};
  ++line;
  // Don't consume other CDC words such as "echo".
  if (!IsDigit(*line)) return {EngineAction::kNotHandled, 0};
  unsigned index = 0;
  bool out_of_range = false;
  while (IsDigit(*line)) {
    if (!out_of_range) {
      index = index * 10U + static_cast<unsigned>(*line - '0');
      out_of_range = index >= count;
    }
    ++line;
  }
  while (*line == ' ' || *line == '\t') ++line;
  if (*line || out_of_range) return {EngineAction::kInvalid, 0};
  return {EngineAction::kSelect, static_cast<uint8_t>(index)};
}

}  // namespace control
}  // namespace goho

#endif  // GOHO_CORE_CONTROL_ENGINE_CONSOLE_H_
