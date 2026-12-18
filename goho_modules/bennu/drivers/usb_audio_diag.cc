#include "bennu/drivers/usb_audio_diag.h"

#ifdef GOHO_BENNU_USB_AUDIO_DIAG

#include <algorithm>
#include <cstdio>
#include <cinttypes>

#include "bennu/drivers/usb_audio.h"
#include "goho_core/usb/usb_cdc.h"
#ifdef GOHO_BENNU_SAMPLE_TRACE
#include "bennu/drivers/usb_audio_sample_trace.h"
#endif
#include "stm32h7xx_hal.h"

namespace beads {
namespace usb_diag {
namespace {

struct AudioStats {
  std::uint32_t callbacks;
  std::uint32_t frames;
  std::uint32_t max_cycles;
  std::uint32_t max_gap_cycles;
  std::uint32_t sai_flag_events;
  std::uint32_t dma_flag_events;
  std::uint32_t starts;
  std::uint32_t stops;
  std::uint32_t nominal_hz;
};

struct RingStats {
  std::uint32_t input, output, under, zero, over, drop;
};

struct Watermark {
  std::uint32_t low = 2048;
  std::uint32_t high = 0;
  void Sample(std::uint32_t count) {
    if (count < low) low = count;
    if (count > high) high = count;
  }
};

struct EndpointStats {
  std::uint32_t packets, frames;
  std::uint32_t lengths[6];  // 0, 188, 192, 196, other, unknown
  std::uint32_t incomplete;
  std::uint32_t status[4];  // OK, BUSY, EMEM, FAIL (includes unknown)
  std::uint32_t starts, stops, restarts;
};

AudioStats audio;
RingStats playback, capture;
Watermark block_playback, block_capture, usb_playback, usb_capture;
EndpointStats tx, rx;
std::uint32_t ring_starts, ring_stops;
bool playback_empty;
bool tx_alt, rx_alt, tx_pending, tx_interrupted;
bool tx_ever_started, rx_ever_started;
std::uint32_t tx_bytes, tx_interrupted_tick, tx_recovered, tx_max_recovery_ms;
std::uint32_t capture_paused_frames, tx_start_level;
#ifdef GOHO_BENNU_CAPTURE_SYNC
std::uint32_t capture_wait_packets, capture_starvations;
#endif
std::uint32_t resets, suspends, resumes;
std::uint32_t previous_cycle;
std::uint32_t previous_tick;
std::uint32_t previous_sai_flags;
std::uint32_t previous_dma_flags;
bool have_previous_cycle;
bool dwt_initialized;
std::uint32_t window_start;

struct Report {
  AudioStats audio;
  RingStats rings[2];
  EndpointStats endpoints[2];  // OUT, IN
  std::uint32_t level[2], low[2], high[2];
  std::uint32_t media, now, window_ms, cpu_hz, lock_cycles, dwt;
  std::uint32_t ring_starts, ring_stops, rx_alt, tx_alt, tx_waiting;
  std::uint32_t tx_recovered, tx_max_ms, tx_pending_ms;
  std::uint32_t resets, suspends, resumes, paused_frames, tx_start_level;
  std::uint32_t sai_flags, dma_flags;
#ifdef GOHO_BENNU_CAPTURE_SYNC
  std::uint32_t capture_wait, capture_starvations;
#endif
};

Report report;
std::uint32_t sequence;
unsigned next_part = 6;

void ResetWindow(std::uint32_t now) {
  const auto nominal = audio.nominal_hz;
  audio = {};
  audio.nominal_hz = nominal;
  playback = {};
  capture = {};
  tx = {};
  rx = {};
  block_playback = {};
  block_capture = {};
  usb_playback = {};
  usb_capture = {};
  ring_starts = ring_stops = 0;
  tx_recovered = tx_max_recovery_ms = 0;
  capture_paused_frames = 0;
#ifdef GOHO_BENNU_CAPTURE_SYNC
  capture_wait_packets = capture_starvations = 0;
#endif
  resets = suspends = resumes = 0;
  have_previous_cycle = false;
  playback_empty = false;
  window_start = now;
}

void ReadErrorFlags() {
  const auto sai = (SAI1_Block_A->SR & SAI_xSR_OVRUDR) |
      ((SAI1_Block_B->SR & SAI_xSR_OVRUDR) << 8U);
  // Codec DAC, ADC and GPIO DMA streams are DMA1 streams 0, 1 and 6.
  const auto dma = (DMA1->LISR & (DMA_LISR_TEIF0 | DMA_LISR_DMEIF0 |
                                 DMA_LISR_TEIF1 | DMA_LISR_DMEIF1)) |
      (DMA1->HISR & (DMA_HISR_TEIF6 | DMA_HISR_DMEIF6));
  audio.sai_flag_events += (sai & ~previous_sai_flags) != 0;
  audio.dma_flag_events += (dma & ~previous_dma_flags) != 0;
  previous_sai_flags = sai;
  previous_dma_flags = dma;
}

}  // namespace

void CodecStarting() {
  if (!dwt_initialized) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    dwt_initialized = true;
  }
  have_previous_cycle = false;
}

void CodecStarted(std::uint32_t rate) {
  audio.nominal_hz = rate;
  ++audio.starts;
}

void CodecStopped() {
  audio.nominal_hz = 0U;
  ++audio.stops;
}

std::uint32_t AudioBegin() { return DWT->CYCCNT; }

void AudioEnd(std::uint32_t cycle, std::uint32_t frames) {
  const auto elapsed = DWT->CYCCNT - cycle;
  const auto now = HAL_GetTick();
  const auto gap = cycle - previous_cycle;
  // At 400 MHz the 32-bit counter wraps in roughly 10.7 s.
  if (have_previous_cycle && (now - previous_tick) < 10000U &&
      gap > audio.max_gap_cycles) {
    audio.max_gap_cycles = gap;
  }
  if (elapsed > audio.max_cycles) audio.max_cycles = elapsed;
  have_previous_cycle = true;
  previous_cycle = cycle;
  previous_tick = now;
  ++audio.callbacks;
  audio.frames += frames;
  ReadErrorFlags();
  block_playback.Sample(UsbAudio::PlaybackLevel());
  block_capture.Sample(UsbAudio::CaptureLevel());
}

void RingStart() { ++ring_starts; }
void RingStop() { ++ring_stops; }

void PlaybackInput(std::uint32_t frames, std::uint32_t dropped) {
  playback.input += frames;
  playback.over += dropped != 0;
  playback.drop += dropped;
  usb_playback.Sample(UsbAudio::PlaybackLevel());
}

void PlaybackPop(bool frame) {
  playback.output += frame;
  playback.zero += !frame;
  playback.under += !frame && !playback_empty;
  playback_empty = !frame;
}

void CaptureInput(std::uint32_t frames, std::uint32_t dropped) {
  capture.input += frames;
  capture.over += dropped != 0;
  capture.drop += dropped;
  if (!tx_alt) capture_paused_frames += frames;
}

void CaptureOutput(std::uint32_t frames, std::uint32_t missing) {
  capture.output += frames - missing;
  capture.zero += missing;
  capture.under += missing != 0;
  usb_capture.Sample(UsbAudio::CaptureLevel());
}

#ifdef GOHO_BENNU_CAPTURE_SYNC
void CaptureWait(bool starvation) {
  ++capture_wait_packets;
  capture_starvations += starvation;
}
#endif

void UsbPacket(bool input, std::uint32_t bytes) {
  auto& ep = input ? tx : rx;
  ++ep.packets;
  if (input) {
    if (tx_interrupted) {
      const auto delay = HAL_GetTick() - tx_interrupted_tick;
      if (delay > tx_max_recovery_ms) tx_max_recovery_ms = delay;
      ++tx_recovered;
      tx_interrupted = false;
    }
    if (!tx_pending) {
      ++ep.lengths[5];
      return;
    }
    bytes = tx_bytes;
    tx_pending = false;
  }
  ep.frames += bytes / 4U;
  const unsigned bucket = bytes == 192 ? 2 : bytes == 188 ? 1 :
      bytes == 196 ? 3 : bytes == 0 ? 0 : 4;
  ++ep.lengths[bucket];
}

void UsbSubmit(bool input, std::uint32_t status, std::uint32_t bytes) {
  auto& ep = input ? tx : rx;
  ++ep.status[status < 3U ? status : 3U];
  if (input && status == 0) {
    tx_bytes = bytes;
    tx_pending = true;
  }
}

void UsbIncomplete(bool input) {
  ++(input ? tx : rx).incomplete;
  if (input) {
    if (!tx_interrupted) tx_interrupted_tick = HAL_GetTick();
    tx_interrupted = true;
  }
}

void UsbAlt(bool input, bool enabled) {
  auto& alt = input ? tx_alt : rx_alt;
  auto& ep = input ? tx : rx;
  if (alt != enabled) {
    if (enabled) {
      auto& ever_started = input ? tx_ever_started : rx_ever_started;
      ++ep.starts;
      ep.restarts += ever_started;
      ever_started = true;
      if (input) tx_start_level = UsbAudio::CaptureLevel();
    } else {
      ++ep.stops;
    }
    alt = enabled;
  }
}

void UsbReset() {
  ++resets;
  UsbAlt(true, false);
  UsbAlt(false, false);
  tx_pending = false;
  tx_interrupted = false;
}

void UsbSuspend(bool suspended) { ++(suspended ? suspends : resumes); }

void Snapshot(std::uint32_t media, bool reset) {
  if (next_part < 6) return;
  // Freeze producers only during the bounded copy. No formatting or USB calls
  // occur with interrupts masked, and reset never changes transport state.
  const auto primask = __get_PRIMASK();
  __disable_irq();
  const auto start = DWT->CYCCNT;
  const auto now = HAL_GetTick();
  ReadErrorFlags();  // Sample sticky errors even if the audio callback stopped.
  if (reset) ResetWindow(now);
  report.audio = audio;
  report.rings[0] = playback;
  report.rings[1] = capture;
  report.endpoints[0] = rx;
  report.endpoints[1] = tx;
  report.level[0] = UsbAudio::PlaybackLevel();
  report.level[1] = UsbAudio::CaptureLevel();
  report.low[0] = std::min(report.level[0], std::min(block_playback.low, usb_playback.low));
  report.low[1] = std::min(report.level[1], std::min(block_capture.low, usb_capture.low));
  report.high[0] = std::max(report.level[0], std::max(block_playback.high, usb_playback.high));
  report.high[1] = std::max(report.level[1], std::max(block_capture.high, usb_capture.high));
  block_playback.Sample(report.level[0]);
  block_capture.Sample(report.level[1]);
  report.media = media;
  report.now = now;
  report.window_ms = now - window_start;
  report.cpu_hz = SystemCoreClock;
  report.dwt = (DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) != 0;
  report.ring_starts = ring_starts;
  report.ring_stops = ring_stops;
  report.rx_alt = rx_alt;
  report.tx_alt = tx_alt;
  report.tx_waiting = tx_interrupted;
  report.tx_recovered = tx_recovered;
  report.tx_max_ms = tx_max_recovery_ms;
  report.tx_pending_ms = tx_interrupted ? now - tx_interrupted_tick : 0;
  report.resets = resets;
  report.suspends = suspends;
  report.resumes = resumes;
  report.paused_frames = capture_paused_frames;
  report.tx_start_level = tx_start_level;
  report.sai_flags = previous_sai_flags;
  report.dma_flags = previous_dma_flags;
#ifdef GOHO_BENNU_CAPTURE_SYNC
  report.capture_wait = capture_wait_packets;
  report.capture_starvations = capture_starvations;
#endif
  report.lock_cycles = DWT->CYCCNT - start;
  __set_PRIMASK(primask);
  ++sequence;
  next_part = 0;
}

void Poll(goho::usb::Cdc& cdc) {
#ifdef GOHO_BENNU_SAMPLE_TRACE
  if (usb_trace::PollExport(cdc)) return;
#endif
  if (next_part >= 6) return;
  if (!cdc.configured()) {
    next_part = 6;
    return;
  }
  char line[420];
  const int prefix = std::snprintf(line, sizeof(line), "UAD %lu %u ",
                                  static_cast<unsigned long>(sequence), next_part);
  char* data = line + prefix;
  const auto room = sizeof(line) - prefix;
  int count;
  if (next_part == 0) {
    const auto& a = report.audio;
    count = std::snprintf(data, room,
        "ms=%" PRIu32 " win_ms=%" PRIu32 " media=%" PRIu32 " codec_hz=%" PRIu32 " callbacks=%" PRIu32 " frames=%" PRIu32 " "
        "cpu_hz=%" PRIu32 " dwt=%" PRIu32 " max_cycles=%" PRIu32 " gap_cycles=%" PRIu32 " lock_cycles=%" PRIu32 " "
        "codec_start=%" PRIu32 " codec_stop=%" PRIu32 " sai_events=%" PRIu32 " dma_events=%" PRIu32 " "
        "sai_flags=%" PRIu32 " dma_flags=%" PRIu32 "\r\n",
        report.now, report.window_ms, report.media, a.nominal_hz,
        a.callbacks, a.frames, report.cpu_hz, report.dwt, a.max_cycles,
        a.max_gap_cycles, report.lock_cycles, a.starts, a.stops,
        a.sai_flag_events, a.dma_flag_events, report.sai_flags, report.dma_flags);
  } else if (next_part <= 2) {
    const auto i = next_part - 1;
    const auto& r = report.rings[i];
    count = std::snprintf(data, room,
        "level=%" PRIu32 " low=%" PRIu32 " high=%" PRIu32 " input=%" PRIu32 " output=%" PRIu32 " under=%" PRIu32 " zero=%" PRIu32 " over=%" PRIu32 " drop=%" PRIu32 "\r\n",
        report.level[i], report.low[i], report.high[i], r.input, r.output,
        r.under, r.zero, r.over, r.drop);
  } else if (next_part <= 4) {
    const auto& e = report.endpoints[next_part - 3];
    count = std::snprintf(data, room,
        "packets=%" PRIu32 " frames=%" PRIu32 " n0=%" PRIu32 " n188=%" PRIu32 " n192=%" PRIu32 " n196=%" PRIu32 " other=%" PRIu32 " unknown=%" PRIu32 " "
        "incomplete=%" PRIu32 " ok=%" PRIu32 " busy=%" PRIu32 " emem=%" PRIu32 " fail=%" PRIu32 " start=%" PRIu32 " stop=%" PRIu32 " restart=%" PRIu32 "\r\n",
        e.packets, e.frames, e.lengths[0], e.lengths[1], e.lengths[2], e.lengths[3],
        e.lengths[4], e.lengths[5], e.incomplete, e.status[0], e.status[1],
        e.status[2], e.status[3], e.starts, e.stops, e.restarts);
  } else {
    count = std::snprintf(data, room,
        "ring_start=%" PRIu32 " ring_stop=%" PRIu32 " out_alt=%" PRIu32 " in_alt=%" PRIu32 " in_wait=%" PRIu32 " "
        "in_recovered=%" PRIu32 " in_max_ms=%" PRIu32 " in_pending_ms=%" PRIu32 " resets=%" PRIu32 " suspends=%" PRIu32 " "
        "resumes=%" PRIu32 " capture_paused_frames=%" PRIu32 " in_start_level=%" PRIu32
#ifdef GOHO_BENNU_CAPTURE_SYNC
        " cap_wait=%" PRIu32 " cap_starve=%" PRIu32
#endif
        "\r\n",
        report.ring_starts, report.ring_stops, report.rx_alt, report.tx_alt,
        report.tx_waiting, report.tx_recovered, report.tx_max_ms, report.tx_pending_ms,
        report.resets, report.suspends, report.resumes, report.paused_frames,
        report.tx_start_level
#ifdef GOHO_BENNU_CAPTURE_SYNC
        , report.capture_wait, report.capture_starvations
#endif
        );
  }
  if (count < 0 || static_cast<size_t>(count) >= room) {
    next_part = 6;
    return;
  }
  if (cdc.TryWriteRecord(line, prefix + count)) ++next_part;
}

}  // namespace usb_diag
}  // namespace beads
#endif
