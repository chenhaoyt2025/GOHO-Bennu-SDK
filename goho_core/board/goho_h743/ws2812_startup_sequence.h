#ifndef GOHO_CORE_BOARD_H743_WS2812_STARTUP_SEQUENCE_H_
#define GOHO_CORE_BOARD_H743_WS2812_STARTUP_SEQUENCE_H_

#include <cstdint>

#include "goho_core/identity/firmware_version.h"

namespace goho {
namespace board {
namespace h743 {

struct Ws2812Rgb {
  std::uint8_t red;
  std::uint8_t green;
  std::uint8_t blue;
};

/** Firmware-owned timing and version sequence for the shared board display. */
class Ws2812StartupSequence final {
 public:
  enum class Stage : std::uint8_t {
    kChase = 0U,
    kDigitOn,
    kDigitOff,
    kDone,
  };

  static constexpr std::uint8_t kLedCount = 8U;
  static constexpr std::uint8_t kFramesPerChaseLed = 8U;
  static constexpr std::uint16_t kChaseFrames =
      kLedCount * kFramesPerChaseLed;
  static constexpr std::uint8_t kDigitOnFrames = 16U;
  static constexpr std::uint8_t kDigitOffFrames = 16U;

  Ws2812StartupSequence() noexcept
      : digits_{}, stage_(Stage::kDone), chase_frame_(0U), group_(0U),
        frames_remaining_(0U) {}

  void Reset(goho::identity::FirmwareVersion version) noexcept {
    digits_[0] = version.major;
    digits_[1] = version.minor;
    digits_[2] = version.patch;
    chase_frame_ = 0U;
    group_ = 0U;
    frames_remaining_ = 0U;
    stage_ = Stage::kChase;
  }

  void Complete() noexcept {
    stage_ = Stage::kDone;
    frames_remaining_ = 0U;
  }

  void Advance() noexcept {
    switch (stage_) {
      case Stage::kChase:
        ++chase_frame_;
        if (chase_frame_ >= kChaseFrames) {
          BeginNextDigit();
        }
        break;
      case Stage::kDigitOn:
        if (frames_remaining_ > 1U) {
          --frames_remaining_;
        } else {
          stage_ = Stage::kDigitOff;
          frames_remaining_ = kDigitOffFrames;
        }
        break;
      case Stage::kDigitOff:
        if (frames_remaining_ > 1U) {
          --frames_remaining_;
        } else {
          ++group_;
          BeginNextDigit();
        }
        break;
      case Stage::kDone:
      default:
        break;
    }
  }

  bool active() const noexcept { return stage_ != Stage::kDone; }
  bool showing_chase() const noexcept { return stage_ == Stage::kChase; }
  bool showing_digit() const noexcept { return stage_ == Stage::kDigitOn; }
  Stage stage() const noexcept { return stage_; }
  std::uint8_t chase_pixel() const noexcept {
    return static_cast<std::uint8_t>(chase_frame_ / kFramesPerChaseLed);
  }
  std::uint8_t digit_group() const noexcept { return group_; }
  std::uint8_t digit_value() const noexcept {
    return group_ < 3U ? digits_[group_] : 0U;
  }
  bool digit_is_zero() const noexcept { return digit_value() == 0U; }

  Ws2812Rgb digit_color() const noexcept {
    if (digit_is_zero()) {
      return Ws2812Rgb{255U, 255U, 255U};
    }
    switch (group_) {
      case 0U: return Ws2812Rgb{255U, 0U, 0U};  // Major: red.
      case 1U: return Ws2812Rgb{0U, 255U, 0U};  // Minor: green.
      default: return Ws2812Rgb{0U, 0U, 255U};  // Patch: blue.
    }
  }

 private:
  void BeginNextDigit() noexcept {
    if (group_ >= 3U) {
      Complete();
      return;
    }
    // A zero is a real version digit and receives one full white pulse.
    stage_ = Stage::kDigitOn;
    frames_remaining_ = kDigitOnFrames;
  }

  std::uint8_t digits_[3];
  Stage stage_;
  std::uint16_t chase_frame_;
  std::uint8_t group_;
  std::uint8_t frames_remaining_;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_WS2812_STARTUP_SEQUENCE_H_
