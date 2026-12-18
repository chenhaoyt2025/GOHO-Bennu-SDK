#include "goho_lib/driver/ws2812_encoder.h"

#include <limits>

namespace goho::driver {
namespace {

std::uint8_t Scale(std::uint8_t value, std::uint8_t brightness) noexcept {
  return static_cast<std::uint8_t>(
      (static_cast<std::uint16_t>(value) * brightness) / 255U);
}

void EncodeByte(std::uint8_t value,
                std::uint16_t zero_high,
                std::uint16_t one_high,
                std::uint16_t* output) noexcept {
  for (std::uint8_t bit = 0U; bit < 8U; ++bit) {
    const std::uint8_t mask = static_cast<std::uint8_t>(0x80U >> bit);
    output[bit] = (value & mask) != 0U ? one_high : zero_high;
  }
}

}  // namespace

bool EncodeWs2812GrbFrame(
    const Ws2812Pixel* pixels,
    std::size_t pixel_count,
    std::uint16_t zero_high,
    std::uint16_t one_high,
    std::size_t reset_slots,
    std::uint16_t* output,
    std::size_t output_capacity,
    std::size_t* encoded_size) noexcept {
  if (encoded_size != nullptr) {
    *encoded_size = 0U;
  }
  if ((pixel_count != 0U && pixels == nullptr) || output == nullptr ||
      zero_high == 0U || one_high <= zero_high ||
      reset_slots > std::numeric_limits<std::size_t>::max() / 2U ||
      pixel_count > (std::numeric_limits<std::size_t>::max() -
                     2U * reset_slots) / 24U) {
    return false;
  }

  const std::size_t required = 2U * reset_slots + pixel_count * 24U;
  if (required > output_capacity) {
    return false;
  }

  for (std::size_t i = 0U; i < required; ++i) {
    output[i] = 0U;
  }
  std::size_t offset = reset_slots;
  for (std::size_t i = 0U; i < pixel_count; ++i) {
    EncodeByte(Scale(pixels[i].green, pixels[i].brightness),
               zero_high, one_high, output + offset);
    EncodeByte(Scale(pixels[i].red, pixels[i].brightness),
               zero_high, one_high, output + offset + 8U);
    EncodeByte(Scale(pixels[i].blue, pixels[i].brightness),
               zero_high, one_high, output + offset + 16U);
    offset += 24U;
  }
  if (encoded_size != nullptr) {
    *encoded_size = required;
  }
  return true;
}

}  // namespace goho::driver
