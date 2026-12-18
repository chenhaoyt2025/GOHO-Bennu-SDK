#ifndef GOHO_CORE_CONTROL_ENGINE_INDICATOR_H_
#define GOHO_CORE_CONTROL_ENGINE_INDICATOR_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace control {

struct EngineRgb final {
  std::uint8_t red;
  std::uint8_t green;
  std::uint8_t blue;
};

enum class EnginePattern : std::uint8_t { kSteady, kSlow, kFast, kOff };
struct EngineLight final {
  EngineRgb rgb;
  EnginePattern pattern;
};

/** Board-independent model indicator; the UI decides when it owns the RGB. */
class EngineIndicator final {
 public:
  EngineRgb Update(std::uint8_t index, std::uint32_t now,
                   const EngineLight* lights, std::size_t count) noexcept {
    if (!lights || index >= count) return {};
    if (index != previous_) {
      previous_ = index;
      changed_at_ = now;
      off_ack_ = lights[index].pattern == EnginePattern::kOff;
    }
    const std::uint32_t elapsed = now - changed_at_;
    const auto& light = lights[index];
    switch (light.pattern) {
      case EnginePattern::kSteady: return light.rgb;
      case EnginePattern::kSlow: return elapsed % 1000U < 500U ? light.rgb : EngineRgb{};
      case EnginePattern::kFast: return elapsed % 250U < 125U ? light.rgb : EngineRgb{};
      case EnginePattern::kOff:
        // Expire the one-shot before another wrap of the millisecond clock.
        if (elapsed >= 120U) off_ack_ = false;
        return off_ack_ ? EngineRgb{48U, 48U, 48U} : EngineRgb{};
    }
    return {};
  }

 private:
  std::uint8_t previous_ = 0xffU;
  std::uint32_t changed_at_ = 0;
  bool off_ack_ = false;
};

}  // namespace control
}  // namespace goho

#endif
