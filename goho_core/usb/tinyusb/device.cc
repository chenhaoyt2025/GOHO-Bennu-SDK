#include "goho_core/usb/usb_composite_device.h"
#include "goho_core/usb/usb_cdc.h"
#include "stm32h7xx_hal.h"
#include "tusb.h"
#include "device/dcd.h"
#if defined(GOHO_BENNU_TINYUSB_TRACE)
#include "audio_trace.h"
#endif
extern "C" void GohoUsb_MidiReceive(uint8_t*, uint32_t);
namespace goho { namespace usb {
bool InitCompositeDevice() noexcept {
  HAL_PWREx_EnableUSBVoltageDetector();
  if (!(PWR->CR3 & PWR_CR3_USB33RDY)) HAL_PWREx_EnableUSBReg();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  GPIO_InitTypeDef pin{};
  pin.Pin = GPIO_PIN_14 | GPIO_PIN_15;
  pin.Mode = GPIO_MODE_AF_PP;
  pin.Alternate = GPIO_AF12_OTG2_FS;
  pin.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &pin);
  __HAL_RCC_USB_OTG_HS_CLK_ENABLE();
  HAL_NVIC_SetPriority(OTG_HS_IRQn, 6, 0);
  tud_configure_dwc2_t config = CFG_TUD_CONFIGURE_DWC2_DEFAULT;
  config.vbus_sensing = false;
  tud_configure(1, TUD_CFGID_DWC2, &config);
  const tusb_rhport_init_t init = {TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  return tusb_init(1, &init);
}
void DeInitCompositeDevice() noexcept {
  if (tud_inited()) tud_deinit(1);
  __HAL_RCC_USB_OTG_HS_CLK_DISABLE();
}
}}
extern "C" void OTG_HS_IRQHandler() { tud_int_handler(1); }
extern "C" uint32_t tusb_time_millis_api() { return HAL_GetTick(); }
extern "C" void tud_cdc_rx_cb(uint8_t) {
  uint8_t packet[64];
  uint32_t size = tud_cdc_read(packet, sizeof(packet));
  goho::usb::Cdc::ReceiveCallback(packet, &size);
}
extern "C" void tud_midi_rx_cb(uint8_t) {
  uint8_t packet[4];
  while (tud_midi_packet_read(packet)) GohoUsb_MidiReceive(packet, 4);
}
uint8_t GohoUsb_CdcIsConfigured() { return tud_mounted(); }
uint8_t GohoUsb_CdcTransmit(uint8_t* data, uint16_t size) {
  if (tud_cdc_write_available() < size) return 1;
  const auto sent = tud_cdc_write(data, size);
  tud_cdc_write_flush();
  return sent == size ? 0 : 1;
}
uint8_t GohoUsb_MidiIsConfigured() { return tud_midi_mounted(); }
uint8_t GohoUsb_MidiTransmit(const uint8_t* data, uint32_t length) {
  return length == 4 && tud_midi_packet_write(data);
}
namespace goho { namespace usb {
void PollCompositeDevice() noexcept {
  if (tud_inited()) {
#if defined(GOHO_BENNU_TINYUSB_TRACE)
    goho::usb::trace::RecordUsbTaskPoll(HAL_GetTick());
#endif
    tud_task_ext(0, false);
  }
}
}}

#if defined(GOHO_BENNU_TINYUSB_TRACE)
extern "C" bool __real_dcd_edpt_xfer_fifo(uint8_t, uint8_t, tu_fifo_t*,
                                           uint16_t, bool);
extern "C" bool __wrap_dcd_edpt_xfer_fifo(uint8_t rhport, uint8_t ep_addr,
                                           tu_fifo_t* fifo, uint16_t bytes,
                                           bool is_isr) {
  const bool submitted = __real_dcd_edpt_xfer_fifo(
      rhport, ep_addr, fifo, bytes, is_isr);
  goho::usb::trace::RecordDcdSubmit(rhport, ep_addr, bytes, submitted,
                                     HAL_GetTick());
  return submitted;
}

extern "C" void __real_dcd_event_handler(dcd_event_t const*, bool);
extern "C" TU_ATTR_FAST_FUNC void __wrap_dcd_event_handler(
    dcd_event_t const* event, bool in_isr) {
  if (event != nullptr && event->event_id == DCD_EVENT_XFER_COMPLETE) {
    goho::usb::trace::RecordDcdCompletion(
        event->rhport, event->xfer_complete.ep_addr,
        event->xfer_complete.len, event->xfer_complete.result,
        HAL_GetTick());
  }
  __real_dcd_event_handler(event, in_isr);
}
#endif
