#ifndef GOHO_LIB_DRIVER_WS2812_ENCODER_H_
#define GOHO_LIB_DRIVER_WS2812_ENCODER_H_

#include <cstddef>
#include <cstdint>

namespace goho::driver {

/** One RGB pixel and its uniform brightness scale. */
struct Ws2812Pixel {
  std::uint8_t red;
  std::uint8_t green;
  std::uint8_t blue;
  std::uint8_t brightness;
};

/**
 * Encodes RGB pixels into timer compare values for WS2812B PWM/DMA output.
 *
 * The output frame is reset-low slots, GRB bytes in MSB-first order, then
 * reset-low slots. Brightness uses integer floor scaling to preserve the
 * existing GOHO board output. The caller supplies the board-specific timer
 * compare values and a DMA-safe output buffer.
 *
 * @param pixels RGB source pixels; may be null only when pixel_count is zero.
 * @param pixel_count Number of pixels in the frame.
 * @param zero_high Timer compare value for a zero bit.
 * @param one_high Timer compare value for a one bit; must exceed zero_high.
 * @param reset_slots Number of zero compare entries at each frame boundary.
 * @param output Destination buffer owned by the caller.
 * @param output_capacity Number of writable timer compare entries.
 * @param encoded_size Receives the required/written size when non-null.
 * @return True if the complete frame was encoded; false leaves output intact.
 */
bool EncodeWs2812GrbFrame(
    const Ws2812Pixel* pixels,
    std::size_t pixel_count,
    std::uint16_t zero_high,
    std::uint16_t one_high,
    std::size_t reset_slots,
    std::uint16_t* output,
    std::size_t output_capacity,
    std::size_t* encoded_size) noexcept;

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_WS2812_ENCODER_H_
