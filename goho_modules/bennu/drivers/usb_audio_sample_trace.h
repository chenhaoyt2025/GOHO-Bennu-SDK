#ifndef GOHO_BENNU_DRIVERS_USB_AUDIO_SAMPLE_TRACE_H_
#define GOHO_BENNU_DRIVERS_USB_AUDIO_SAMPLE_TRACE_H_

#ifdef GOHO_BENNU_SAMPLE_TRACE

#include <stddef.h>
#include <stdint.h>
#include "goho_core/usb/usb_cdc.h"

namespace beads {
namespace usb_trace {

static const char kReleaseLabel[] = "0.3.5-B01";

enum Trigger : uint8_t {
  kNoTrigger = 0,
  kManualMark,
  kDspStep,
  kPcmConversionMismatch,
  kCaptureStep,
  kCaptureMismatch,
  kCaptureSequenceGap,
  kPacketSubmitMismatch,
  kPacketBufferChanged,
  kPacketStatusError,
};

struct Sample {
  uint32_t sequence;
  int16_t dsp_left;
  int16_t dsp_right;
  int16_t pcm_left;
  int16_t pcm_right;
  int16_t usb_left;
  int16_t usb_right;
  uint8_t flags;
};

uint32_t BeginAudioBlock(uint32_t frames);
void EndAudioBlock();
void ObserveDsp(uint32_t sequence, int32_t left, int32_t right);
void ObservePcm(uint32_t sequence, int16_t left, int16_t right);
void ObserveCapture(uint32_t sequence, int16_t left, int16_t right);
void ObserveMissingCapture(uint32_t frames);
void PrepareCapturePacket(const uint32_t* frame_sequences,
                          uint32_t frames, uint32_t missing,
                          const uint8_t* payload, uint32_t bytes);
void BeginCaptureSubmit(const uint8_t* payload, uint32_t bytes);
void EndCaptureSubmit(uint32_t status);
uint32_t BeginCaptureCompletion(const uint8_t* payload);
void EndCaptureCompletion(uint32_t token, uint32_t status);
void RecordUsbError(Trigger trigger);

bool IsFrozen();
bool GetSample(uint32_t sequence, Sample* sample);
bool ManualMark(uint32_t tick_ms);
void Clear();
bool BeginExport();
bool PollExport(goho::usb::Cdc& cdc);
int FormatStatus(char* output, size_t capacity, uint32_t tick_ms);

}  // namespace usb_trace
}  // namespace beads

#endif  // GOHO_BENNU_SAMPLE_TRACE
#endif  // GOHO_BENNU_DRIVERS_USB_AUDIO_SAMPLE_TRACE_H_
