#ifndef GOHO_CORE_BOARD_H743_POT_HARDWARE_MAP_H_
#define GOHO_CORE_BOARD_H743_POT_HARDWARE_MAP_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace goho {
namespace board {
namespace h743 {

enum PotHardwareBank {
  kPotDirectAdc,
  kPotMux4051
};

struct PotHardwareChannel {
  const char* hardware_id;
  const char* board_signal;
  const char* physical_position;
  PotHardwareBank bank;
  std::uint8_t scan_index;
  std::uint8_t adc_number;
  std::uint8_t adc_channel;
  char gpio_port;
  std::uint8_t gpio_pin;
  std::uint8_t mux_channel;
};

static const std::size_t kDirectPotHardwareCount = 5U;
static const std::size_t kMuxPotHardwareCount = 7U;
static const std::size_t kPotHardwareCount =
    kDirectPotHardwareCount + kMuxPotHardwareCount;
static const std::uint8_t kNoMuxChannel = 0xffU;

// Physical labels are ordered K1-K5, then MUX1-MUX7. The ADC scan buffer is
// ordered differently: MUX1-MUX7 occupy indices 0-6 and K1-K5 occupy 7-11.
// This table records schematic signal names and MCU sampling sources. The
// current core PCB does not dimension individual panel-control positions.
static const PotHardwareChannel kPotHardwareMap[kPotHardwareCount] = {
    {"K1", "Time", "Not dimensioned in core PCB", kPotDirectAdc, 7U, 2U, 18U, 'A', 4U, kNoMuxChannel},
    {"K2", "Density", "Not dimensioned in core PCB", kPotDirectAdc, 8U, 2U, 19U, 'A', 5U, kNoMuxChannel},
    {"K3", "Pitch", "Not dimensioned in core PCB", kPotDirectAdc, 9U, 2U, 3U, 'A', 6U, kNoMuxChannel},
    {"K4", "Size", "Not dimensioned in core PCB", kPotDirectAdc, 10U, 2U, 7U, 'A', 7U, kNoMuxChannel},
    {"K5", "Shape", "Not dimensioned in core PCB", kPotDirectAdc, 11U, 2U, 4U, 'C', 4U, kNoMuxChannel},
    {"MUX1", "4051 X0", "Not dimensioned in core PCB", kPotMux4051, 0U, 3U, 1U, 'C', 3U, 0U},
    {"MUX2", "4051 X1", "Not dimensioned in core PCB", kPotMux4051, 1U, 3U, 1U, 'C', 3U, 1U},
    {"MUX3", "4051 X2", "Not dimensioned in core PCB", kPotMux4051, 2U, 3U, 1U, 'C', 3U, 2U},
    {"MUX4", "4051 X3", "Not dimensioned in core PCB", kPotMux4051, 3U, 3U, 1U, 'C', 3U, 3U},
    {"MUX5", "4051 X4", "Not dimensioned in core PCB", kPotMux4051, 4U, 3U, 1U, 'C', 3U, 4U},
    {"MUX6", "4051 X5", "Not dimensioned in core PCB", kPotMux4051, 5U, 3U, 1U, 'C', 3U, 5U},
    {"MUX7", "4051 X6", "Not dimensioned in core PCB", kPotMux4051, 6U, 3U, 1U, 'C', 3U, 6U},
};

inline const PotHardwareChannel* PotHardwareAtPhysicalIndex(
    std::size_t index) noexcept {
  return index < kPotHardwareCount ? &kPotHardwareMap[index] : nullptr;
}

inline std::size_t PotScanIndexForPhysicalIndex(std::size_t index) noexcept {
  const PotHardwareChannel* channel = PotHardwareAtPhysicalIndex(index);
  return channel == nullptr ? kPotHardwareCount : channel->scan_index;
}

inline float NormalizePotAdc(std::uint16_t raw) noexcept {
  return static_cast<float>(raw) / 65536.0f;
}

/** Reorders the ADC scan buffer into the fixed panel order used by WS2812. */
inline bool BuildPhysicalPotValues(const float* scan_order,
                                   std::size_t scan_count,
                                   float* physical_order,
                                   std::size_t physical_count) noexcept {
  if (scan_order == nullptr || physical_order == nullptr ||
      scan_count < kPotHardwareCount ||
      physical_count < kPotHardwareCount) {
    return false;
  }
  for (std::size_t i = 0U; i < kPotHardwareCount; ++i) {
    physical_order[i] = scan_order[kPotHardwareMap[i].scan_index];
  }
  return true;
}

/** Formats one physical pot using the common GOHO CDC hardware identity. */
inline bool FormatPotMonitorLine(const PotHardwareChannel& channel,
                                 std::uint16_t raw,
                                 const char* module_function,
                                 char* output,
                                 std::size_t capacity) noexcept {
  if (output == nullptr || capacity == 0U || module_function == nullptr) {
    return false;
  }
  int written = 0;
  if (channel.bank == kPotDirectAdc) {
    written = std::snprintf(output, capacity,
        "%s src=ADC%u_CH%u/P%c%u raw=%u norm=%.4f function=%s",
        channel.hardware_id, static_cast<unsigned>(channel.adc_number),
        static_cast<unsigned>(channel.adc_channel), channel.gpio_port,
        static_cast<unsigned>(channel.gpio_pin), static_cast<unsigned>(raw),
        NormalizePotAdc(raw), module_function);
  } else {
    written = std::snprintf(output, capacity,
        "%s src=ADC%u_CH%u/P%c%u/X%u raw=%u norm=%.4f function=%s",
        channel.hardware_id, static_cast<unsigned>(channel.adc_number),
        static_cast<unsigned>(channel.adc_channel), channel.gpio_port,
        static_cast<unsigned>(channel.gpio_pin),
        static_cast<unsigned>(channel.mux_channel), static_cast<unsigned>(raw),
        NormalizePotAdc(raw), module_function);
  }
  return written >= 0 && static_cast<std::size_t>(written) < capacity;
}

static const char* const kCvHardwareNames[6] = {
    "Assign", "Density", "Pitch", "Time", "Size", "Shape"};
static const bool kCvHardwareHasProbe[6] = {
    false, true, true, true, true, true};

/** Formats CV data without presenting uncalibrated ADC data as volts. */
inline bool FormatCvMonitorLine(std::size_t channel,
                                std::uint16_t raw,
                                float board_normalized,
                                float calibrated_normalized,
                                bool probe_known,
                                bool probe_connected,
                                char* output,
                                std::size_t capacity) noexcept {
  if (channel >= 6U || output == nullptr || capacity == 0U) return false;
  int written = 0;
  if (kCvHardwareHasProbe[channel]) {
    written = probe_known
        ? std::snprintf(output, capacity,
            "CV%u %s raw=%u adc=%.4f board=%.4f calibrated=%.4f probe=%u",
            static_cast<unsigned>(channel + 1U), kCvHardwareNames[channel],
            static_cast<unsigned>(raw), NormalizePotAdc(raw), board_normalized,
            calibrated_normalized, probe_connected ? 1U : 0U)
        : std::snprintf(output, capacity,
            "CV%u %s raw=%u adc=%.4f board=%.4f calibrated=%.4f probe=WAIT",
            static_cast<unsigned>(channel + 1U), kCvHardwareNames[channel],
            static_cast<unsigned>(raw), NormalizePotAdc(raw), board_normalized,
            calibrated_normalized);
  } else {
    written = std::snprintf(output, capacity,
        "CV%u %s raw=%u adc=%.4f board=%.4f calibrated=%.4f probe=N/A",
        static_cast<unsigned>(channel + 1U), kCvHardwareNames[channel],
        static_cast<unsigned>(raw), NormalizePotAdc(raw), board_normalized,
        calibrated_normalized);
  }
  return written >= 0 && static_cast<std::size_t>(written) < capacity;
}

inline bool ValidatePotHardwareMap() noexcept {
  bool scan_seen[kPotHardwareCount] = {};
  for (std::size_t i = 0U; i < kPotHardwareCount; ++i) {
    const PotHardwareChannel& channel = kPotHardwareMap[i];
    if (channel.hardware_id == nullptr || channel.board_signal == nullptr ||
        channel.physical_position == nullptr ||
        channel.scan_index >= kPotHardwareCount || scan_seen[channel.scan_index]) {
      return false;
    }
    scan_seen[channel.scan_index] = true;
    if (i < kDirectPotHardwareCount && channel.bank != kPotDirectAdc) {
      return false;
    }
    if (i >= kDirectPotHardwareCount && channel.bank != kPotMux4051) {
      return false;
    }
  }
  return true;
}

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_POT_HARDWARE_MAP_H_
