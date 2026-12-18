#include "bennu/drivers/usb_audio_diag.h"
#ifdef GOHO_BENNU_SAMPLE_TRACE
#include "bennu/drivers/usb_audio_sample_trace.h"
#endif

#ifdef GOHO_BENNU_USB_AUDIO_DIAG
#include "usbd_audio.h"
#include "usbd_core.h"

namespace {
namespace diag = beads::usb_diag;
// Standard Bennu composite Audio endpoints. CDC and MIDI use separate addresses.
constexpr uint8_t kPlayback = 0x03U;
constexpr uint8_t kCapture = 0x82U;
constexpr uint8_t kCaptureNumber = kCapture & 0x0FU;

void ObserveAltSettings(USBD_HandleTypeDef* device) {
  const USBD_AUDIO_HandleTypeDef* audio = nullptr;
  if (device->dev_state == USBD_STATE_CONFIGURED) {
    for (unsigned i = 0; i < USBD_MAX_SUPPORTED_CLASS; ++i) {
      if (device->tclasslist[i].ClassType == CLASS_TYPE_AUDIO) {
        audio = static_cast<const USBD_AUDIO_HandleTypeDef*>(
            device->pClassDataCmsit[i]);
        break;
      }
    }
  }
  diag::UsbAlt(false, audio && audio->out_alt_setting != 0);
  diag::UsbAlt(true, audio && audio->in_alt_setting != 0);
}
}  // namespace

extern "C" {
decltype(USBD_LL_Transmit) __real_USBD_LL_Transmit;
decltype(USBD_LL_PrepareReceive) __real_USBD_LL_PrepareReceive;
decltype(USBD_LL_DataOutStage) __real_USBD_LL_DataOutStage;
decltype(USBD_LL_DataInStage) __real_USBD_LL_DataInStage;
decltype(USBD_LL_IsoOUTIncomplete) __real_USBD_LL_IsoOUTIncomplete;
decltype(USBD_LL_IsoINIncomplete) __real_USBD_LL_IsoINIncomplete;
decltype(USBD_LL_SetupStage) __real_USBD_LL_SetupStage;
decltype(USBD_LL_Reset) __real_USBD_LL_Reset;
decltype(USBD_LL_Suspend) __real_USBD_LL_Suspend;
decltype(USBD_LL_Resume) __real_USBD_LL_Resume;

USBD_StatusTypeDef __wrap_USBD_LL_Transmit(
    USBD_HandleTypeDef* device, uint8_t endpoint, uint8_t* data, uint32_t size) {
#ifdef GOHO_BENNU_SAMPLE_TRACE
  if (endpoint == kCapture) {
    beads::usb_trace::BeginCaptureSubmit(data, size);
  }
#endif
  const auto status = __real_USBD_LL_Transmit(device, endpoint, data, size);
  if (endpoint == kCapture) {
    diag::UsbSubmit(true, status, size);
#ifdef GOHO_BENNU_SAMPLE_TRACE
    beads::usb_trace::EndCaptureSubmit(status);
#endif
  }
  return status;
}

USBD_StatusTypeDef __wrap_USBD_LL_PrepareReceive(
    USBD_HandleTypeDef* device, uint8_t endpoint, uint8_t* data, uint32_t size) {
  const auto status = __real_USBD_LL_PrepareReceive(device, endpoint, data, size);
  if (endpoint == kPlayback) diag::UsbSubmit(false, status, size);
  return status;
}

USBD_StatusTypeDef __wrap_USBD_LL_DataOutStage(
    USBD_HandleTypeDef* device, uint8_t endpoint, uint8_t* data) {
  if (endpoint == kPlayback) {
    diag::UsbPacket(false, USBD_LL_GetRxDataSize(device, endpoint));
  }
  return __real_USBD_LL_DataOutStage(device, endpoint, data);
}

USBD_StatusTypeDef __wrap_USBD_LL_DataInStage(
    USBD_HandleTypeDef* device, uint8_t endpoint, uint8_t* data) {
  // Account for the completed packet before the class submits the next one.
  if (endpoint == kCaptureNumber) {
    diag::UsbPacket(true, 0U);
#ifdef GOHO_BENNU_SAMPLE_TRACE
    const uint32_t token = beads::usb_trace::BeginCaptureCompletion(data);
#else
    const uint32_t token = 0U;
#endif
    const auto status = __real_USBD_LL_DataInStage(device, endpoint, data);
#ifdef GOHO_BENNU_SAMPLE_TRACE
    beads::usb_trace::EndCaptureCompletion(token, status);
#endif
    return status;
  }
  return __real_USBD_LL_DataInStage(device, endpoint, data);
}

USBD_StatusTypeDef __wrap_USBD_LL_IsoOUTIncomplete(
    USBD_HandleTypeDef* device, uint8_t endpoint) {
  if ((endpoint & 0x0FU) == kPlayback) diag::UsbIncomplete(false);
  return __real_USBD_LL_IsoOUTIncomplete(device, endpoint);
}

USBD_StatusTypeDef __wrap_USBD_LL_IsoINIncomplete(
    USBD_HandleTypeDef* device, uint8_t endpoint) {
  if ((endpoint & 0x0FU) == kCaptureNumber) diag::UsbIncomplete(true);
  return __real_USBD_LL_IsoINIncomplete(device, endpoint);
}

USBD_StatusTypeDef __wrap_USBD_LL_SetupStage(
    USBD_HandleTypeDef* device, uint8_t* request) {
  const bool observe = (request[0] & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_STANDARD &&
      (request[1] == USB_REQ_SET_INTERFACE || request[1] == USB_REQ_SET_CONFIGURATION);
  const auto status = __real_USBD_LL_SetupStage(device, request);
  if (observe) ObserveAltSettings(device);
  return status;
}

USBD_StatusTypeDef __wrap_USBD_LL_Reset(USBD_HandleTypeDef* device) {
  diag::UsbReset();
  return __real_USBD_LL_Reset(device);
}

USBD_StatusTypeDef __wrap_USBD_LL_Suspend(USBD_HandleTypeDef* device) {
  diag::UsbSuspend(true);
  return __real_USBD_LL_Suspend(device);
}

USBD_StatusTypeDef __wrap_USBD_LL_Resume(USBD_HandleTypeDef* device) {
  diag::UsbSuspend(false);
  return __real_USBD_LL_Resume(device);
}
}  // extern "C"
#endif
