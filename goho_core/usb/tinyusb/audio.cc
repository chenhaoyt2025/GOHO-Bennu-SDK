// GOHO UAC2 data/control adaptation based on libDaisy's TinyUSB_Audio example
// at 8452b721e5710d86f9bb39a384ae6074bb2c6562. Original MIT notice is in
// LICENSE-libDaisy; GOHO changes are identified in the SDK provenance notice.
#include "audio.h"
#if defined(GOHO_BENNU_BUILD)
#include "stream_observation.h"
#endif
#include <string.h>

#include <math.h>
#include "device/dcd.h"
#if defined(GOHO_BENNU_TINYUSB_TRACE)
#include "audio_trace.h"
#include "stm32h7xx_hal.h"
#endif

#include "audio_src.h"
#include "tusb.h"
#include "usb_descriptors.h"



namespace
{
constexpr uint32_t kSampleRate = GOHO_UAC2_SAMPLE_RATE;
constexpr uint8_t  kPlaybackFunction = 0;
constexpr uint8_t  kCaptureFunction  = 1;
constexpr size_t   kChannels   = GOHO_UAC2_N_CHANNELS;
constexpr size_t   kFrameBytes = kChannels * GOHO_UAC2_BYTES_PER_SAMPLE; // 8

// One audio block is one USB frame: 48 frames, 1 ms.
constexpr size_t kBlockFrames = kSampleRate / 1000;


// Playback starts once this much is buffered, about 2 ms. It matches the
// level TinyUSB's feedback aims for (half the FIFO).
constexpr size_t kPlaybackStartBytes
    = CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ / 2 / kFrameBytes * kFrameBytes;

// Stream state crosses the TinyUSB task/audio interrupt boundary.
std::uint32_t out_streaming = 0U; // host is sending playback
std::uint32_t in_streaming  = 0U; // host is reading recording
std::uint32_t playback_generation = 1U;
std::uint32_t capture_generation = 1U;
#if defined(GOHO_BENNU_BUILD)
std::uint32_t observed_streams = 0U;
static_assert(__atomic_always_lock_free(sizeof(observed_streams), nullptr),
              "USB stream observation must be lock-free");

void ObserveStreamChange(bool capture, bool open) noexcept {
    using goho::usb::StreamObservation;
    std::uint32_t current = __atomic_load_n(&observed_streams, __ATOMIC_RELAXED);
    while (true) {
        const StreamObservation old{current};
        const std::uint32_t next =
            (capture ? old.WithCapture(open) : old.WithPlayback(open)).bits;
        if (next == current ||
            __atomic_compare_exchange_n(&observed_streams, &current, next,
                                        false, __ATOMIC_RELEASE,
                                        __ATOMIC_RELAXED))
            return;
    }
}

#endif  // GOHO_BENNU_BUILD

// Running totals, written only in the audio interrupt.
volatile uint32_t underruns = 0;
volatile uint32_t overruns  = 0;

// Playback mute and volume (the feature unit). The host reads and sets them
// in UAC2 units: volume in 1/256 dB, from -60 dB to 0 dB in 1 dB steps.
constexpr int16_t kVolumeMin  = -60 * 256;
constexpr int16_t kVolumeMax  = 0;
constexpr int16_t kVolumeStep = 256;
int16_t           volume      = kVolumeMax; // thread context only
bool              mute        = false;      // thread context only

// Linear playback gain set by the host feature unit.
volatile float target_gain = 1.0f;

void UpdateGain()
{
    target_gain = mute ? 0.0f : powf(10.0f, (float)volume / (256.0f * 20.0f));
}

//--------------------------------------------------------------------+
} // namespace

namespace {
std::uint32_t engine_rate_hz = 0U;
bool playing = false;
// The codec callback timestamps consumed PCM, including digital silence.
constexpr uint32_t kPlaybackHoldMs = 100;
std::uint32_t playback_received = 0U;
std::uint32_t playback_last_ms = 0U;

goho::usb::detail::RationalFir playback_src;
goho::usb::detail::RationalFir capture_src;
goho::audio::PcmFrame capture_src_scratch[96];
std::uint32_t playback_src_generation = 0U;
std::uint32_t capture_src_generation = 0U;
std::uint32_t playback_src_rate = 0U;
std::uint32_t capture_src_rate = 0U;
bool PlaybackStreamOpen();
bool CaptureStreamOpen();
std::uint32_t EngineRate();

#if defined(GOHO_BENNU_TINYUSB_TRACE)
struct TraceCounters {
    uint32_t armed;
    uint32_t encoding;
    uint32_t invalid_rate;
    uint32_t session_id;
    uint32_t sequence;
    uint32_t generated_frames;
    uint32_t fifo_requested_bytes;
    uint32_t fifo_accepted_bytes;
    uint32_t fifo_rejected_frames;
    uint32_t fifo_partial_bytes;
    uint32_t fifo_current_bytes;
    uint32_t fifo_min_bytes;
    uint32_t fifo_max_bytes;
    uint32_t capture_starts;
    uint32_t capture_stops;
    uint32_t playback_starts;
    uint32_t playback_stops;
    uint32_t dcd_submit_count;
    uint32_t dcd_submit_bytes;
    uint32_t dcd_submit_failures;
    uint32_t last_submit_ms;
    uint32_t last_submit_bytes;
    uint32_t last_submit_ok;
    uint32_t dcd_completion_count;
    uint32_t dcd_completion_bytes;
    uint32_t dcd_completion_failures;
    uint32_t dcd_completion_zero_bytes;
    uint32_t last_completion_ms;
    uint32_t last_completion_bytes;
    uint32_t last_completion_result;
    uint32_t audio_done_count;
    uint32_t audio_done_bytes;
    uint32_t usb_task_calls;
    uint32_t usb_task_max_gap_ms;
    uint32_t usb_task_last_ms;
    uint32_t usb_task_has_last;
    uint32_t snapshot_count;
    uint32_t snapshot_overflow;
    uint32_t export_failures;
    uint32_t session_counter;
    uint32_t last_snapshot_ms;
    goho::usb::trace::Snapshot snapshots[goho::usb::trace::kSnapshotCapacity];
};

TraceCounters trace_counters = {};

uint32_t TraceLoad(const uint32_t* value) {
    return __atomic_load_n(value, __ATOMIC_RELAXED);
}

void TraceStore(uint32_t* value, uint32_t next) {
    __atomic_store_n(value, next, __ATOMIC_RELAXED);
}

void TraceAdd(uint32_t* value, uint32_t amount) {
    __atomic_fetch_add(value, amount, __ATOMIC_RELAXED);
}

void TraceMax(uint32_t* value, uint32_t candidate) {
    uint32_t current = TraceLoad(value);
    while (current < candidate &&
           !__atomic_compare_exchange_n(value, &current, candidate, true,
                                        __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
    }
}

void TraceMin(uint32_t* value, uint32_t candidate) {
    uint32_t current = TraceLoad(value);
    while (current > candidate &&
           !__atomic_compare_exchange_n(value, &current, candidate, true,
                                        __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
    }
}

void TraceRecordFifo(uint32_t requested_bytes, uint32_t accepted_bytes,
                     uint32_t frames, uint32_t occupancy_bytes) {
    TraceAdd(&trace_counters.fifo_requested_bytes, requested_bytes);
    TraceAdd(&trace_counters.fifo_accepted_bytes, accepted_bytes);
    TraceAdd(&trace_counters.fifo_rejected_frames,
             frames - accepted_bytes / kFrameBytes);
    TraceAdd(&trace_counters.fifo_partial_bytes,
             accepted_bytes % kFrameBytes);
    TraceStore(&trace_counters.fifo_current_bytes, occupancy_bytes);
    TraceMin(&trace_counters.fifo_min_bytes, occupancy_bytes);
    TraceMax(&trace_counters.fifo_max_bytes, occupancy_bytes);
}

void TraceWriteCapture(const goho::audio::PcmFrame* input, size_t frames) {
    (void)input;
    const uint32_t start = TraceLoad(&trace_counters.sequence) &
                           goho::usb::trace::kSequenceMask;
    TraceStore(&trace_counters.sequence,
               (start + static_cast<uint32_t>(frames)) &
                   goho::usb::trace::kSequenceMask);
    TraceAdd(&trace_counters.generated_frames, static_cast<uint32_t>(frames));

    uint32_t block[kBlockFrames * kChannels];
    for (size_t frame = 0U; frame < frames; ++frame) {
        const goho::usb::trace::PcmFrame encoded =
            goho::usb::trace::EncodeSequence(
                (start + static_cast<uint32_t>(frame)) &
                goho::usb::trace::kSequenceMask);
        block[frame * kChannels] = static_cast<uint32_t>(encoded.left);
        block[frame * kChannels + 1U] = static_cast<uint32_t>(encoded.right);
    }

    const uint32_t requested = static_cast<uint32_t>(frames * kFrameBytes);
    auto* fifo = tud_audio_n_get_ep_in_ff(kCaptureFunction);
    uint32_t accepted = 0U;
    if (fifo != nullptr && tu_fifo_remaining(fifo) >= requested) {
        accepted = tud_audio_n_write(kCaptureFunction, block, requested);
    }
    if (accepted != requested) ++overruns;
    TraceRecordFifo(requested, accepted, static_cast<uint32_t>(frames),
                    fifo == nullptr ? 0U : tu_fifo_count(fifo));
}

void TraceRecordStream(bool capture, bool enabled) {
    if (capture) {
        TraceAdd(enabled ? &trace_counters.capture_starts
                         : &trace_counters.capture_stops, 1U);
    } else {
        TraceAdd(enabled ? &trace_counters.playback_starts
                         : &trace_counters.playback_stops, 1U);
    }
}

void TraceSnapshot(uint32_t now) {
    const uint32_t count = TraceLoad(&trace_counters.snapshot_count);
    if (count >= goho::usb::trace::kSnapshotCapacity) {
        TraceStore(&trace_counters.snapshot_overflow, 1U);
        return;
    }
    goho::usb::trace::Snapshot snapshot = {};
    snapshot.tick_ms = now;
    snapshot.engine_rate_hz = EngineRate();
    snapshot.capture_generation = __atomic_load_n(&capture_generation,
                                                    __ATOMIC_ACQUIRE);
    snapshot.playback_generation = __atomic_load_n(&playback_generation,
                                                    __ATOMIC_ACQUIRE);
    snapshot.capture_open = CaptureStreamOpen() ? 1U : 0U;
    snapshot.playback_open = PlaybackStreamOpen() ? 1U : 0U;
    snapshot.generated_frames = TraceLoad(&trace_counters.generated_frames);
    snapshot.fifo_requested_bytes = TraceLoad(&trace_counters.fifo_requested_bytes);
    snapshot.fifo_accepted_bytes = TraceLoad(&trace_counters.fifo_accepted_bytes);
    snapshot.fifo_rejected_frames = TraceLoad(&trace_counters.fifo_rejected_frames);
    snapshot.fifo_partial_bytes = TraceLoad(&trace_counters.fifo_partial_bytes);
    snapshot.fifo_current_bytes = TraceLoad(&trace_counters.fifo_current_bytes);
    snapshot.fifo_min_bytes = TraceLoad(&trace_counters.fifo_min_bytes);
    snapshot.fifo_max_bytes = TraceLoad(&trace_counters.fifo_max_bytes);
    if (snapshot.fifo_min_bytes == UINT32_MAX) snapshot.fifo_min_bytes = 0U;
    snapshot.dcd_submit_count = TraceLoad(&trace_counters.dcd_submit_count);
    snapshot.dcd_submit_bytes = TraceLoad(&trace_counters.dcd_submit_bytes);
    snapshot.dcd_submit_failures = TraceLoad(&trace_counters.dcd_submit_failures);
    snapshot.last_submit_ms = TraceLoad(&trace_counters.last_submit_ms);
    snapshot.last_submit_bytes = TraceLoad(&trace_counters.last_submit_bytes);
    snapshot.last_submit_ok = TraceLoad(&trace_counters.last_submit_ok);
    snapshot.dcd_completion_count = TraceLoad(&trace_counters.dcd_completion_count);
    snapshot.dcd_completion_bytes = TraceLoad(&trace_counters.dcd_completion_bytes);
    snapshot.dcd_completion_failures = TraceLoad(&trace_counters.dcd_completion_failures);
    snapshot.dcd_completion_zero_bytes = TraceLoad(&trace_counters.dcd_completion_zero_bytes);
    snapshot.last_completion_ms = TraceLoad(&trace_counters.last_completion_ms);
    snapshot.last_completion_bytes = TraceLoad(&trace_counters.last_completion_bytes);
    snapshot.last_completion_result = TraceLoad(&trace_counters.last_completion_result);
    snapshot.audio_done_count = TraceLoad(&trace_counters.audio_done_count);
    snapshot.audio_done_bytes = TraceLoad(&trace_counters.audio_done_bytes);
    snapshot.usb_task_calls = TraceLoad(&trace_counters.usb_task_calls);
    snapshot.usb_task_max_gap_ms = TraceLoad(&trace_counters.usb_task_max_gap_ms);
    snapshot.usb_task_last_ms = TraceLoad(&trace_counters.usb_task_last_ms);
    trace_counters.snapshots[count] = snapshot;
    TraceStore(&trace_counters.snapshot_count, count + 1U);
}
#endif

bool IsSupportedEngineRate(std::uint32_t rate) {
    return rate == 24000U || rate == 32000U || rate == kSampleRate;
}

std::uint32_t EngineRate() {
    return __atomic_load_n(&engine_rate_hz, __ATOMIC_ACQUIRE);
}

bool PlaybackStreamOpen() {
    return __atomic_load_n(&out_streaming, __ATOMIC_ACQUIRE) != 0U;
}

bool CaptureStreamOpen() {
    return __atomic_load_n(&in_streaming, __ATOMIC_ACQUIRE) != 0U;
}

void BumpGeneration(std::uint32_t* generation) {
    __atomic_add_fetch(generation, 1U, __ATOMIC_RELEASE);
}

void SetPlaybackStream(bool enabled) {
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    const bool was_open = PlaybackStreamOpen();
#endif
    __atomic_store_n(&out_streaming, 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&playback_received, 0U, __ATOMIC_RELEASE);
    BumpGeneration(&playback_generation);
    __atomic_store_n(&out_streaming, enabled ? 1U : 0U, __ATOMIC_RELEASE);
#if defined(GOHO_BENNU_BUILD)
    ObserveStreamChange(false, enabled);
#endif
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    if (was_open != enabled) TraceRecordStream(false, enabled);
#endif
}

void SetCaptureStream(bool enabled) {
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    const bool was_open = CaptureStreamOpen();
#endif
    __atomic_store_n(&in_streaming, 0U, __ATOMIC_RELEASE);
    BumpGeneration(&capture_generation);
    __atomic_store_n(&in_streaming, enabled ? 1U : 0U, __ATOMIC_RELEASE);
#if defined(GOHO_BENNU_BUILD)
    ObserveStreamChange(true, enabled);
#endif
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    if (was_open != enabled) TraceRecordStream(true, enabled);
#endif
}

void EnsurePlaybackSrc(std::uint32_t rate) {
    const std::uint32_t generation =
        __atomic_load_n(&playback_generation, __ATOMIC_ACQUIRE);
    if (playback_src_generation == generation && playback_src_rate == rate)
        return;
    playback_src.Reset();
    if (rate != kSampleRate) playback_src.Configure(kSampleRate, rate);
    playback_src_generation = generation;
    playback_src_rate = rate;
    playing = false;
}

void EnsureCaptureSrc(std::uint32_t rate) {
    const std::uint32_t generation =
        __atomic_load_n(&capture_generation, __ATOMIC_ACQUIRE);
    if (capture_src_generation == generation && capture_src_rate == rate)
        return;
    capture_src.Reset();
    if (rate != kSampleRate) capture_src.Configure(rate, kSampleRate);
    capture_src_generation = generation;
    capture_src_rate = rate;
}
}
#if defined(GOHO_BENNU_TINYUSB_TRACE)
namespace goho { namespace usb { namespace trace {
bool Arm() {
    if (EngineRate() != kSampleRate || PlaybackStreamOpen() ||
        CaptureStreamOpen()) return false;
    TraceStore(&trace_counters.armed, 0U);
    TraceStore(&trace_counters.encoding, 0U);
    TraceStore(&trace_counters.invalid_rate, 0U);
    const uint32_t session = __atomic_add_fetch(
        &trace_counters.session_counter, 1U, __ATOMIC_RELAXED);
    TraceStore(&trace_counters.session_id, session);
    TraceStore(&trace_counters.sequence, 0U);
    TraceStore(&trace_counters.generated_frames, 0U);
    TraceStore(&trace_counters.fifo_requested_bytes, 0U);
    TraceStore(&trace_counters.fifo_accepted_bytes, 0U);
    TraceStore(&trace_counters.fifo_rejected_frames, 0U);
    TraceStore(&trace_counters.fifo_partial_bytes, 0U);
    TraceStore(&trace_counters.fifo_current_bytes, 0U);
    TraceStore(&trace_counters.fifo_min_bytes, UINT32_MAX);
    TraceStore(&trace_counters.fifo_max_bytes, 0U);
    TraceStore(&trace_counters.capture_starts, 0U);
    TraceStore(&trace_counters.capture_stops, 0U);
    TraceStore(&trace_counters.playback_starts, 0U);
    TraceStore(&trace_counters.playback_stops, 0U);
    TraceStore(&trace_counters.dcd_submit_count, 0U);
    TraceStore(&trace_counters.dcd_submit_bytes, 0U);
    TraceStore(&trace_counters.dcd_submit_failures, 0U);
    TraceStore(&trace_counters.last_submit_ms, 0U);
    TraceStore(&trace_counters.last_submit_bytes, 0U);
    TraceStore(&trace_counters.last_submit_ok, 0U);
    TraceStore(&trace_counters.dcd_completion_count, 0U);
    TraceStore(&trace_counters.dcd_completion_bytes, 0U);
    TraceStore(&trace_counters.dcd_completion_failures, 0U);
    TraceStore(&trace_counters.dcd_completion_zero_bytes, 0U);
    TraceStore(&trace_counters.last_completion_ms, 0U);
    TraceStore(&trace_counters.last_completion_bytes, 0U);
    TraceStore(&trace_counters.last_completion_result, 0U);
    TraceStore(&trace_counters.audio_done_count, 0U);
    TraceStore(&trace_counters.audio_done_bytes, 0U);
    TraceStore(&trace_counters.usb_task_calls, 0U);
    TraceStore(&trace_counters.usb_task_max_gap_ms, 0U);
    TraceStore(&trace_counters.usb_task_last_ms, 0U);
    TraceStore(&trace_counters.usb_task_has_last, 0U);
    TraceStore(&trace_counters.snapshot_count, 0U);
    TraceStore(&trace_counters.snapshot_overflow, 0U);
    TraceStore(&trace_counters.export_failures, 0U);
    const uint32_t now = HAL_GetTick();
    TraceStore(&trace_counters.last_snapshot_ms, now);
    TraceStore(&trace_counters.encoding, 1U);
    TraceStore(&trace_counters.armed, 1U);
    return true;
}

bool Freeze() {
    if (PlaybackStreamOpen() || CaptureStreamOpen()) return false;
    TraceStore(&trace_counters.encoding, 0U);
    TraceStore(&trace_counters.armed, 0U);
    return true;
}

void PollSnapshots() {
    if (TraceLoad(&trace_counters.armed) == 0U) return;
    const uint32_t now = HAL_GetTick();
    const uint32_t last = TraceLoad(&trace_counters.last_snapshot_ms);
    if (static_cast<uint32_t>(now - last) < kSnapshotPeriodMs) return;
    TraceStore(&trace_counters.last_snapshot_ms, now);
    TraceSnapshot(now);
}

bool GetStatus(Status* status) {
    if (status == NULL) return false;
    status->session_id = TraceLoad(&trace_counters.session_id);
    status->armed = TraceLoad(&trace_counters.armed);
    status->invalid_rate = TraceLoad(&trace_counters.invalid_rate);
    status->engine_rate_hz = EngineRate();
    status->capture_open = CaptureStreamOpen() ? 1U : 0U;
    status->playback_open = PlaybackStreamOpen() ? 1U : 0U;
    status->capture_starts = TraceLoad(&trace_counters.capture_starts);
    status->capture_stops = TraceLoad(&trace_counters.capture_stops);
    status->playback_starts = TraceLoad(&trace_counters.playback_starts);
    status->playback_stops = TraceLoad(&trace_counters.playback_stops);
    status->generated_frames = TraceLoad(&trace_counters.generated_frames);
    status->fifo_requested_bytes = TraceLoad(&trace_counters.fifo_requested_bytes);
    status->fifo_accepted_bytes = TraceLoad(&trace_counters.fifo_accepted_bytes);
    status->fifo_rejected_frames = TraceLoad(&trace_counters.fifo_rejected_frames);
    status->fifo_partial_bytes = TraceLoad(&trace_counters.fifo_partial_bytes);
    status->fifo_current_bytes = TraceLoad(&trace_counters.fifo_current_bytes);
    status->fifo_min_bytes = TraceLoad(&trace_counters.fifo_min_bytes);
    if (status->fifo_min_bytes == UINT32_MAX) status->fifo_min_bytes = 0U;
    status->fifo_max_bytes = TraceLoad(&trace_counters.fifo_max_bytes);
    status->dcd_submit_count = TraceLoad(&trace_counters.dcd_submit_count);
    status->dcd_submit_bytes = TraceLoad(&trace_counters.dcd_submit_bytes);
    status->dcd_submit_failures = TraceLoad(&trace_counters.dcd_submit_failures);
    status->dcd_completion_count = TraceLoad(&trace_counters.dcd_completion_count);
    status->dcd_completion_bytes = TraceLoad(&trace_counters.dcd_completion_bytes);
    status->dcd_completion_failures = TraceLoad(&trace_counters.dcd_completion_failures);
    status->dcd_completion_zero_bytes = TraceLoad(&trace_counters.dcd_completion_zero_bytes);
    status->audio_done_count = TraceLoad(&trace_counters.audio_done_count);
    status->audio_done_bytes = TraceLoad(&trace_counters.audio_done_bytes);
    status->usb_task_calls = TraceLoad(&trace_counters.usb_task_calls);
    status->usb_task_max_gap_ms = TraceLoad(&trace_counters.usb_task_max_gap_ms);
    status->snapshot_count = TraceLoad(&trace_counters.snapshot_count);
    status->snapshot_overflow = TraceLoad(&trace_counters.snapshot_overflow);
    status->export_failures = TraceLoad(&trace_counters.export_failures);
    return true;
}

uint32_t SnapshotCount() {
    return TraceLoad(&trace_counters.snapshot_count);
}

bool ReadSnapshot(uint32_t index, Snapshot* snapshot) {
    if (snapshot == NULL || TraceLoad(&trace_counters.armed) != 0U ||
        index >= TraceLoad(&trace_counters.snapshot_count)) return false;
    *snapshot = trace_counters.snapshots[index];
    return true;
}

void RecordDcdSubmit(uint8_t rhport, uint8_t ep_addr, uint16_t bytes,
                     bool submitted, uint32_t tick_ms) {
    if (rhport != 1U || ep_addr != 0x81U ||
        TraceLoad(&trace_counters.armed) == 0U) return;
    TraceAdd(&trace_counters.dcd_submit_count, 1U);
    TraceAdd(&trace_counters.dcd_submit_bytes, bytes);
    if (!submitted) TraceAdd(&trace_counters.dcd_submit_failures, 1U);
    TraceStore(&trace_counters.last_submit_ms, tick_ms);
    TraceStore(&trace_counters.last_submit_bytes, bytes);
    TraceStore(&trace_counters.last_submit_ok, submitted ? 1U : 0U);
}

void RecordDcdCompletion(uint8_t rhport, uint8_t ep_addr, uint32_t bytes,
                         uint8_t result, uint32_t tick_ms) {
    if (rhport != 1U || ep_addr != 0x81U ||
        TraceLoad(&trace_counters.armed) == 0U) return;
    TraceAdd(&trace_counters.dcd_completion_count, 1U);
    TraceAdd(&trace_counters.dcd_completion_bytes, bytes);
    if (result != 0U) TraceAdd(&trace_counters.dcd_completion_failures, 1U);
    if (bytes == 0U) TraceAdd(&trace_counters.dcd_completion_zero_bytes, 1U);
    TraceStore(&trace_counters.last_completion_ms, tick_ms);
    TraceStore(&trace_counters.last_completion_bytes, bytes);
    TraceStore(&trace_counters.last_completion_result, result);
}

void RecordAudioDone(uint8_t rhport, uint8_t bytes, uint8_t function_id,
                     uint8_t ep_addr, uint8_t alternate, uint32_t tick_ms) {
    (void)alternate;
    (void)tick_ms;
    if (rhport != 1U || function_id != kCaptureFunction || ep_addr != 0x81U ||
        TraceLoad(&trace_counters.armed) == 0U) return;
    TraceAdd(&trace_counters.audio_done_count, 1U);
    TraceAdd(&trace_counters.audio_done_bytes, bytes);
}

void RecordUsbTaskPoll(uint32_t tick_ms) {
    if (TraceLoad(&trace_counters.armed) == 0U) return;
    TraceAdd(&trace_counters.usb_task_calls, 1U);
    if (TraceLoad(&trace_counters.usb_task_has_last) != 0U) {
        const uint32_t previous = TraceLoad(&trace_counters.usb_task_last_ms);
        TraceMax(&trace_counters.usb_task_max_gap_ms,
                 static_cast<uint32_t>(tick_ms - previous));
    } else {
        TraceStore(&trace_counters.usb_task_has_last, 1U);
    }
    TraceStore(&trace_counters.usb_task_last_ms, tick_ms);
}

void RecordExportFailure() {
    TraceAdd(&trace_counters.export_failures, 1U);
}
} } }
#endif

namespace goho { namespace usb {
void SetAudioClockRate(uint32_t hz) noexcept {
    const std::uint32_t supported = IsSupportedEngineRate(hz) ? hz : 0U;
    if (EngineRate() == supported) return;
    __atomic_store_n(&engine_rate_hz, supported, __ATOMIC_RELEASE);
    BumpGeneration(&playback_generation);
    BumpGeneration(&capture_generation);
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    if (TraceLoad(&trace_counters.armed) != 0U &&
        supported != kSampleRate) {
        TraceStore(&trace_counters.invalid_rate, 1U);
        TraceStore(&trace_counters.encoding, 0U);
    }
#endif
}
#if defined(GOHO_BENNU_BUILD)
StreamObservation ObserveTinyUsbStreams() noexcept {
    return {__atomic_load_n(&observed_streams, __ATOMIC_ACQUIRE)};
}
#endif
bool AudioClockValid() noexcept { return IsSupportedEngineRate(EngineRate()); }
uint32_t PlaybackUnderruns() noexcept { return underruns; }
uint32_t PlaybackOverruns() noexcept { return 0U; }
uint32_t CaptureUnderruns() noexcept { return 0U; }
uint32_t CaptureOverruns() noexcept { return overruns; }
bool PlaybackEnabled() noexcept {
    return IsSupportedEngineRate(EngineRate()) && PlaybackStreamOpen();
}
bool PlaybackInputSignal() noexcept {
    if (!PlaybackEnabled() ||
        __atomic_load_n(&playback_received, __ATOMIC_ACQUIRE) == 0U) return false;
    const uint32_t last = __atomic_load_n(&playback_last_ms, __ATOMIC_ACQUIRE);
    return (tusb_time_millis_api() - last) < kPlaybackHoldMs;
}
bool ReadPlaybackFrame(goho::audio::PcmFrame* frame) noexcept {
    if (!frame) return false;
    frame->l = frame->r = 0;
    const std::uint32_t rate = EngineRate();
    if (!IsSupportedEngineRate(rate) || !PlaybackStreamOpen()) return false;
    EnsurePlaybackSrc(rate);

    if (rate == kSampleRate) {
        const unsigned available = tud_audio_n_available(kPlaybackFunction);
        if (!playing && available < kPlaybackStartBytes) return false;
        int32_t pair[2];
        if (available < sizeof(pair)
            || tud_audio_n_read(kPlaybackFunction, pair, sizeof(pair)) != sizeof(pair)) {
            playing = false;
            ++underruns;
            return false;
        }
        playing = true;
        __atomic_store_n(&playback_last_ms, tusb_time_millis_api(), __ATOMIC_RELEASE);
        __atomic_store_n(&playback_received, 1U, __ATOMIC_RELEASE);
        frame->l = int32_t((pair[0] >> 8) * target_gain) * 256;
        frame->r = int32_t((pair[1] >> 8) * target_gain) * 256;
        return true;
    }

    const unsigned available = tud_audio_n_available(kPlaybackFunction);
    if (!playing && available < kPlaybackStartBytes) return false;
    for (unsigned source_frames = 0U; source_frames < 3U; ++source_frames) {
        int32_t pair[2];
        if (tud_audio_n_available(kPlaybackFunction) < sizeof(pair)
            || tud_audio_n_read(kPlaybackFunction, pair, sizeof(pair)) != sizeof(pair)) {
            playing = false;
            ++underruns;
            playback_src.Reset();
            return false;
        }
        __atomic_store_n(&playback_last_ms, tusb_time_millis_api(), __ATOMIC_RELEASE);
        __atomic_store_n(&playback_received, 1U, __ATOMIC_RELEASE);
        const goho::audio::PcmFrame source = {
            int32_t((pair[0] >> 8) * 256), int32_t((pair[1] >> 8) * 256)};
        goho::audio::PcmFrame converted[2];
        std::size_t converted_frames = 0U;
        if (!playback_src.Process(&source, 1U, converted, 2U,
                                  &converted_frames)) {
            playing = false;
            ++underruns;
            playback_src.Reset();
            return false;
        }
        if (converted_frames != 0U) {
            playing = true;
            frame->l = int32_t((converted[0].l >> 8) * target_gain) * 256;
            frame->r = int32_t((converted[0].r >> 8) * target_gain) * 256;
            return true;
        }
    }
    playing = false;
    ++underruns;
    playback_src.Reset();
    return false;
}
void WriteCaptureBlock(const goho::audio::PcmFrame* interleaved,
                       size_t frames) noexcept {
    const std::uint32_t rate = EngineRate();
    if (!IsSupportedEngineRate(rate) || !CaptureStreamOpen() ||
        interleaved == nullptr || frames > kBlockFrames) return;

#if defined(GOHO_BENNU_TINYUSB_TRACE)
    if (TraceLoad(&trace_counters.armed) != 0U && rate != kSampleRate) {
        TraceStore(&trace_counters.invalid_rate, 1U);
        TraceStore(&trace_counters.encoding, 0U);
    }
    if (rate == kSampleRate &&
        TraceLoad(&trace_counters.encoding) != 0U) {
        TraceWriteCapture(interleaved, frames);
        return;
    }
#endif

    if (rate != kSampleRate) {
        EnsureCaptureSrc(rate);
        const std::size_t output_frames = capture_src.PredictOutputFrames(frames);
        const std::size_t output_bytes = output_frames * kFrameBytes;
        auto* fifo = tud_audio_n_get_ep_in_ff(kCaptureFunction);
        if (!fifo || tu_fifo_remaining(fifo) < output_bytes) {
            ++overruns;
            capture_src.Reset();
            return;
        }
        std::size_t converted_frames = 0U;
        if (!capture_src.Process(interleaved, frames, capture_src_scratch,
                                 96U, &converted_frames) ||
            converted_frames != output_frames) {
            ++overruns;
            capture_src.Reset();
            return;
        }
        for (std::size_t i = 0U; i < converted_frames; ++i) {
            capture_src_scratch[i].l &= 0xffffff00;
            capture_src_scratch[i].r &= 0xffffff00;
        }
        if (tud_audio_n_write(kCaptureFunction, capture_src_scratch,
                              output_bytes) != output_bytes) {
            ++overruns;
            capture_src.Reset();
        }
        return;
    }

    uint32_t block[kBlockFrames * kChannels];
    const unsigned bytes = frames * kFrameBytes;
    memcpy(block, interleaved, bytes);
    for (unsigned i = 0; i < frames*kChannels; ++i) block[i] &= 0xffffff00u;
    auto* fifo = tud_audio_n_get_ep_in_ff(kCaptureFunction);
    if (!fifo || tu_fifo_remaining(fifo) < bytes
        || tud_audio_n_write(kCaptureFunction, block, bytes) != bytes)
        ++overruns;
}
}}
//--------------------------------------------------------------------+
// UAC2 class callbacks (called from tud_task())
//--------------------------------------------------------------------+
extern "C"
{
    // The host reads the feature unit's mute, volume and volume range.
    // Only the master channel (0) has controls.
    static bool GetFeatureUnit(uint8_t rhport, tusb_control_request_t const* p_request)
    {
        const uint8_t ctrl    = TU_U16_HIGH(p_request->wValue);
        const uint8_t channel = TU_U16_LOW(p_request->wValue);
        if(channel != 0)
            return false;
        if(ctrl == AUDIO20_FU_CTRL_MUTE && p_request->bRequest == AUDIO20_CS_REQ_CUR)
        {
            audio20_control_cur_1_t cur = {(int8_t)mute};
            return tud_audio_buffer_and_schedule_control_xfer(
                rhport, p_request, &cur, sizeof(cur));
        }
        if(ctrl == AUDIO20_FU_CTRL_VOLUME)
        {
            if(p_request->bRequest == AUDIO20_CS_REQ_CUR)
            {
                audio20_control_cur_2_t cur = {(int16_t)volume};
                return tud_audio_buffer_and_schedule_control_xfer(
                    rhport, p_request, &cur, sizeof(cur));
            }
            if(p_request->bRequest == AUDIO20_CS_REQ_RANGE)
            {
                audio20_control_range_2_n_t(1) range = {};
                range.wNumSubRanges                  = 1;
                range.subrange[0].bMin               = kVolumeMin;
                range.subrange[0].bMax               = kVolumeMax;
                range.subrange[0].bRes               = kVolumeStep;
                return tud_audio_buffer_and_schedule_control_xfer(
                    rhport, p_request, &range, sizeof(range));
            }
        }
        return false;
    }

    // The host sets the feature unit's mute or volume.
    static bool SetFeatureUnit(tusb_control_request_t const* p_request, uint8_t const* buf)
    {
        const uint8_t ctrl    = TU_U16_HIGH(p_request->wValue);
        const uint8_t channel = TU_U16_LOW(p_request->wValue);
        if(channel != 0 || p_request->bRequest != AUDIO20_CS_REQ_CUR)
            return false;
        if(ctrl == AUDIO20_FU_CTRL_MUTE
           && p_request->wLength == sizeof(audio20_control_cur_1_t))
        {
            mute = ((audio20_control_cur_1_t const*)buf)->bCur != 0;
            UpdateGain();
            return true;
        }
        if(ctrl == AUDIO20_FU_CTRL_VOLUME
           && p_request->wLength == sizeof(audio20_control_cur_2_t))
        {
            int16_t v = (int16_t)tu_le16toh(((audio20_control_cur_2_t const*)buf)->bCur);
            volume    = v < kVolumeMin ? kVolumeMin : (v > kVolumeMax ? kVolumeMax : v);
            UpdateGain();
            return true;
        }
        return false;
    }

    // The host reads the clock's sample rate, its range, and whether it's
    // valid (the clock is fixed at 48 kHz), and the feature unit's controls.
    bool tud_audio_get_req_entity_cb(uint8_t                       rhport,
                                     tusb_control_request_t const* p_request)
    {
        const uint8_t entity = TU_U16_HIGH(p_request->wIndex);
        const uint8_t ctrl   = TU_U16_HIGH(p_request->wValue);
        if(entity == UAC2_PLAYBACK_ENTITY_FEATURE_UNIT)
            return GetFeatureUnit(rhport, p_request);
        if(entity != UAC2_PLAYBACK_ENTITY_CLOCK
           && entity != UAC2_CAPTURE_ENTITY_CLOCK)
            return false;

        if(ctrl == AUDIO20_CS_CTRL_SAM_FREQ)
        {
            if(p_request->bRequest == AUDIO20_CS_REQ_CUR)
            {
                audio20_control_cur_4_t cur = {(int32_t)kSampleRate};
                return tud_audio_buffer_and_schedule_control_xfer(
                    rhport, p_request, &cur, sizeof(cur));
            }
            if(p_request->bRequest == AUDIO20_CS_REQ_RANGE)
            {
                audio20_control_range_4_n_t(1) range = {};
                range.wNumSubRanges                  = 1;
                range.subrange[0].bMin               = (int32_t)kSampleRate;
                range.subrange[0].bMax               = (int32_t)kSampleRate;
                range.subrange[0].bRes               = 0;
                return tud_audio_buffer_and_schedule_control_xfer(
                    rhport, p_request, &range, sizeof(range));
            }
        }
        else if(ctrl == AUDIO20_CS_CTRL_CLK_VALID
                && p_request->bRequest == AUDIO20_CS_REQ_CUR)
        {
            audio20_control_cur_1_t valid = {(int8_t)goho::usb::AudioClockValid()};
            return tud_audio_buffer_and_schedule_control_xfer(
                rhport, p_request, &valid, sizeof(valid));
        }
        return false;
    }

    // The host may set the sample rate (only 48 kHz is accepted), and the
    // feature unit's mute and volume.
    bool tud_audio_set_req_entity_cb(uint8_t                       rhport,
                                     tusb_control_request_t const* p_request,
                                     uint8_t*                      buf)
    {
        (void)rhport;
        const uint8_t entity = TU_U16_HIGH(p_request->wIndex);
        const uint8_t ctrl   = TU_U16_HIGH(p_request->wValue);
        if(entity == UAC2_PLAYBACK_ENTITY_FEATURE_UNIT)
            return SetFeatureUnit(p_request, buf);
        if((entity == UAC2_PLAYBACK_ENTITY_CLOCK
            || entity == UAC2_CAPTURE_ENTITY_CLOCK)
           && ctrl == AUDIO20_CS_CTRL_SAM_FREQ
           && p_request->bRequest == AUDIO20_CS_REQ_CUR
           && p_request->wLength == sizeof(audio20_control_cur_4_t))
        {
            const int32_t rate
                = ((audio20_control_cur_4_t const*)buf)->bCur;
            return rate == (int32_t)kSampleRate;
        }
        return false;
    }

    // The host starts a stream (alt 1). TinyUSB has already cleared the
    // stream's FIFO, so the audio interrupt starts from empty.
    bool tud_audio_set_itf_cb(uint8_t                       rhport,
                              tusb_control_request_t const* p_request)
    {
        (void)rhport;
        const uint8_t itf = tu_u16_low(p_request->wIndex);
        const uint8_t alt = tu_u16_low(p_request->wValue);
        if (alt && !goho::usb::AudioClockValid()) return false;
        if(itf == ITF_NUM_AUDIO_PLAYBACK_STREAMING)
            SetPlaybackStream(alt != 0);
        else if(itf == ITF_NUM_AUDIO_CAPTURE_STREAMING)
            SetCaptureStream(alt != 0);
        return true;
    }

    // The host stops a stream (alt 0). TinyUSB clears the FIFO just before
    // this, so an audio interrupt landing in between can play one block of
    // stale data as the stream ends. That's inaudible, so it's left as is.
    bool tud_audio_set_itf_close_ep_cb(uint8_t                       rhport,
                                       tusb_control_request_t const* p_request)
    {
        (void)rhport;
        const uint8_t itf = tu_u16_low(p_request->wIndex);
        if(itf == ITF_NUM_AUDIO_PLAYBACK_STREAMING)
            SetPlaybackStream(false);
        else if(itf == ITF_NUM_AUDIO_CAPTURE_STREAMING)
            SetCaptureStream(false);
        return true;
    }

#if defined(GOHO_BENNU_TINYUSB_TRACE)
    bool tud_audio_tx_done_isr(uint8_t rhport, uint16_t n_bytes_sent,
                               uint8_t func_id, uint8_t ep_in,
                               uint8_t cur_alt_setting) {
        goho::usb::trace::RecordAudioDone(
            rhport, n_bytes_sent, func_id, ep_in, cur_alt_setting,
            HAL_GetTick());
        return true;
    }
#endif

    // Playback feedback: TinyUSB tells the host to speed up or slow down so
    // that the playback FIFO stays half full. Process() drains it at the
    // codec's rate, so the host ends up sending at the codec's rate.
    void tud_audio_feedback_params_cb(uint8_t                  func_id,
                                      uint8_t                  alt_itf,
                                      audio_feedback_params_t* feedback_param)
    {
        (void)alt_itf;
        if(func_id != kPlaybackFunction)
            return;
        feedback_param->method      = AUDIO_FEEDBACK_METHOD_FIFO_COUNT;
        feedback_param->sample_freq = kSampleRate;
    }

    void tud_event_hook_cb(uint8_t, uint32_t event, bool) {
        if (event == DCD_EVENT_BUS_RESET || event == DCD_EVENT_UNPLUGGED) {
            SetPlaybackStream(false);
            SetCaptureStream(false);
            usb_host_forget();
        }
    }
    // Bus reset or disconnect: the next host may be a different one.
    void tud_umount_cb(void)
    {
        SetPlaybackStream(false);
        SetCaptureStream(false);
        usb_host_forget();
    }
}
