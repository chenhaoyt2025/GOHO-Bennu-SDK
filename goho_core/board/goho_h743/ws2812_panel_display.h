#ifndef GOHO_CORE_BOARD_H743_WS2812_PANEL_DISPLAY_H_
#define GOHO_CORE_BOARD_H743_WS2812_PANEL_DISPLAY_H_

#include <cstddef>
#include <cstdint>

#include "goho_core/board/goho_h743/ws2812_transmitter.h"
#include "goho_core/board/goho_h743/ws2812_startup_sequence.h"
#include "goho_lib/platform/user_data.h"

namespace goho {
namespace board {
namespace h743 {

/** Shared H743-board WS2812 startup animation and panel-control display. */
class Ws2812PanelDisplay final {
 public:
  /** Number of physical controls: five direct pots and seven 4051 channels. */
  static constexpr std::size_t kKnobCount = 12U;

  Ws2812PanelDisplay() noexcept;

  /** Starts the board WS2812 transport and its startup animation. */
  bool Init(goho::identity::FirmwareVersion version) noexcept;

  /** Displays the moved control; values are normalized to [0, 1]. */
  void UpdateKnobs(const float* values, std::size_t count) noexcept;

  /** Shows a remotely selected panel control using the shared ring scale. */
  void SetRemoteKnob(std::uint8_t index, float value) noexcept;

  /** Selects a CDC group indicator; values outside the ring clear it. */
  void SetCdcGroup(std::uint8_t group_number) noexcept;

  /** Sets or clears a manually controlled white LED level. */
  void SetManualLed(std::uint8_t index, std::uint8_t brightness) noexcept;
  void ClearManualLeds() noexcept;

  /** Restores the persisted LED state after the startup animation. */
  void SetPersistentLedState(
      const goho::platform::LedUserState& state) noexcept;

  bool startup_active() const noexcept { return startup_sequence_.active(); }

  /** Selects the idle ring indicator without interrupting startup animation. */
  void SetIdleIndicator(std::uint8_t color_bank,
                        std::uint8_t pixel) noexcept;

 private:
  enum DisplayMode : std::uint8_t {
    kDisplayModel = 0U,
    kDisplayKnob = 1U,
    kDisplayCdcGroup = 2U,
    kDisplayManual = 3U,
  };

  static void FrameTick(void* context) noexcept;
  void OnFrame() noexcept;
  void FillFrame() noexcept;
  void FillStartupPixels() noexcept;
  void FillKnobPixels() noexcept;
  void FillModelPixels() noexcept;
  void FillCdcGroupPixels() noexcept;
  void FillManualPixels() noexcept;
  void RestoreIdleDisplay() noexcept;
  void ClearPixels() noexcept;
  void SetPixel(std::uint8_t index, std::uint8_t red, std::uint8_t green,
                std::uint8_t blue, std::uint8_t brightness) noexcept;
  bool EncodeFrame() noexcept;
  static void HueToRgb(std::uint8_t hue, std::uint8_t value,
                       std::uint8_t* red, std::uint8_t* green,
                       std::uint8_t* blue) noexcept;

  goho::board::h743::Ws2812Transmitter transmitter_;
  goho::board::h743::Ws2812StartupSequence startup_sequence_;
  volatile DisplayMode display_mode_;
  volatile std::uint8_t knob_index_;
  volatile std::uint8_t knob_level_;
  volatile std::uint8_t model_bank_;
  volatile std::uint8_t model_index_;
  volatile bool model_valid_;
  volatile std::uint8_t cdc_group_;
  bool persistent_led_state_valid_;
  std::uint8_t manual_led_brightness_[8U];
  std::uint32_t knob_display_last_activity_ms_;
  bool knob_values_initialized_;
  float last_knob_values_[kKnobCount];
  float filtered_knob_values_[kKnobCount];
  bool knob_moving_[kKnobCount];
  std::uint8_t knob_candidate_samples_[kKnobCount];
  std::uint32_t knob_last_move_ms_[kKnobCount];
  std::uint8_t pixel_rgb_[8U][3U];
  std::uint8_t pixel_brightness_[8U];
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_WS2812_PANEL_DISPLAY_H_
