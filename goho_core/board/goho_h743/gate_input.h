#ifndef GOHO_CORE_BOARD_H743_GATE_INPUT_H_
#define GOHO_CORE_BOARD_H743_GATE_INPUT_H_

namespace goho {
namespace board {
namespace h743 {

/** Converts the board's active-low GPIO sample to a logical Gate state. */
inline bool GateActiveFromActiveLow(bool gpio_high,
                                    bool jack_connected) noexcept {
  return jack_connected && !gpio_high;
}

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_GATE_INPUT_H_
