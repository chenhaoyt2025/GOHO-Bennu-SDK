// BEADS-specific facade over the shared GOHO H743 WS2812 panel service.

#ifndef BEADS_DRIVERS_WS2812_H_
#define BEADS_DRIVERS_WS2812_H_

#include <cstddef>
#include <cstdint>

#include "goho_core/board/goho_h743/ws2812_panel_display.h"
#include "goho_lib/platform/user_data.h"
#include "stmlib/stmlib.h"

namespace beads {

class Ws2812 final {
 public:
  static constexpr std::size_t kKnobCount =
      goho::board::h743::Ws2812PanelDisplay::kKnobCount;

  Ws2812() noexcept = default;

  bool Init(goho::identity::FirmwareVersion version) noexcept {
    return display_.Init(version);
  }
  void UpdateKnobs(const float* values, std::size_t count) noexcept {
    display_.UpdateKnobs(values, count);
  }
  void SetCdcGroup(std::uint8_t group_number) noexcept {
    display_.SetCdcGroup(group_number);
  }
  void SetRemoteKnob(std::uint8_t index, float value) noexcept {
    display_.SetRemoteKnob(index, value);
  }
  void SetModel(std::uint8_t bank, std::uint8_t model) noexcept {
    display_.SetIdleIndicator(bank, model);
  }
  void SetManualLed(std::uint8_t index, std::uint8_t brightness) noexcept {
    display_.SetManualLed(index, brightness);
  }
  void ClearManualLeds() noexcept { display_.ClearManualLeds(); }
  void SetPersistentLedState(
      const goho::platform::LedUserState& state) noexcept {
    display_.SetPersistentLedState(state);
  }
  bool startup_active() const noexcept { return display_.startup_active(); }

 private:
  goho::board::h743::Ws2812PanelDisplay display_;
  DISALLOW_COPY_AND_ASSIGN(Ws2812);
};

}  // namespace beads

#endif  // BEADS_DRIVERS_WS2812_H_
