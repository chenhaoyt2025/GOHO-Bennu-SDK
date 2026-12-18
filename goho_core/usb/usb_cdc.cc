#include "goho_core/usb/usb_cdc.h"
#include "goho_core/usb/usb_composite_device.h"

#include <cstring>
#include <cstdint>

namespace {
constexpr std::uint16_t kTxBufferSize = 512U;
constexpr std::uint16_t kRxBufferSize = 512U;
constexpr std::uint16_t kPacketSize = 64U;
}

extern "C" {
uint8_t GohoUsb_CdcIsConfigured(void);
uint8_t GohoUsb_CdcTransmit(uint8_t* data, uint16_t length);
}

namespace goho {
namespace usb {
Cdc* Cdc::active_instance_ = NULL;

bool Cdc::Init() {
  if (initialized_) {
    return true;
  }
  initialized_ = false;
  transfer_in_progress_ = false;
  tx_head_ = 0U;
  tx_tail_ = 0U;
  rx_head_ = 0U;
  rx_tail_ = 0U;
  rx_overflow_ = false;

  if (!goho::usb::InitCompositeDevice()) {
    return false;
  }
  active_instance_ = this;
  initialized_ = true;
  return true;
}

void Cdc::DeInit() {
  if (!initialized_) {
    return;
  }
  goho::usb::DeInitCompositeDevice();
  initialized_ = false;
  transfer_in_progress_ = false;
  tx_head_ = 0;
  tx_tail_ = 0;
  rx_head_ = 0;
  rx_tail_ = 0;
  if (active_instance_ == this) {
    active_instance_ = NULL;
  }
}

bool Cdc::Write(const std::uint8_t* data, std::size_t size) {
  if (!initialized_ || data == NULL) {
    return false;
  }

  bool success = true;
  for (size_t i = 0; i < size; ++i) {
    const uint16_t next = static_cast<uint16_t>(
        (tx_head_ + 1U) % kTxBufferSize);
    if (next == tx_tail_) {
      success = false;
      break;
    }
    tx_buffer_[tx_head_] = data[i];
    tx_head_ = next;
  }
  Service();
  return success;
}

bool Cdc::Write(const char* text) {
  if (text == NULL) {
    return false;
  }
  return Write(reinterpret_cast<const uint8_t*>(text), std::strlen(text));
}

#ifdef GOHO_BENNU_USB_AUDIO_DIAG
bool Cdc::TryWriteRecord(const char* text, std::size_t size) {
  const size_t available = (tx_tail_ + kTxBufferSize - tx_head_ - 1U) %
      kTxBufferSize;
  return configured() && size <= available &&
      Write(reinterpret_cast<const uint8_t*>(text), size);
}
#endif

bool Cdc::ReadByte(std::uint8_t* byte) {
  if (!initialized_ || byte == NULL) {
    return false;
  }
  const uint16_t tail = rx_tail_;
  if (tail == rx_head_) {
    return false;
  }
  *byte = rx_buffer_[tail];
  rx_tail_ = static_cast<uint16_t>((tail + 1U) % kRxBufferSize);
  return true;
}

void Cdc::Poll() {
  PollCompositeDevice();
  Service();
}

bool Cdc::configured() const {
  return initialized_ && GohoUsb_CdcIsConfigured() != 0U;
}

void Cdc::Service() {
  if (!initialized_ || tx_head_ == tx_tail_ || !configured()) {
    return;
  }

  std::uint16_t count = 0;
  std::uint16_t index = tx_tail_;
  while (count < kPacketSize && index != tx_head_) {
    packet_[count++] = tx_buffer_[index];
    index = static_cast<uint16_t>((index + 1U) % kTxBufferSize);
  }

  if (GohoUsb_CdcTransmit(packet_, count) == 0U) {
    tx_tail_ = index;
    transfer_in_progress_ = true;
  }
}

void Cdc::Receive(const std::uint8_t* data, std::uint32_t size) {
  if (!initialized_ || data == NULL) {
    return;
  }
  std::uint16_t head = rx_head_;
  for (std::uint32_t i = 0; i < size; ++i) {
    const std::uint16_t next = static_cast<std::uint16_t>(
        (head + 1U) % kRxBufferSize);
    if (next == rx_tail_) {
      rx_overflow_ = true;
      break;
    }
    rx_buffer_[head] = data[i];
    head = next;
  }
  rx_head_ = head;
}

void Cdc::ReceiveCallback(std::uint8_t* data, std::uint32_t* size) {
  if (active_instance_ != NULL && size != NULL) {
    active_instance_->Receive(data, *size);
  }
}

}  // namespace usb
}  // namespace goho

extern "C" void GohoUsb_CdcReceive(std::uint8_t* data, std::uint32_t* size) {
  goho::usb::Cdc::ReceiveCallback(data, size);
}
