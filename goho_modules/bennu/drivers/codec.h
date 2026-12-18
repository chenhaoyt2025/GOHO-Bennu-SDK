#ifndef BEADS_DRIVERS_CODEC_H_
#define BEADS_DRIVERS_CODEC_H_

#include <cstddef>

#include "goho_core/board/goho_h743/audio_runtime.h"
#include "goho_core/board/goho_h743/pins.h"

namespace beads {

const std::size_t kMaxCodecBlockSize =
    goho::board::h743::AudioRuntime::kMaxBlockSize;

/** BEADS event adapter over the shared GOHO H743 audio runtime. */
class Codec final {
 public:
  typedef goho::board::h743::AudioRuntime::Frame Frame;

  enum Event {
    EVENT_NONE,
    EVENT_SEED,
    EVENT_FREEZE,
  };

  typedef void (*FillBufferCallback)(const Event* events,
                                     const Frame* input,
                                     Frame* output,
                                     std::size_t frames);

  Codec() noexcept : callback_(NULL), events_{} { }
  ~Codec() = default;

  bool Init() noexcept;
  bool Start(std::int32_t sample_rate_hz,
             std::size_t block_size,
             FillBufferCallback callback = NULL) noexcept;
  void Stop() noexcept;

  static Codec* GetInstance() noexcept { return instance_; }
  bool dma_failed() const noexcept { return runtime_.dma_failed(); }
  bool initialized() const noexcept { return runtime_.initialized(); }
  bool running() const noexcept { return runtime_.running(); }

  Codec(const Codec&) = delete;
  Codec& operator=(const Codec&) = delete;

 private:
  static void ProcessBlock(void* context,
                           const std::uint32_t* gpio_samples,
                           const Frame* input,
                           Frame* output,
                           std::size_t frames) noexcept;

  static Codec* instance_;
  goho::board::h743::AudioRuntime runtime_;
  FillBufferCallback callback_;
  Event events_[kMaxCodecBlockSize];
};

}  // namespace beads

#endif  // BEADS_DRIVERS_CODEC_H_
