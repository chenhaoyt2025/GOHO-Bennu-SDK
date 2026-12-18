#ifndef GOHO_CORE_USB_USB_COMPOSITE_DEVICE_H_
#define GOHO_CORE_USB_USB_COMPOSITE_DEVICE_H_

#include <stdint.h>

#ifdef __cplusplus
namespace goho {
namespace usb {

/** Starts GOHO H743 USB class instances selected by the product build. */
bool InitCompositeDevice() noexcept;

/** Stops the initialized composite device instances and releases USB state. */
void DeInitCompositeDevice() noexcept;

/** Services the selected USB backend from the foreground loop when required. */
void PollCompositeDevice() noexcept;

}  // namespace usb
}  // namespace goho
#endif

#define GOHO_USB_PORT_FS 1U
#define GOHO_USB_PORT_HS 2U

#ifdef __cplusplus
extern "C" {
#endif

uint8_t GohoUsb_CdcIsConfigured(void);
uint8_t GohoUsb_CdcTransmit(uint8_t* data, uint16_t length);
void GohoUsb_CdcPortConfigured(uint8_t port);
void GohoUsb_CdcPortDeconfigured(uint8_t port);
void GohoUsb_CdcReceiveFromPort(uint8_t port, uint8_t* data,
                                uint32_t* length);

void GohoUsb_MidiPortDeconfigured(uint8_t port);
void GohoUsb_MidiReceiveFromPort(uint8_t port, uint8_t* data,
                                 uint32_t length);
uint8_t GohoUsb_MidiIsConfigured(void);
uint8_t GohoUsb_MidiTransmit(const uint8_t* data, uint32_t length);

void GohoUsb_AudioPortDeconfigured(uint8_t port);
void GohoUsb_AudioStartFromPort(uint8_t port);
void GohoUsb_AudioStopFromPort(uint8_t port);
void GohoUsb_AudioReceiveFromPort(uint8_t port, const uint8_t* data,
                                  uint32_t length);
void GohoUsb_AudioTransmitFromPort(uint8_t port, uint8_t* data,
                                   uint32_t length);

#ifdef __cplusplus
}
#endif

#endif  // GOHO_CORE_USB_USB_COMPOSITE_DEVICE_H_
