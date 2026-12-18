#ifndef GOHO_CORE_USB_MIDI_VERSION_PROTOCOL_H_
#define GOHO_CORE_USB_MIDI_VERSION_PROTOCOL_H_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "goho_core/bootloader/bootloader_identity.h"
#include "goho_core/identity/firmware_version.h"

namespace goho {
namespace usb {
namespace version_protocol {

// The device-info record format is revision 2; CC118 retains the specified
// wire value 1 for this protocol's payload version field.
constexpr std::uint8_t kProtocolVersion = 1U;
constexpr std::uint8_t kMidiChannel = 16U;
constexpr std::uint8_t kStatusControlChange = 0xBFU;
constexpr std::uint8_t kFirstReservedControl = 111U;
constexpr std::uint8_t kLastReservedControl = 119U;
constexpr std::uint8_t kQueryControl = 119U;
constexpr std::uint8_t kQueryValue = 1U;
constexpr std::uint8_t kUsbMidiEventBytes = 4U;
constexpr std::uint8_t kMaxNameBytes = 32U;
constexpr std::uint8_t kBootloaderRecordType = 1U;
constexpr std::uint8_t kApplicationRecordType = 2U;

struct ApplicationIdentity {
  std::uint8_t product_id;
  identity::FirmwareVersion version;
  const char* name;
};

struct DeviceRecord {
  std::uint8_t record_type;
  std::uint8_t bootloader_id;
  identity::FirmwareVersion version;
  const char* name;
  std::uint8_t name_length;
};

typedef bool (*TransmitEvent)(void* context, const std::uint8_t* event,
                              std::uint32_t length);

inline std::uint8_t PrintableAsciiLength(const char* text) noexcept {
  if (text == nullptr) {
    return 0U;
  }
  for (std::uint8_t i = 0U; i < kMaxNameBytes; ++i) {
    const std::uint8_t value = static_cast<std::uint8_t>(text[i]);
    if (value == 0U) {
      return i;
    }
    if (value < 0x20U || value > 0x7EU) {
      return 0U;
    }
  }
  return text[kMaxNameBytes] == '\0' ? kMaxNameBytes : 0U;
}

inline bool IsValidApplicationIdentity(
    const ApplicationIdentity& app) noexcept {
  return app.product_id >= 11U && app.product_id <= 15U &&
         identity::IsValidFirmwareVersion(app.version) &&
         PrintableAsciiLength(app.name) != 0U;
}

inline bool MakeApplicationRecord(const ApplicationIdentity& app,
                                  DeviceRecord* record) noexcept {
  if (record == nullptr || !IsValidApplicationIdentity(app)) {
    return false;
  }
  record->record_type = kApplicationRecordType;
  record->bootloader_id = 0U;
  record->version = app.version;
  record->name = app.name;
  record->name_length = PrintableAsciiLength(app.name);
  return true;
}

inline bool MakeBootloaderRecord(
    const bootloader::BootloaderMetadata* metadata,
    DeviceRecord* record) noexcept {
  if (metadata == nullptr || record == nullptr ||
      !bootloader::ValidateMetadata(*metadata)) {
    return false;
  }
  const char* name = bootloader::BootloaderName(metadata->bootloader_id);
  const std::uint8_t name_length = PrintableAsciiLength(name);
  if (name_length == 0U) {
    return false;
  }
  record->record_type = kBootloaderRecordType;
  record->bootloader_id = metadata->bootloader_id;
  record->version = identity::FirmwareVersion{
      metadata->version_major, metadata->version_minor,
      metadata->version_patch};
  record->name = name;
  record->name_length = name_length;
  return true;
}

/** Builds one four-byte USB-MIDI event for the ordered device-info record. */
inline bool MakeRecordEvent(const DeviceRecord& record, std::uint8_t index,
                            std::uint8_t event[4]) noexcept {
  if (event == nullptr || record.name == nullptr || record.name_length == 0U ||
      record.name_length > kMaxNameBytes ||
      !identity::IsValidFirmwareVersion(record.version) ||
      !((record.record_type == kBootloaderRecordType &&
         record.bootloader_id >= 1U && record.bootloader_id <= 4U) ||
        (record.record_type == kApplicationRecordType &&
         record.bootloader_id == 0U))) {
    return false;
  }
  if (index >= static_cast<std::uint8_t>(9U + record.name_length)) {
    return false;
  }

  event[0] = 0x0BU;  // Cable 0, Control Change event.
  event[1] = kStatusControlChange;
  if (index == 0U) {
    event[2] = 119U;
    event[3] = 2U;
  } else if (index == 1U) {
    event[2] = 118U;
    event[3] = kProtocolVersion;
  } else if (index == 2U) {
    event[2] = 114U;
    event[3] = record.record_type;
  } else if (index == 3U) {
    event[2] = 113U;
    event[3] = record.bootloader_id;
  } else if (index == 4U) {
    event[2] = 117U;
    event[3] = record.version.major;
  } else if (index == 5U) {
    event[2] = 116U;
    event[3] = record.version.minor;
  } else if (index == 6U) {
    event[2] = 115U;
    event[3] = record.version.patch;
  } else if (index == 7U) {
    event[2] = 112U;
    event[3] = record.name_length;
  } else if (index < static_cast<std::uint8_t>(8U + record.name_length)) {
    const std::uint8_t value =
        static_cast<std::uint8_t>(record.name[index - 8U]);
    if (value < 0x20U || value > 0x7EU) {
      return false;
    }
    event[2] = 111U;
    event[3] = value;
  } else {
    event[2] = 119U;
    event[3] = 3U;
  }
  return true;
}

/**
 * Sends one Bootloader record followed by one APP record without allocation.
 * Receive callbacks queue each host query; Poll owns transmission.
 */
class Responder final {
 public:
  Responder() noexcept
      : pending_query_count_(0U), startup_completed_(false),
        response_active_(false), active_is_startup_(false),
        bootloader_valid_(false), application_valid_(false),
        current_record_type_(kBootloaderRecordType), event_index_(0U),
        bootloader_record_{}, application_record_{} {}

  bool ConsumeEventPacket(const std::uint8_t* event) noexcept {
    if (event == nullptr || (event[0] & 0x0FU) != 0x0BU ||
        event[1] != kStatusControlChange ||
        event[2] < kFirstReservedControl ||
        event[2] > kLastReservedControl) {
      return false;
    }
    if (event[2] == kQueryControl && event[3] == kQueryValue) {
      QueueQuery();
    }
    return true;
  }

  std::uint32_t FilterReservedPackets(std::uint8_t* data,
                                      std::uint32_t length) noexcept {
    if (data == nullptr) {
      return 0U;
    }
    const std::uint32_t complete =
        length - (length % kUsbMidiEventBytes);
    std::uint32_t input = 0U;
    std::uint32_t output = 0U;
    while (input < complete) {
      if (!ConsumeEventPacket(&data[input])) {
        for (std::uint32_t byte = 0U; byte < kUsbMidiEventBytes; ++byte) {
          data[output + byte] = data[input + byte];
        }
        output += kUsbMidiEventBytes;
      }
      input += kUsbMidiEventBytes;
    }
    while (input < length) {
      data[output++] = data[input++];
    }
    return output;
  }

  void Poll(bool midi_ready, const bootloader::BootloaderMetadata* metadata,
            const ApplicationIdentity& app, TransmitEvent transmit,
            void* context) noexcept {
    if (!midi_ready || transmit == nullptr) {
      if (response_active_) {
        if (active_is_startup_) {
          startup_completed_ = false;
        } else {
          QueueQuery();
        }
      }
      response_active_ = false;
      event_index_ = 0U;
      return;
    }

    if (!response_active_) {
      const bool startup = !startup_completed_;
      if (!startup && !TakePendingQuery()) {
        return;
      }
      BeginResponse(startup, metadata, app);
      if (!response_active_) {
        if (startup) {
          startup_completed_ = true;
        }
        return;
      }
    }

    const DeviceRecord* record = CurrentRecord();
    if (record == nullptr) {
      FinishRecord();
      return;
    }
    std::uint8_t event[kUsbMidiEventBytes] = {};
    if (!MakeRecordEvent(*record, event_index_, event) ||
        !transmit(context, event, sizeof(event))) {
      return;
    }
    ++event_index_;
    if (event_index_ >= static_cast<std::uint8_t>(9U + record->name_length)) {
      FinishRecord();
    }
  }

  void Reset() noexcept {
    if (response_active_) {
      if (active_is_startup_) {
        startup_completed_ = false;
      } else {
        QueueQuery();
      }
    }
    response_active_ = false;
    event_index_ = 0U;
  }

 private:
  void QueueQuery() noexcept {
    std::uint32_t pending =
        pending_query_count_.load(std::memory_order_relaxed);
    while (pending != std::numeric_limits<std::uint32_t>::max() &&
           !pending_query_count_.compare_exchange_weak(
               pending, pending + 1U, std::memory_order_release,
               std::memory_order_relaxed)) {
    }
  }

  bool TakePendingQuery() noexcept {
    std::uint32_t pending =
        pending_query_count_.load(std::memory_order_acquire);
    while (pending != 0U) {
      if (pending_query_count_.compare_exchange_weak(
              pending, pending - 1U, std::memory_order_acq_rel,
              std::memory_order_acquire)) {
        return true;
      }
    }
    return false;
  }

  void BeginResponse(bool startup,
                     const bootloader::BootloaderMetadata* metadata,
                     const ApplicationIdentity& app) noexcept {
    active_is_startup_ = startup;
    event_index_ = 0U;
    bootloader_valid_ = MakeBootloaderRecord(metadata, &bootloader_record_);
    application_valid_ = MakeApplicationRecord(app, &application_record_);
    current_record_type_ = bootloader_valid_ ? kBootloaderRecordType
                                             : kApplicationRecordType;
    response_active_ = bootloader_valid_ || application_valid_;
  }

  const DeviceRecord* CurrentRecord() const noexcept {
    if (current_record_type_ == kBootloaderRecordType && bootloader_valid_) {
      return &bootloader_record_;
    }
    if (current_record_type_ == kApplicationRecordType && application_valid_) {
      return &application_record_;
    }
    return nullptr;
  }

  void FinishRecord() noexcept {
    if (current_record_type_ == kBootloaderRecordType && application_valid_) {
      current_record_type_ = kApplicationRecordType;
      event_index_ = 0U;
      return;
    }
    response_active_ = false;
    event_index_ = 0U;
    if (active_is_startup_) {
      startup_completed_ = true;
    }
  }

  // Keep one count per host query so refreshes during an active response are
  // sent later as distinct Bootloader + APP record pairs.
  std::atomic<std::uint32_t> pending_query_count_;
  bool startup_completed_;
  bool response_active_;
  bool active_is_startup_;
  bool bootloader_valid_;
  bool application_valid_;
  std::uint8_t current_record_type_;
  std::uint8_t event_index_;
  DeviceRecord bootloader_record_;
  DeviceRecord application_record_;
};

}  // namespace version_protocol
}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_MIDI_VERSION_PROTOCOL_H_
