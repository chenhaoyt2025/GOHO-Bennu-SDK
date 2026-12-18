#ifndef BEADS_AUDIO_CLOCK_LIFECYCLE_H_
#define BEADS_AUDIO_CLOCK_LIFECYCLE_H_

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace goho {
namespace bennu {

enum class AudioModeAction {
  kNoChange,
  kSwitchAtBlockBoundary,
  kRestartCodec,
};

struct AudioModeRequest {
  bool mode_changed;
  bool codec_initialized;
  bool codec_running;
  bool dma_failed;
  bool processor_reconfigure;
  std::uint32_t current_rate_hz;
  std::uint32_t target_rate_hz;
};

inline AudioModeAction PlanAudioModeTransition(
    const AudioModeRequest& request) noexcept {
  if (!request.mode_changed && !request.processor_reconfigure) {
    return AudioModeAction::kNoChange;
  }
  if (request.mode_changed && request.codec_initialized &&
      request.codec_running && !request.dma_failed &&
      !request.processor_reconfigure && request.current_rate_hz != 0U &&
      request.current_rate_hz == request.target_rate_hz) {
    return AudioModeAction::kSwitchAtBlockBoundary;
  }
  return AudioModeAction::kRestartCodec;
}

template <typename Ops>
AudioModeAction ApplyAudioModeTransition(
    const AudioModeRequest& request,
    bool target_synth_mode,
    bool reset_gain_control,
    Ops& ops) {
  const AudioModeAction action = PlanAudioModeTransition(request);
  if (action == AudioModeAction::kNoChange) {
    ops.CancelPendingModeSwitch();
  } else if (action == AudioModeAction::kSwitchAtBlockBoundary) {
    ops.QueueModeSwitch(target_synth_mode);
  } else {
    ops.CancelPendingModeSwitch();
    ops.RestartCodec(target_synth_mode, request.processor_reconfigure,
                     reset_gain_control);
  }
  return action;
}

class PendingSynthModeSwitch final {
 public:
  PendingSynthModeSwitch() noexcept : pending_(-1) {}

  // The main loop is the sole producer; the audio block callback is the sole
  // consumer. A 32-bit atomic keeps the hand-off lock-free on Cortex-M7.
  void Request(bool target_synth_mode, bool current_synth_mode) noexcept {
    pending_.store(target_synth_mode == current_synth_mode
                       ? -1
                       : (target_synth_mode ? 1 : 0),
                   std::memory_order_release);
  }

  void Cancel() noexcept {
    pending_.store(-1, std::memory_order_release);
  }

  bool Take(bool* target_synth_mode) noexcept {
    if (target_synth_mode == nullptr) return false;
    const std::int32_t pending = pending_.exchange(-1, std::memory_order_acq_rel);
    if (pending < 0) return false;
    *target_synth_mode = pending != 0;
    return true;
  }

 private:
  std::atomic<std::int32_t> pending_;
};

template <typename Ops>
void StopCodecWithInvalidClock(Ops& ops) {
  ops.SetAudioClockRate(0U);
  ops.StopCodec();
}

template <typename Ops>
bool StartCodecWithClock(Ops& ops, std::uint32_t rate_hz) {
  ops.SetAudioClockRate(0U);
  const bool started = ops.StartCodec(rate_hz);
  ops.SetAudioClockRate(started ? rate_hz : 0U);
  return started;
}

// Keep DAC muting and USB Capture supply aligned to the actual callback.
template <typename Frame, typename Submit>
inline void SubmitTransitionSilence(Frame* out, std::size_t size,
                                    Submit submit) noexcept {
  for (std::size_t i = 0; i < size; ++i) out[i] = Frame{};
  submit(out, size);
}

inline bool NoInputSynthTimeoutExpired(std::uint32_t now_ms,
                                       std::uint32_t start_ms) noexcept {
  return start_ms != 0U &&
      static_cast<std::uint32_t>(now_ms - start_ms) >= 10000U;
}

}  // namespace bennu
}  // namespace goho

#endif  // BEADS_AUDIO_CLOCK_LIFECYCLE_H_
