#include "goho_core/board/goho_h743/user_buttons.h"

#include "goho_core/board/goho_h743/pins.h"

namespace goho {
namespace board {
namespace h743 {

bool UserButtons::Init() noexcept {
  __HAL_RCC_GPIOD_CLK_ENABLE();
  GPIO_InitTypeDef gpio = {};
  gpio.Pin = USER_1_SW_GPIO_PIN | USER_2_SW_GPIO_PIN;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOD, &gpio);
  user_1_.Reset();
  user_2_.Reset();
  last_poll_ms_ = 0xffffffffU;
  user_1_pressed_ = false;
  user_2_pressed_ = false;
  return true;
}

UserButtonEvent UserButtons::Poll() noexcept {
  const std::uint32_t now = HAL_GetTick();
  if (now == last_poll_ms_) return kNoUserButtonEvent;
  last_poll_ms_ = now;

  user_1_.Update(HAL_GPIO_ReadPin(USER_1_SW_GPIO_PORT,
                                  USER_1_SW_GPIO_PIN) != GPIO_PIN_RESET);
  user_2_.Update(HAL_GPIO_ReadPin(USER_2_SW_GPIO_PORT,
                                  USER_2_SW_GPIO_PIN) != GPIO_PIN_RESET);
  user_1_pressed_ = user_1_.pressed();
  user_2_pressed_ = user_2_.pressed();
  const bool user_1_pressed = user_1_.just_pressed();
  const bool user_2_pressed = user_2_.just_pressed();
  if (user_1_pressed == user_2_pressed) return kNoUserButtonEvent;
  return user_1_pressed ? kEnterVirtualDisk : kEnterSystemDfu;
}

}  // namespace h743
}  // namespace board
}  // namespace goho
