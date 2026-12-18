#include "bennu/drivers/usb_audio_sample_trace.h"

#ifdef GOHO_BENNU_SAMPLE_TRACE

#include <cstdio>

#include "goho_core/usb/usb_cdc.h"
#include "stm32h7xx_hal.h"

namespace beads {
namespace usb_trace {
namespace {

const uint32_t kSampleCapacity = 4096U;
const uint32_t kSampleMask = kSampleCapacity - 1U;
const uint32_t kPacketCapacity = 2048U;
const uint32_t kDigestCapacity = 2048U;
const uint32_t kDigestFrames = 96U;
const uint32_t kPostTriggerFrames = 3072U;
const uint32_t kCaptureDrainFrames = 256U;
const int32_t kStepThreshold = 1024;

enum PacketFlag : uint8_t {
  kPacketCompleted = 1U << 0,
  kPacketPreparedMatches = 1U << 1,
  kPacketBufferStable = 1U << 2,
  kPacketHadMissing = 1U << 3,
  kPacketSizeValid = 1U << 4,
  kPacketSequenceValid = 1U << 5,
};

// A stores the final 32-bit processor output projected to USB PCM resolution.
// B stores the actual Capture Ring value after PCM conversion and storage.
int16_t dsp_samples[kSampleCapacity * 2U];
int16_t pcm_samples[kSampleCapacity * 2U];
int16_t usb_samples[kSampleCapacity * 2U];
uint8_t usb_valid[(kSampleCapacity + 7U) / 8U];

// Packet history is compressed to six bytes per packet. Sequence deltas are
// relative to the preceding expected first frame, preserving exact ordering.
int16_t packet_sequence_delta[kPacketCapacity];
uint8_t packet_frame_count[kPacketCapacity];
uint8_t packet_flags[kPacketCapacity];
uint16_t packet_crc[kPacketCapacity];
uint16_t digest_dsp_crc[kDigestCapacity];
uint16_t digest_pcm_crc[kDigestCapacity];
uint16_t digest_usb_crc[kDigestCapacity];
uint8_t digest_flags[kDigestCapacity];

uint32_t next_sequence;
uint32_t clear_sequence;
uint32_t trigger_sequence;
uint32_t snapshot_first_sequence;
uint32_t snapshot_count;
uint32_t freeze_after_sequence;
uint32_t marker_sequence;
uint32_t marker_tick_ms;
uint32_t packet_head;
uint32_t packet_tail;
uint32_t packet_count;
uint32_t packet_oldest_expected_sequence;
uint32_t packet_expected_sequence;
uint32_t export_packet_tail;
uint32_t export_packet_count;
uint32_t export_packet_expected_sequence;
uint32_t digest_head;
uint32_t digest_tail;
uint32_t digest_count;
uint32_t digest_first_sequence;
uint32_t digest_next_sequence;
uint32_t export_digest_tail;
uint32_t export_digest_count;
uint32_t export_digest_first_sequence;
uint32_t digest_invalid_count;
uint32_t prepared_first_sequence;
uint32_t prepared_frame_count;
uint32_t prepared_missing_count;
uint32_t prepared_bytes;
uint16_t prepared_crc;
uint32_t prepared_sequences[49];
uint32_t pending_packet_index;
uint32_t pending_packet_order;
uint32_t packet_write_order;
uint32_t packet_late_completion;
uint32_t packet_sequence_errors;
uint32_t packet_completion_bytes;
uint32_t submit_bytes;
uint8_t trigger_kind;
uint8_t trace_state;  // 0 armed, 1 collecting post-trigger frames, 2 frozen
uint8_t export_state;  // 0 idle, 1 header, 2 samples, 3 digests, 4 packets, 5 done
bool marker_valid;
bool have_packet_sequence;
bool packet_history_frozen;
bool prepared_valid;
bool pending_packet_valid;
bool submit_snapshot_valid;
uint16_t pending_packet_crc;
uint16_t submit_crc;

uint32_t export_sample_offset;
uint32_t export_digest_offset;
uint32_t export_packet_offset;

int32_t Abs32(int32_t value) { return value < 0 ? -value : value; }

uint16_t Crc16Update(uint16_t crc, const uint8_t* data, uint32_t size) {
  static const uint16_t table[16] = {
      0x0000U, 0x1021U, 0x2042U, 0x3063U,
      0x4084U, 0x50A5U, 0x60C6U, 0x70E7U,
      0x8108U, 0x9129U, 0xA14AU, 0xB16BU,
      0xC18CU, 0xD1ADU, 0xE1CEU, 0xF1EFU};
  for (uint32_t i = 0U; i < size; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8U;
    crc = static_cast<uint16_t>((crc << 4U) ^ table[crc >> 12U]);
    crc = static_cast<uint16_t>((crc << 4U) ^ table[crc >> 12U]);
  }
  return crc;
}

uint16_t Crc16(const uint8_t* data, uint32_t size) {
  return Crc16Update(0xFFFFU, data, size);
}

void SnapshotRaw() {
  const uint32_t available = next_sequence - clear_sequence;
  snapshot_count = available < kSampleCapacity ? available : kSampleCapacity;
  snapshot_first_sequence = next_sequence - snapshot_count;
}

void Freeze() {
  SnapshotRaw();
  trace_state = 2U;
  packet_history_frozen = true;
}

void TriggerAt(Trigger reason, uint32_t sequence) {
  if (trace_state != 0U) return;
  trigger_kind = static_cast<uint8_t>(reason);
  trigger_sequence = sequence;
  freeze_after_sequence = sequence + kPostTriggerFrames +
      kCaptureDrainFrames;
  trace_state = 1U;
}

bool SampleAvailable(uint32_t sequence) {
  const uint32_t age = next_sequence - sequence;
  return age != 0U && age < kSampleCapacity &&
      static_cast<int32_t>(sequence - clear_sequence) >= 0;
}

uint16_t UpdateSampleCrc(uint16_t crc, int16_t left, int16_t right) {
  const uint8_t bytes[4] = {
      static_cast<uint8_t>(left),
      static_cast<uint8_t>(static_cast<uint16_t>(left) >> 8U),
      static_cast<uint8_t>(right),
      static_cast<uint8_t>(static_cast<uint16_t>(right) >> 8U)};
  return Crc16Update(crc, bytes, sizeof(bytes));
}

void AppendDigest(uint32_t first_sequence) {
  uint16_t dsp_crc = 0xFFFFU;
  uint16_t pcm_crc = 0xFFFFU;
  uint16_t usb_crc = 0xFFFFU;
  uint8_t flags = 0U;
  for (uint32_t i = 0U; i < kDigestFrames; ++i) {
    const uint32_t sequence = first_sequence + i;
    const uint32_t slot = sequence & kSampleMask;
    const uint32_t pair = slot * 2U;
    if (!SampleAvailable(sequence)) {
      dsp_crc = UpdateSampleCrc(dsp_crc, 0, 0);
      pcm_crc = UpdateSampleCrc(pcm_crc, 0, 0);
      usb_crc = UpdateSampleCrc(usb_crc, 0, 0);
      flags |= 2U;
      continue;
    }
    dsp_crc = UpdateSampleCrc(dsp_crc, dsp_samples[pair], dsp_samples[pair + 1U]);
    pcm_crc = UpdateSampleCrc(pcm_crc, pcm_samples[pair], pcm_samples[pair + 1U]);
    if ((usb_valid[slot >> 3U] & (1U << (slot & 7U))) != 0U) {
      usb_crc = UpdateSampleCrc(usb_crc, usb_samples[pair], usb_samples[pair + 1U]);
    } else {
      usb_crc = UpdateSampleCrc(usb_crc, 0, 0);
      flags |= 1U;
    }
  }
  digest_dsp_crc[digest_head] = dsp_crc;
  digest_pcm_crc[digest_head] = pcm_crc;
  digest_usb_crc[digest_head] = usb_crc;
  digest_flags[digest_head] = flags;
  if (digest_count == kDigestCapacity) {
    digest_tail = (digest_tail + 1U) % kDigestCapacity;
    digest_first_sequence += kDigestFrames;
  } else {
    if (digest_count == 0U) digest_first_sequence = first_sequence;
    ++digest_count;
  }
  if (flags != 0U) ++digest_invalid_count;
  digest_head = (digest_head + 1U) % kDigestCapacity;
}

void FinalizeDigestsThrough(uint32_t sequence) {
  if (static_cast<int32_t>(sequence - digest_next_sequence) <
      static_cast<int32_t>(kDigestFrames - 1U)) return;
  const uint32_t age = sequence - digest_next_sequence;
  if (age >= kSampleCapacity) {
    const uint32_t skip = (age - kSampleCapacity + kDigestFrames) / kDigestFrames;
    digest_next_sequence += skip * kDigestFrames;
  }
  while (static_cast<int32_t>(sequence - digest_next_sequence) >=
         static_cast<int32_t>(kDigestFrames - 1U)) {
    AppendDigest(digest_next_sequence);
    digest_next_sequence += kDigestFrames;
  }
}

void AppendPacket(uint32_t first_sequence, bool sequence_valid,
                  uint32_t frames, uint8_t flags, uint16_t crc) {
  if (packet_history_frozen) return;
  if (!have_packet_sequence) {
    packet_oldest_expected_sequence = sequence_valid
        ? first_sequence : next_sequence;
    packet_expected_sequence = packet_oldest_expected_sequence;
    have_packet_sequence = true;
  }
  int32_t delta = sequence_valid
      ? static_cast<int32_t>(first_sequence - packet_expected_sequence) : 0;
  if (delta < -32767 || delta > 32767) {
    delta = 0;
    sequence_valid = false;
    flags &= static_cast<uint8_t>(~kPacketSequenceValid);
    ++packet_sequence_errors;
  } else if (sequence_valid && delta != 0) {
    ++packet_sequence_errors;
    TriggerAt(kCaptureSequenceGap, first_sequence);
  }
  const uint32_t slot = packet_head;
  packet_sequence_delta[slot] = static_cast<int16_t>(delta);
  packet_frame_count[slot] = static_cast<uint8_t>(frames > 255U ? 255U : frames);
  packet_flags[slot] = flags;
  packet_crc[slot] = crc;
  if (packet_count == kPacketCapacity) {
    const uint32_t old = packet_tail;
    packet_oldest_expected_sequence +=
        static_cast<int32_t>(packet_sequence_delta[old]) +
        (packet_frame_count[old] & 0x3FU);
    packet_tail = (packet_tail + 1U) % kPacketCapacity;
  } else {
    ++packet_count;
  }
  packet_head = (packet_head + 1U) % kPacketCapacity;
  packet_expected_sequence = (sequence_valid ? first_sequence
      : packet_expected_sequence) + frames;
  ++packet_write_order;
  pending_packet_index = slot;
  pending_packet_order = packet_write_order;
  pending_packet_valid = false;
}

}  // namespace

uint32_t BeginAudioBlock(uint32_t frames) {
  const uint32_t first = next_sequence;
  next_sequence += frames;
  return first;
}

void EndAudioBlock() {
  if (trace_state == 1U &&
      static_cast<int32_t>(next_sequence - freeze_after_sequence) >= 0) {
    Freeze();
  }
}

void ObserveDsp(uint32_t sequence, int32_t left, int32_t right) {
  if (trace_state == 2U) return;
  const uint32_t slot = sequence & kSampleMask;
  const uint32_t pair = slot * 2U;
  const int16_t pcm_left = static_cast<int16_t>(left >> 16U);
  const int16_t pcm_right = static_cast<int16_t>(right >> 16U);
  dsp_samples[pair] = pcm_left;
  dsp_samples[pair + 1U] = pcm_right;
  usb_valid[slot >> 3U] &= static_cast<uint8_t>(~(1U << (slot & 7U)));
  if (sequence != clear_sequence) {
    const uint32_t previous = (sequence - 1U) & kSampleMask;
    const uint32_t previous_pair = previous * 2U;
    if (Abs32(static_cast<int32_t>(pcm_left) - dsp_samples[previous_pair]) >
            kStepThreshold ||
        Abs32(static_cast<int32_t>(pcm_right) - dsp_samples[previous_pair + 1U]) >
            kStepThreshold) {
      TriggerAt(kDspStep, sequence);
    }
  }
}

void ObservePcm(uint32_t sequence, int16_t left, int16_t right) {
  if (trace_state == 2U) return;
  const uint32_t slot = sequence & kSampleMask;
  const uint32_t pair = slot * 2U;
  pcm_samples[pair] = left;
  pcm_samples[pair + 1U] = right;
  if (dsp_samples[pair] != left || dsp_samples[pair + 1U] != right) {
    TriggerAt(kPcmConversionMismatch, sequence);
  }
  if (sequence != clear_sequence) {
    const uint32_t previous = (sequence - 1U) & kSampleMask;
    if (Abs32(static_cast<int32_t>(left) - pcm_samples[previous * 2U]) >
            kStepThreshold ||
        Abs32(static_cast<int32_t>(right) - pcm_samples[previous * 2U + 1U]) >
            kStepThreshold) {
      TriggerAt(kDspStep, sequence);
    }
  }
}

void ObserveCapture(uint32_t sequence, int16_t left, int16_t right) {
  if (trace_state == 2U || !SampleAvailable(sequence)) return;
  const uint32_t slot = sequence & kSampleMask;
  const uint32_t pair = slot * 2U;
  usb_samples[pair] = left;
  usb_samples[pair + 1U] = right;
  usb_valid[slot >> 3U] |= static_cast<uint8_t>(1U << (slot & 7U));
  FinalizeDigestsThrough(sequence);
  if (pcm_samples[pair] != left || pcm_samples[pair + 1U] != right) {
    TriggerAt(kCaptureMismatch, sequence);
  }
  if (sequence != clear_sequence) {
    const uint32_t previous = (sequence - 1U) & kSampleMask;
    if ((usb_valid[previous >> 3U] & (1U << (previous & 7U))) != 0U) {
      const uint32_t previous_pair = previous * 2U;
      if (Abs32(static_cast<int32_t>(left) - usb_samples[previous_pair]) >
              kStepThreshold ||
          Abs32(static_cast<int32_t>(right) - usb_samples[previous_pair + 1U]) >
              kStepThreshold) {
        TriggerAt(kCaptureStep, sequence);
      }
    }
  }
}

void ObserveMissingCapture(uint32_t frames) {
  if (frames != 0U) TriggerAt(kCaptureSequenceGap, next_sequence);
}

void PrepareCapturePacket(const uint32_t* frame_sequences,
                          uint32_t frames, uint32_t missing,
                          const uint8_t* payload, uint32_t bytes) {
  prepared_valid = true;
  prepared_frame_count = frames;
  prepared_missing_count = missing;
  prepared_bytes = bytes;
  prepared_crc = payload == NULL ? 0U : Crc16(payload, bytes);
  prepared_first_sequence = next_sequence;
  for (uint32_t i = 0U; frame_sequences != NULL && i < frames && i < 49U; ++i) {
    if (frame_sequences[i] != UINT32_MAX) {
      prepared_first_sequence = frame_sequences[i];
      break;
    }
  }
  for (uint32_t i = 0U; i < 49U; ++i) {
    prepared_sequences[i] = frame_sequences != NULL && i < frames
        ? frame_sequences[i] : UINT32_MAX;
  }
}

void BeginCaptureSubmit(const uint8_t* payload, uint32_t bytes) {
  submit_snapshot_valid = prepared_valid && !packet_history_frozen;
  if (!submit_snapshot_valid) return;
  submit_bytes = bytes;
  submit_crc = payload == NULL ? 0U : Crc16(payload, bytes);
  for (uint32_t i = 0U; i < prepared_frame_count && i < 49U; ++i) {
    const uint32_t sequence = prepared_sequences[i];
    if (sequence == UINT32_MAX || payload == NULL || bytes < (i + 1U) * 4U) {
      continue;
    }
    const uint8_t* p = payload + i * 4U;
    const int16_t left = static_cast<int16_t>(
        static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U));
    const int16_t right = static_cast<int16_t>(
        static_cast<uint16_t>(p[2]) | (static_cast<uint16_t>(p[3]) << 8U));
    ObserveCapture(sequence, left, right);
  }
}

void EndCaptureSubmit(uint32_t status) {
  if (!submit_snapshot_valid || !prepared_valid || packet_history_frozen) return;
  const uint32_t bytes = submit_bytes;
  const uint16_t submitted_crc = submit_crc;
  uint8_t flags = 0U;
  if (submitted_crc == prepared_crc && bytes == prepared_bytes) {
    flags |= kPacketPreparedMatches;
  } else {
    TriggerAt(kPacketSubmitMismatch, prepared_first_sequence);
  }
  if (prepared_missing_count != 0U) flags |= kPacketHadMissing;
  if (bytes == prepared_frame_count * 4U && prepared_frame_count <= 49U) {
    flags |= kPacketSizeValid;
  }
  bool sequence_valid = false;
  for (uint32_t i = 0U; i < prepared_frame_count && i < 49U; ++i) {
    const uint32_t seq = prepared_sequences[i];
    if (seq == UINT32_MAX) continue;
    if (!sequence_valid) sequence_valid = true;
  }
  if (sequence_valid) flags |= kPacketSequenceValid;
  const uint8_t status_code = static_cast<uint8_t>(status > 3U ? 3U : status);
  const uint8_t stored_frames = static_cast<uint8_t>(
      prepared_frame_count > 63U ? 63U : prepared_frame_count);
  AppendPacket(prepared_first_sequence, sequence_valid, prepared_frame_count,
      flags, submitted_crc);
  packet_frame_count[pending_packet_index] = static_cast<uint8_t>(
      stored_frames | (status_code << 6U));
  if (status != 0U) TriggerAt(kPacketStatusError, prepared_first_sequence);
  pending_packet_valid = status == 0U;
  pending_packet_crc = submitted_crc;
  packet_completion_bytes = bytes;
  submit_snapshot_valid = false;
  prepared_valid = false;
}

uint32_t BeginCaptureCompletion(const uint8_t* payload) {
  if (!pending_packet_valid) return 0U;
  const uint16_t completion_crc = payload == NULL ? 0U :
      Crc16(payload, packet_completion_bytes);
  const bool stable = completion_crc == pending_packet_crc;
  const uint32_t token = (pending_packet_order & 0x7FFFFFFFU) |
      (stable ? 0x80000000U : 0U);
  if (!stable) TriggerAt(kPacketBufferChanged, packet_expected_sequence);
  return token;
}

void EndCaptureCompletion(uint32_t token, uint32_t status) {
  // This is the USB class DataIn dispatcher return value. The HAL callback
  // proves a completion-stage interrupt occurred, but does not expose a bus
  // packet capture or an isochronous transaction result.
  if (token == 0U) return;
  const uint32_t order = token & 0x7FFFFFFFU;
  const uint32_t distance =
      ((packet_write_order & 0x7FFFFFFFU) - order) & 0x7FFFFFFFU;
  const uint32_t index = (order - 1U) % kPacketCapacity;
  if (distance >= kPacketCapacity) {
    ++packet_late_completion;
    TriggerAt(kPacketBufferChanged, packet_expected_sequence);
    return;
  }
  packet_flags[index] |= kPacketCompleted;
  if ((token & 0x80000000U) != 0U) packet_flags[index] |= kPacketBufferStable;
  else TriggerAt(kPacketBufferChanged, packet_expected_sequence);
  const uint8_t status_code = static_cast<uint8_t>(status > 3U ? 3U : status);
  packet_flags[index] = static_cast<uint8_t>(
      (packet_flags[index] & 0x3FU) | (status_code << 6U));
  if (status != 0U) TriggerAt(kPacketStatusError, packet_expected_sequence);
}

void RecordUsbError(Trigger trigger) {
  TriggerAt(trigger, next_sequence);
}

bool IsFrozen() { return trace_state == 2U; }

bool GetSample(uint32_t sequence, Sample* sample) {
  if (trace_state != 2U || sequence < snapshot_first_sequence ||
      sequence - snapshot_first_sequence >= snapshot_count) return false;
  const uint32_t slot = sequence & kSampleMask;
  const uint32_t pair = slot * 2U;
  sample->sequence = sequence;
  sample->dsp_left = dsp_samples[pair];
  sample->dsp_right = dsp_samples[pair + 1U];
  sample->pcm_left = pcm_samples[pair];
  sample->pcm_right = pcm_samples[pair + 1U];
  const bool valid = (usb_valid[slot >> 3U] & (1U << (slot & 7U))) != 0U;
  sample->usb_left = valid ? usb_samples[pair] : 0;
  sample->usb_right = valid ? usb_samples[pair + 1U] : 0;
  sample->flags = valid ? 0U : 1U;
  if (sample->dsp_left != sample->pcm_left ||
      sample->dsp_right != sample->pcm_right) sample->flags |= 2U;
  if (valid && (sample->pcm_left != sample->usb_left ||
                sample->pcm_right != sample->usb_right)) sample->flags |= 4U;
  if (sequence > snapshot_first_sequence) {
    const uint32_t prior = (sequence - 1U) & kSampleMask;
    const uint32_t prior_pair = prior * 2U;
    if (Abs32(static_cast<int32_t>(sample->dsp_left) - dsp_samples[prior_pair]) >
            kStepThreshold ||
        Abs32(static_cast<int32_t>(sample->dsp_right) - dsp_samples[prior_pair + 1U]) >
            kStepThreshold) sample->flags |= 8U;
    if (valid && (usb_valid[prior >> 3U] & (1U << (prior & 7U))) != 0U &&
        (Abs32(static_cast<int32_t>(sample->usb_left) - usb_samples[prior_pair]) >
             kStepThreshold ||
         Abs32(static_cast<int32_t>(sample->usb_right) - usb_samples[prior_pair + 1U]) >
             kStepThreshold)) sample->flags |= 16U;
  }
  return true;
}

bool ManualMark(uint32_t tick_ms) {
  if (!marker_valid) {
    marker_sequence = next_sequence;
    marker_tick_ms = tick_ms;
    marker_valid = true;
  }
  if (trace_state == 0U) {
    trigger_kind = kManualMark;
    trigger_sequence = next_sequence;
    Freeze();
  }
  return trace_state == 2U;
}

void Clear() {
  const uint32_t primask = __get_PRIMASK();
  __disable_irq();
  clear_sequence = next_sequence;
  digest_head = digest_tail = digest_count = 0U;
  digest_first_sequence = clear_sequence;
  digest_next_sequence = clear_sequence;
  digest_invalid_count = 0U;
  trigger_kind = kNoTrigger;
  trigger_sequence = 0U;
  snapshot_first_sequence = 0U;
  snapshot_count = 0U;
  freeze_after_sequence = 0U;
  marker_sequence = 0U;
  marker_tick_ms = 0U;
  marker_valid = false;
  trace_state = 0U;
  export_state = 0U;
  export_digest_offset = 0U;
  packet_head = packet_tail = packet_count = 0U;
  packet_oldest_expected_sequence = packet_expected_sequence = 0U;
  packet_late_completion = packet_sequence_errors = 0U;
  packet_write_order = 0U;
  have_packet_sequence = false;
  packet_history_frozen = false;
  prepared_valid = pending_packet_valid = submit_snapshot_valid = false;
  __set_PRIMASK(primask);
}

bool BeginExport() {
  if (trace_state != 2U || export_state != 0U) return false;
  const uint32_t primask = __get_PRIMASK();
  __disable_irq();
  packet_history_frozen = true;
  export_packet_tail = packet_tail;
  export_packet_count = packet_count;
  export_packet_expected_sequence = packet_oldest_expected_sequence;
  export_digest_tail = digest_tail;
  export_digest_count = digest_count;
  export_digest_first_sequence = digest_first_sequence;
  export_sample_offset = 0U;
  export_digest_offset = 0U;
  export_packet_offset = 0U;
  export_state = 1U;
  __set_PRIMASK(primask);
  return true;
}

int FormatStatus(char* output, size_t capacity, uint32_t tick_ms) {
  const int count = std::snprintf(output, capacity,
      "TRACEINFO|version=%s|state=%u|trigger=%u|trigger_seq=%lu|next_seq=%lu|raw_first=%lu|raw_count=%lu|marker=%u|marker_seq=%lu|marker_ms=%lu|digest_count=%lu|digest_invalid=%lu|packet_count=%lu|packet_age_ms=%lu|packet_late=%lu|packet_seq_errors=%lu|step_threshold=%ld",
      kReleaseLabel, trace_state, trigger_kind,
      static_cast<unsigned long>(trigger_sequence),
      static_cast<unsigned long>(next_sequence),
      static_cast<unsigned long>(snapshot_first_sequence),
      static_cast<unsigned long>(snapshot_count), marker_valid ? 1U : 0U,
      static_cast<unsigned long>(marker_sequence),
      static_cast<unsigned long>(marker_tick_ms),
      static_cast<unsigned long>(digest_count),
      static_cast<unsigned long>(digest_invalid_count),
      static_cast<unsigned long>(packet_count),
      static_cast<unsigned long>(packet_count),
      static_cast<unsigned long>(packet_late_completion),
      static_cast<unsigned long>(packet_sequence_errors),
      static_cast<long>(kStepThreshold));
  (void)tick_ms;
  return count;
}

bool PollExport(goho::usb::Cdc& cdc) {
  if (export_state == 0U) return false;
  char line[256];
  int count = 0;
  if (export_state == 1U) {
    count = std::snprintf(line, sizeof(line),
      "TRACEBEGIN|version=%s|trigger=%u|trigger_seq=%lu|marker=%u|marker_seq=%lu|marker_ms=%lu|first=%lu|samples=%lu|digest_first=%lu|digests=%lu|packets=%lu|packet_expected=%lu|threshold=%ld\r\n",
        kReleaseLabel, trigger_kind,
        static_cast<unsigned long>(trigger_sequence), marker_valid ? 1U : 0U,
        static_cast<unsigned long>(marker_sequence),
        static_cast<unsigned long>(marker_tick_ms),
        static_cast<unsigned long>(snapshot_first_sequence),
        static_cast<unsigned long>(snapshot_count),
        static_cast<unsigned long>(export_digest_first_sequence),
        static_cast<unsigned long>(export_digest_count),
        static_cast<unsigned long>(export_packet_count),
        static_cast<unsigned long>(export_packet_expected_sequence),
        static_cast<long>(kStepThreshold));
    if (count > 0 && static_cast<size_t>(count) < sizeof(line) &&
        cdc.TryWriteRecord(line, static_cast<size_t>(count))) export_state = 2U;
    return true;
  }
  if (export_state == 2U) {
    if (export_sample_offset >= snapshot_count) {
      export_state = 3U;
      return true;
    }
    const uint32_t seq = snapshot_first_sequence + export_sample_offset;
    Sample sample;
    if (!GetSample(seq, &sample)) {
      export_state = 3U;
      return true;
    }
    count = std::snprintf(line, sizeof(line),
        "TRS|%lu|%d|%d|%d|%d|%d|%d|%u\r\n",
        static_cast<unsigned long>(sample.sequence), sample.dsp_left,
        sample.dsp_right, sample.pcm_left, sample.pcm_right,
        sample.usb_left, sample.usb_right, sample.flags);
    if (count > 0 && static_cast<size_t>(count) < sizeof(line) &&
        cdc.TryWriteRecord(line, static_cast<size_t>(count))) ++export_sample_offset;
    return true;
  }
  if (export_state == 3U) {
    if (export_digest_offset >= export_digest_count) {
      export_state = 4U;
      return true;
    }
    const uint32_t slot = export_digest_tail;
    const uint32_t first_sequence = export_digest_first_sequence +
        export_digest_offset * kDigestFrames;
    count = std::snprintf(line, sizeof(line),
        "TRH|%lu|%u|%u|%u|%u\r\n",
        static_cast<unsigned long>(first_sequence), digest_dsp_crc[slot],
        digest_pcm_crc[slot], digest_usb_crc[slot], digest_flags[slot]);
    if (count > 0 && static_cast<size_t>(count) < sizeof(line) &&
        cdc.TryWriteRecord(line, static_cast<size_t>(count))) {
      export_digest_tail = (export_digest_tail + 1U) % kDigestCapacity;
      ++export_digest_offset;
    }
    return true;
  }
  if (export_state == 4U) {
    if (export_packet_offset >= export_packet_count) {
      export_state = 5U;
      return true;
    }
    const uint32_t slot = export_packet_tail;
    const int16_t delta = packet_sequence_delta[slot];
    const uint32_t first_sequence = export_packet_expected_sequence +
        static_cast<int32_t>(delta);
    const uint32_t frames = packet_frame_count[slot] & 0x3FU;
    const uint32_t flags = packet_flags[slot];
    count = std::snprintf(line, sizeof(line),
        "TRP|%lu|%lu|%u|%u|%u|%u|%u\r\n",
        static_cast<unsigned long>(first_sequence),
        static_cast<unsigned long>(frames), flags,
        static_cast<unsigned>(packet_frame_count[slot] >> 6U),
        static_cast<unsigned>(packet_flags[slot] >> 6U), packet_crc[slot],
        static_cast<unsigned>((flags & kPacketSequenceValid) != 0U));
    if (count > 0 && static_cast<size_t>(count) < sizeof(line) &&
        cdc.TryWriteRecord(line, static_cast<size_t>(count))) {
      export_packet_expected_sequence = first_sequence + frames;
      export_packet_tail = (export_packet_tail + 1U) % kPacketCapacity;
      ++export_packet_offset;
    }
    return true;
  }
  if (export_state == 5U) {
    static const char done[] = "TRACEEND\r\n";
    if (cdc.TryWriteRecord(done, sizeof(done) - 1U)) export_state = 0U;
    return true;
  }
  return true;
}

}  // namespace usb_trace
}  // namespace beads

#endif  // GOHO_BENNU_SAMPLE_TRACE
