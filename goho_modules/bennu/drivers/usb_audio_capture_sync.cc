#ifdef GOHO_BENNU_CAPTURE_SYNC

#include "bennu/drivers/usb_audio.h"
#include "bennu/drivers/usb_capture_pacer.h"
#include "usbd_audio.h"

extern "C" uint16_t GohoUsb_AudioCapturePacketBytes(
    USBD_HandleTypeDef* device, uint8_t streaming) {
  const auto* pcd = static_cast<const PCD_HandleTypeDef*>(device->pData);
  const auto* registers = reinterpret_cast<const volatile USB_OTG_DeviceTypeDef*>(
      reinterpret_cast<uintptr_t>(pcd->Instance) + USB_OTG_DEVICE_BASE);
  // Use the device's received SOF number. USB_GetCurrentFrame reads the
  // host-controller register and cannot time an isochronous device stream.
  const auto frame = ((registers->DSTS & USB_OTG_DSTS_FNSOF_Msk) >>
      USB_OTG_DSTS_FNSOF_Pos) & beads::UsbCapturePacer::kUsbFrameMask;
  static_assert(AUDIO_IN_MAX_PACKET == beads::UsbCapturePacer::kMaxFrames * 4U,
                "The largest capture packet must fit the IN endpoint");
  return beads::UsbAudio::CapturePacketFrames(
      frame, streaming != 0U) * 4U;
}

extern "C" void GohoUsb_AudioCaptureStreamReset(void) {
  beads::UsbAudio::ResetCapturePacer();
}

#endif
