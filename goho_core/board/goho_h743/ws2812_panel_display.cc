#include "goho_core/board/goho_h743/ws2812_panel_display.h"

#include <cmath>
#include <cstring>

#include "goho_core/board/goho_h743/board_profile.h"
#include "goho_core/board/goho_h743/ws2812_panel_logic.h"
#include "goho_lib/driver/ws2812_encoder.h"

namespace goho {
namespace board {
namespace h743 {
namespace {

constexpr std::uint8_t kLedCount = 8U;
constexpr std::uint8_t kBitsPerLed = 24U;
constexpr std::uint8_t kResetSlots = 8U;
constexpr std::uint8_t kStartupBrightness = 255U;
constexpr std::uint8_t kKnobBrightness = 180U;
constexpr float kKnobIdleThreshold = 0.010f;
constexpr float kKnobMoveThreshold = 0.004f;
constexpr float kKnobFilterAlpha = 0.20f;
constexpr std::uint8_t kKnobConfirmSamples = 4U;
constexpr std::size_t kFrameSize =
    2U * kResetSlots + kLedCount * kBitsPerLed;
const std::uint8_t kKnobHues[Ws2812PanelDisplay::kKnobCount] = {
    0U, 24U, 48U, 72U, 96U, 120U, 144U, 168U, 192U, 208U, 224U, 240U,
};

// SRAM3 is mapped as non-cacheable RAM_D2_DMA by the H743 linker and MPU.
std::uint16_t dma_frame[kFrameSize]
    __attribute__((section(".dma"), aligned(32)));

}  // namespace

Ws2812PanelDisplay::Ws2812PanelDisplay() noexcept
    : transmitter_(), startup_sequence_(), display_mode_(kDisplayModel),
      knob_index_(0U), knob_level_(0U), model_bank_(0U), model_index_(0U),
      model_valid_(false), cdc_group_(0xffU),
      persistent_led_state_valid_(false), manual_led_brightness_{},
      knob_display_last_activity_ms_(0U), knob_values_initialized_(false),
      last_knob_values_{}, filtered_knob_values_{}, knob_moving_{},
      knob_candidate_samples_{}, knob_last_move_ms_{}, pixel_rgb_{},
      pixel_brightness_{} {}

bool Ws2812PanelDisplay::Init(
    goho::identity::FirmwareVersion version) noexcept {
  startup_sequence_.Reset(version);
  display_mode_ = kDisplayModel;
  knob_index_ = 0U;
  knob_level_ = 0U;
  knob_values_initialized_ = false;
  cdc_group_ = 0xffU;
  persistent_led_state_valid_ = false;
  std::memset(manual_led_brightness_, 0, sizeof(manual_led_brightness_));
  std::memset(knob_moving_, 0, sizeof(knob_moving_));
  std::memset(knob_candidate_samples_, 0, sizeof(knob_candidate_samples_));
  FillFrame();
  if (!EncodeFrame()) {
    return false;
  }
  return transmitter_.Init(&Ws2812PanelDisplay::FrameTick, this, dma_frame,
                           kFrameSize);
}

void Ws2812PanelDisplay::UpdateKnobs(const float* values,
                                     std::size_t count) noexcept {
  if (values == nullptr || count == 0U) {
    return;
  }
  if (count > kKnobCount) {
    count = kKnobCount;
  }

  const std::uint32_t now = HAL_GetTick();
  if (!knob_values_initialized_) {
    for (std::size_t i = 0U; i < count; ++i) {
      float value = values[i];
      if (!std::isfinite(value) || value < 0.0f) {
        value = 0.0f;
      } else if (value > 1.0f) {
        value = 1.0f;
      }
      last_knob_values_[i] = value;
      filtered_knob_values_[i] = value;
      knob_moving_[i] = false;
      knob_candidate_samples_[i] = 0U;
      knob_last_move_ms_[i] = now;
    }
    knob_values_initialized_ = true;
    return;
  }

  bool moved = false;
  std::uint8_t moved_index = 0U;
  float moved_value = 0.0f;
  float largest_delta = 0.0f;
  for (std::size_t i = 0U; i < count; ++i) {
    float value = values[i];
    if (!std::isfinite(value) || value < 0.0f) {
      value = 0.0f;
    } else if (value > 1.0f) {
      value = 1.0f;
    }

    if (display_mode_ == kDisplayKnob && i == knob_index_ &&
        ws2812_logic::IsKnobOff(value)) {
      knob_level_ = 0U;
    }

    filtered_knob_values_[i] +=
        kKnobFilterAlpha * (value - filtered_knob_values_[i]);
    const float delta = filtered_knob_values_[i] - last_knob_values_[i];
    const float absolute_delta = delta < 0.0f ? -delta : delta;
    const float threshold = knob_moving_[i]
        ? kKnobMoveThreshold : kKnobIdleThreshold;
    if (absolute_delta > threshold) {
      if (knob_candidate_samples_[i] < kKnobConfirmSamples) {
        ++knob_candidate_samples_[i];
      }
      if (knob_candidate_samples_[i] >= kKnobConfirmSamples) {
        last_knob_values_[i] = filtered_knob_values_[i];
        knob_moving_[i] = true;
        knob_last_move_ms_[i] = now;
        if (absolute_delta > largest_delta) {
          largest_delta = absolute_delta;
          moved = true;
          moved_index = static_cast<std::uint8_t>(i);
          moved_value = filtered_knob_values_[i];
        }
      }
    } else {
      knob_candidate_samples_[i] = 0U;
      if (knob_moving_[i] &&
          now - knob_last_move_ms_[i] >=
              ws2812_logic::kKnobIdleTimeoutMs) {
        knob_moving_[i] = false;
      }
    }
  }

  if (startup_sequence_.active() || !moved) {
    return;
  }
  cdc_group_ = 0xffU;
  persistent_led_state_valid_ = false;
  std::memset(manual_led_brightness_, 0, sizeof(manual_led_brightness_));
  knob_index_ = moved_index;
  knob_level_ = ws2812_logic::KnobDisplayBrightness(
      values[moved_index], moved_value);
  knob_display_last_activity_ms_ = now;
  display_mode_ = kDisplayKnob;
}

void Ws2812PanelDisplay::SetRemoteKnob(std::uint8_t index,
                                       float value) noexcept {
  if (index >= kKnobCount) {
    return;
  }
  if (!std::isfinite(value) || value < 0.0f) {
    value = 0.0f;
  } else if (value > 1.0f) {
    value = 1.0f;
  }
  cdc_group_ = 0xffU;
  persistent_led_state_valid_ = false;
  std::memset(manual_led_brightness_, 0, sizeof(manual_led_brightness_));
  knob_index_ = index;
  knob_level_ = ws2812_logic::KnobBrightness(value);
  knob_display_last_activity_ms_ = HAL_GetTick();
  if (!startup_sequence_.active()) {
    display_mode_ = kDisplayKnob;
  }
}

void Ws2812PanelDisplay::SetCdcGroup(std::uint8_t group_number) noexcept {
  model_valid_ = false;
  persistent_led_state_valid_ = false;
  std::memset(manual_led_brightness_, 0, sizeof(manual_led_brightness_));
  cdc_group_ = group_number < kLedCount ? group_number : 0xffU;
  if (!startup_sequence_.active()) {
    display_mode_ = cdc_group_ < kLedCount
        ? kDisplayCdcGroup : kDisplayModel;
  }
}

void Ws2812PanelDisplay::SetManualLed(std::uint8_t index,
                                      std::uint8_t brightness) noexcept {
  if (index >= kLedCount) {
    return;
  }
  startup_sequence_.Complete();
  persistent_led_state_valid_ = false;
  cdc_group_ = 0xffU;
  model_valid_ = false;
  manual_led_brightness_[index] = brightness;
  display_mode_ = kDisplayManual;
}

void Ws2812PanelDisplay::ClearManualLeds() noexcept {
  std::memset(manual_led_brightness_, 0, sizeof(manual_led_brightness_));
  persistent_led_state_valid_ = false;
  if (display_mode_ == kDisplayManual) {
    RestoreIdleDisplay();
  }
}

void Ws2812PanelDisplay::SetPersistentLedState(
    const goho::platform::LedUserState& state) noexcept {
  std::memcpy(manual_led_brightness_, state.brightness,
              sizeof(manual_led_brightness_));
  persistent_led_state_valid_ = state.mode != 0U;
  for (std::uint8_t i = 0U; i < kLedCount; ++i) {
    persistent_led_state_valid_ = persistent_led_state_valid_ ||
        manual_led_brightness_[i] != 0U;
  }
  if (persistent_led_state_valid_ && !startup_sequence_.active()) {
    display_mode_ = kDisplayManual;
  } else if (!persistent_led_state_valid_ &&
             display_mode_ == kDisplayManual) {
    RestoreIdleDisplay();
  }
}

void Ws2812PanelDisplay::SetIdleIndicator(std::uint8_t color_bank,
                                          std::uint8_t pixel) noexcept {
  model_bank_ = static_cast<std::uint8_t>(color_bank % 3U);
  model_index_ = static_cast<std::uint8_t>(pixel % kLedCount);
  model_valid_ = true;
  if (!startup_sequence_.active() && display_mode_ != kDisplayKnob) {
    display_mode_ = kDisplayModel;
  }
}

void Ws2812PanelDisplay::FrameTick(void* context) noexcept {
  Ws2812PanelDisplay* const display =
      static_cast<Ws2812PanelDisplay*>(context);
  if (display != nullptr) {
    display->OnFrame();
  }
}

void Ws2812PanelDisplay::OnFrame() noexcept {
  if (startup_sequence_.active()) {
    startup_sequence_.Advance();
  } else if (ws2812_logic::ShouldRestoreModel(
                 false, display_mode_ == kDisplayKnob, HAL_GetTick(),
                 knob_display_last_activity_ms_)) {
    RestoreIdleDisplay();
  }
  FillFrame();
  if (EncodeFrame()) {
    __DMB();
    (void)transmitter_.Start(dma_frame, kFrameSize);
  }
}

void Ws2812PanelDisplay::FillFrame() noexcept {
  if (startup_sequence_.active()) {
    FillStartupPixels();
  } else {
    switch (display_mode_) {
      case kDisplayKnob: FillKnobPixels(); break;
      case kDisplayCdcGroup: FillCdcGroupPixels(); break;
      case kDisplayManual: FillManualPixels(); break;
      default: FillModelPixels(); break;
    }
  }
}

void Ws2812PanelDisplay::FillStartupPixels() noexcept {
  ClearPixels();
  if (startup_sequence_.showing_chase()) {
    const std::uint8_t last_lit = startup_sequence_.chase_pixel();
    for (std::uint8_t led = 0U; led <= last_lit && led < kLedCount; ++led) {
      std::uint8_t red = 0U;
      std::uint8_t green = 0U;
      std::uint8_t blue = 0U;
      HueToRgb(static_cast<std::uint8_t>(led * 32U), kStartupBrightness,
               &red, &green, &blue);
      SetPixel(led, red, green, blue, kStartupBrightness);
    }
    return;
  }
  if (startup_sequence_.showing_digit()) {
    const goho::board::h743::Ws2812Rgb color =
        startup_sequence_.digit_color();
    const std::uint8_t lit_count = startup_sequence_.digit_is_zero()
        ? kLedCount : startup_sequence_.digit_value();
    for (std::uint8_t led = 0U; led < lit_count; ++led) {
      SetPixel(led, color.red, color.green, color.blue, kStartupBrightness);
    }
  }
}

void Ws2812PanelDisplay::FillKnobPixels() noexcept {
  ClearPixels();
  std::uint8_t red = 0U;
  std::uint8_t green = 0U;
  std::uint8_t blue = 0U;
  HueToRgb(kKnobHues[knob_index_ % kKnobCount], 255U,
           &red, &green, &blue);

  const std::uint16_t scaled =
      static_cast<std::uint16_t>(knob_level_) * kLedCount;
  for (std::uint8_t led = 0U; led < kLedCount; ++led) {
    const std::uint16_t start = static_cast<std::uint16_t>(led) * 255U;
    const std::uint16_t remaining = scaled > start
        ? static_cast<std::uint16_t>(scaled - start) : 0U;
    const std::uint8_t amount = remaining > 255U
        ? 255U : static_cast<std::uint8_t>(remaining);
    const std::uint8_t brightness = static_cast<std::uint8_t>(
        (static_cast<std::uint16_t>(amount) * kKnobBrightness) / 255U);
    SetPixel(led, red, green, blue, brightness);
  }
}

void Ws2812PanelDisplay::FillModelPixels() noexcept {
  ClearPixels();
  if (!model_valid_) {
    return;
  }
  static const std::uint8_t kBankHues[3] = {85U, 0U, 43U};
  std::uint8_t red = 0U;
  std::uint8_t green = 0U;
  std::uint8_t blue = 0U;
  HueToRgb(kBankHues[model_bank_ % 3U], 255U, &red, &green, &blue);
  SetPixel(model_index_, red, green, blue, kKnobBrightness);
}

void Ws2812PanelDisplay::FillCdcGroupPixels() noexcept {
  ClearPixels();
  if (cdc_group_ >= kLedCount) {
    return;
  }
  std::uint8_t red = 0U;
  std::uint8_t green = 0U;
  std::uint8_t blue = 0U;
  HueToRgb(static_cast<std::uint8_t>(cdc_group_ * 32U), kKnobBrightness,
           &red, &green, &blue);
  SetPixel(cdc_group_, red, green, blue, kKnobBrightness);
}

void Ws2812PanelDisplay::FillManualPixels() noexcept {
  ClearPixels();
  for (std::uint8_t i = 0U; i < kLedCount; ++i) {
    SetPixel(i, 255U, 255U, 255U, manual_led_brightness_[i]);
  }
}

void Ws2812PanelDisplay::RestoreIdleDisplay() noexcept {
  if (model_valid_) {
    display_mode_ = kDisplayModel;
  } else if (persistent_led_state_valid_) {
    display_mode_ = kDisplayManual;
  } else if (cdc_group_ < kLedCount) {
    display_mode_ = kDisplayCdcGroup;
  } else {
    display_mode_ = kDisplayModel;
  }
}

void Ws2812PanelDisplay::ClearPixels() noexcept {
  std::memset(pixel_rgb_, 0, sizeof(pixel_rgb_));
  std::memset(pixel_brightness_, 0, sizeof(pixel_brightness_));
}

void Ws2812PanelDisplay::SetPixel(std::uint8_t index, std::uint8_t red,
                          std::uint8_t green, std::uint8_t blue,
                          std::uint8_t brightness) noexcept {
  if (index >= kLedCount) {
    return;
  }
  pixel_rgb_[index][0] = red;
  pixel_rgb_[index][1] = green;
  pixel_rgb_[index][2] = blue;
  pixel_brightness_[index] = brightness;
}

bool Ws2812PanelDisplay::EncodeFrame() noexcept {
  goho::driver::Ws2812Pixel pixels[kLedCount];
  for (std::uint8_t i = 0U; i < kLedCount; ++i) {
    pixels[i].red = pixel_rgb_[i][0];
    pixels[i].green = pixel_rgb_[i][1];
    pixels[i].blue = pixel_rgb_[i][2];
    pixels[i].brightness = pixel_brightness_[i];
  }
  std::size_t encoded_size = 0U;
  return goho::driver::EncodeWs2812GrbFrame(
      pixels, kLedCount, GOHO_H743_WS2812_ZERO_HIGH,
      GOHO_H743_WS2812_ONE_HIGH, kResetSlots, dma_frame, kFrameSize,
      &encoded_size) && encoded_size == kFrameSize;
}

void Ws2812PanelDisplay::HueToRgb(std::uint8_t hue, std::uint8_t value,
                          std::uint8_t* red, std::uint8_t* green,
                          std::uint8_t* blue) noexcept {
  const std::uint8_t sector = hue / 43U;
  const std::uint8_t remainder = static_cast<std::uint8_t>((hue % 43U) * 6U);
  const std::uint8_t q = static_cast<std::uint8_t>(
      (static_cast<std::uint16_t>(value) * (255U - remainder)) / 255U);
  const std::uint8_t t = static_cast<std::uint8_t>(
      (static_cast<std::uint16_t>(value) * remainder) / 255U);
  switch (sector) {
    case 0U: *red = value; *green = t; *blue = 0U; break;
    case 1U: *red = q; *green = value; *blue = 0U; break;
    case 2U: *red = 0U; *green = value; *blue = t; break;
    case 3U: *red = 0U; *green = q; *blue = value; break;
    case 4U: *red = t; *green = 0U; *blue = value; break;
    default: *red = value; *green = 0U; *blue = q; break;
  }
}

}  // namespace h743
}  // namespace board
}  // namespace goho
