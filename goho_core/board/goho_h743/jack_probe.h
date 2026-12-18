#ifndef GOHO_CORE_BOARD_H743_JACK_PROBE_H_
#define GOHO_CORE_BOARD_H743_JACK_PROBE_H_

#include "goho_core/board/goho_h743/jack_probe_tracker.h"

namespace goho {
namespace board {
namespace h743 {

/** Board driver for PE15 probe output and shared jack-state tracking. */
class JackProbe final {
 public:
  bool Init(unsigned prescaler) noexcept;
  void Start() noexcept;
  void Stop() noexcept;
  void Process(bool seed_active, std::int32_t audio_left,
               std::int32_t audio_right,
               const std::uint16_t* cv_adc) noexcept;

  bool normalized(JackProbeChannel channel) const noexcept {
    return tracker_.normalized(channel);
  }
  bool connected(JackProbeChannel channel) const noexcept {
    return tracker_.connected(channel);
  }
  bool decision_ready() const noexcept { return tracker_.decision_ready(); }
  bool mono() const noexcept { return tracker_.mono(); }
  bool no_input() const noexcept { return tracker_.no_input(); }

 private:
  JackProbeTracker tracker_;
};

}  // namespace h743
}  // namespace board
}  // namespace goho

#endif  // GOHO_CORE_BOARD_H743_JACK_PROBE_H_
