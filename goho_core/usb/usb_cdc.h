#ifndef GOHO_CORE_USB_USB_CDC_H_
#define GOHO_CORE_USB_USB_CDC_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace usb {

/** Buffered CDC transport shared by every GOHO H743 product. */
class Cdc final {
 public:
  Cdc() noexcept
      : initialized_(false), transfer_in_progress_(false), tx_head_(0U),
        tx_tail_(0U), rx_head_(0U), rx_tail_(0U), rx_overflow_(false) { }
  ~Cdc() = default;

  bool Init();
  void DeInit();
  bool Write(const std::uint8_t* data, std::size_t size);
  bool Write(const char* text);
#ifdef GOHO_BENNU_USB_AUDIO_DIAG
  bool TryWriteRecord(const char* text, std::size_t size);
#endif
  bool ReadByte(std::uint8_t* byte);
  void Poll();
  bool configured() const;
  bool initialized() const { return initialized_; }
  static void ReceiveCallback(std::uint8_t* data, std::uint32_t* size);

  Cdc(const Cdc&) = delete;
  Cdc& operator=(const Cdc&) = delete;

 private:
  void Service();
  void Receive(const std::uint8_t* data, std::uint32_t size);
  bool initialized_;
  bool transfer_in_progress_;
  std::uint16_t tx_head_;
  std::uint16_t tx_tail_;
  std::uint8_t tx_buffer_[512];
  std::uint8_t packet_[64];
  std::uint16_t rx_head_;
  std::uint16_t rx_tail_;
  std::uint8_t rx_buffer_[512];
  bool rx_overflow_;

  static Cdc* active_instance_;
};

}  // namespace usb
}  // namespace goho

extern "C" void GohoUsb_CdcReceive(std::uint8_t* data,
                                   std::uint32_t* size);

#endif  // GOHO_CORE_USB_USB_CDC_H_
