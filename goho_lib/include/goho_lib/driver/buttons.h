#ifndef GOHO_LIB_DRIVER_BUTTONS_H_
#define GOHO_LIB_DRIVER_BUTTONS_H_

#include <cstdint>

namespace goho::driver {

/**
 * Eight-sample active-low button debouncer used by GOHO front-panel inputs.
 *
 * The input is the electrical level before inversion: true means the GPIO is
 * high/released and false means the switch is low/pressed. No allocation or
 * timing source is required; callers provide one sample per poll. The exact
 * shift-register states preserve the BEADS event contract: 0x80 is a new
 * press, 0x00 is held, and 0x7f is a release.
 */
class ButtonDebouncer final {
 public:
  ButtonDebouncer() noexcept : history_(0xffU) { }

  /** Restores the released state and discards all prior samples. */
  void Reset() noexcept { history_ = 0xffU; }

  /** Adds one electrical GPIO sample. */
  void Update(bool electrical_high) noexcept {
    history_ = static_cast<std::uint8_t>(history_ << 1U);
    history_ = static_cast<std::uint8_t>(history_ |
        (electrical_high ? 1U : 0U));
  }

  /** Returns true while all eight filtered samples are pressed. */
  bool pressed() const noexcept { return history_ == 0x00U; }

  /** Returns true for the first fully filtered pressed sample. */
  bool just_pressed() const noexcept { return history_ == 0x80U; }

  /** Returns true for the first fully filtered released sample. */
  bool released() const noexcept { return history_ == 0x7fU; }

  /** Returns the raw shift-register state for diagnostics and tests. */
  std::uint8_t history() const noexcept { return history_; }

 private:
  std::uint8_t history_;
};

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_BUTTONS_H_
