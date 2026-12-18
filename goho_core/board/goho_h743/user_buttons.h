#ifndef GOHO_CORE_BOARD_H743_USER_BUTTONS_H_
#define GOHO_CORE_BOARD_H743_USER_BUTTONS_H_

#include <cstdint>

#include <stm32h7xx_hal.h>

#include "goho_lib/driver/buttons.h"

namespace goho {
namespace board {
namespace h743 {

enum UserButtonEvent : std::uint8_t {
  kNoUserButtonEvent = 0U,
  kEnterVirtualDisk = 1U,
  kEnterSystemDfu = 2U,
};

/** Shared debounced active-low U1/U2 input for all GOHO H743 products. */
class UserButtons final {
 public:
  UserButtons() noexcept
      : user_1_{}, user_2_{}, last_poll_ms_(0xffffffffU),
        user_1_pressed_(false), user_2_pressed_(false) { }

  bool Init() noexcept;
  UserButtonEvent Poll() noexcept;
  bool user_1_pressed() const noexcept { return user_1_pressed_; }
  bool user_2_pressed() const noexcept { return user_2_pressed_; }

 private:
  goho::driver::ButtonDebouncer user_1_;
  goho::driver::ButtonDebouncer user_2_;
  std::uint32_t last_poll_ms_ = 0xffffffffU;
  bool user_1_pressed_ = false;
  bool user_2_pressed_ = false;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_USER_BUTTONS_H_
