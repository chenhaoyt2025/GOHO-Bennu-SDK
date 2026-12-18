#ifndef GOHO_CORE_BOARD_H743_WS2812_PANEL_LOGIC_H_
#define GOHO_CORE_BOARD_H743_WS2812_PANEL_LOGIC_H_

#include <cmath>
#include <cstdint>

namespace goho {
namespace board {
namespace h743 {
namespace ws2812_logic {

static const float kKnobOffThreshold = 0.0015f;
static const std::uint32_t kKnobIdleTimeoutMs = 250U;

inline bool IsKnobOff(float value) noexcept {
  return !std::isfinite(value) || value <= kKnobOffThreshold;
}

/** Converts a normalized control value to the shared ring brightness. */
inline std::uint8_t KnobBrightness(float value) noexcept {
  if (IsKnobOff(value)) {
    return 0U;
  }
  if (value >= 1.0f) {
    return 255U;
  }
  return static_cast<std::uint8_t>(value * 255.0f + 0.5f);
}

/** Lets the raw near-zero position override lag in the smoothed display value. */
inline std::uint8_t KnobDisplayBrightness(float raw_value,
                                          float filtered_value) noexcept {
  return IsKnobOff(raw_value) ? 0U : KnobBrightness(filtered_value);
}

/** Returns true when an idle knob display should yield to the model indicator. */
inline bool ShouldRestoreModel(bool startup_active, bool knob_display_active,
                               std::uint32_t now_ms,
                               std::uint32_t last_activity_ms) noexcept {
  return !startup_active && knob_display_active &&
         now_ms - last_activity_ms >= kKnobIdleTimeoutMs;
}

}  // namespace ws2812_logic
}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_WS2812_PANEL_LOGIC_H_
