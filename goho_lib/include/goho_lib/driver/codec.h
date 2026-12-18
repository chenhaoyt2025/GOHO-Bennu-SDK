#ifndef GOHO_LIB_DRIVER_CODEC_H_
#define GOHO_LIB_DRIVER_CODEC_H_

#include <cstdint>

namespace goho::driver {

/** Identifies how the PCM3060 control pins are configured. */
enum class Pcm3060ControlPath : std::uint8_t {
  kHardwareStrapped = 0,
  kSerialControl,
};

/**
 * Hardware-neutral PCM3060 and SAI format contract for the BEADS board.
 *
 * The PCM3060 is configured by board straps in the current BEADS design; the
 * MCU therefore validates the format and starts SAI/DMA rather than issuing a
 * register programming sequence. The codec data is 24-bit in 32-bit I2S
 * slots, stereo, with the TX block as master and RX block as slave.
 */
struct Pcm3060Config {
  std::uint32_t sample_rate_hz;
  std::uint8_t data_bits;
  std::uint8_t frame_slot_bits;
  std::uint8_t channel_count;
  std::uint8_t dma_buffer_count;
  bool tx_master;
  bool rx_slave;
  Pcm3060ControlPath control_path;
};

/** Returns the supported BEADS sample-rate set. */
inline bool IsSupportedPcm3060SampleRate(std::uint32_t sample_rate_hz) noexcept {
  return sample_rate_hz == 16000U || sample_rate_hz == 24000U ||
      sample_rate_hz == 32000U || sample_rate_hz == 48000U;
}

/** Creates the GOHO PCM3060 format used by the existing SAI/DMA path. */
inline Pcm3060Config MakePcm3060Config(std::uint32_t sample_rate_hz) noexcept {
  Pcm3060Config config = {
      sample_rate_hz, 24U, 32U, 2U, 2U, true, true,
      Pcm3060ControlPath::kHardwareStrapped};
  return config;
}

/** Validates the complete codec and SAI/DMA contract. */
inline bool ValidatePcm3060Config(const Pcm3060Config& config) noexcept {
  return IsSupportedPcm3060SampleRate(config.sample_rate_hz) &&
      config.data_bits == 24U && config.frame_slot_bits == 32U &&
      config.channel_count == 2U && config.dma_buffer_count == 2U &&
      config.tx_master && config.rx_slave &&
      config.control_path == Pcm3060ControlPath::kHardwareStrapped;
}

}  // namespace goho::driver

#endif  // GOHO_LIB_DRIVER_CODEC_H_
