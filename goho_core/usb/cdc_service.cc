#include "goho_core/usb/cdc_service.h"

#include <cmath>
#include <cstdio>

#include "goho_core/usb/product_identity.h"

namespace goho {
namespace usb {
namespace cdc {
namespace {

bool IsEmptyArgument(const char* argument) noexcept {
  if (argument == nullptr) {
    return true;
  }
  while (*argument == ' ' || *argument == '\t') {
    ++argument;
  }
  return *argument == '\0';
}

}  // namespace

bool IsCommand(const char* command, const char* expected) noexcept {
  if (command == nullptr || expected == nullptr) {
    return false;
  }
  while (*command != '\0' && *expected != '\0') {
    char left = *command++;
    char right = *expected++;
    if (left >= 'a' && left <= 'z') {
      left = static_cast<char>(left - 'a' + 'A');
    }
    if (right >= 'a' && right <= 'z') {
      right = static_cast<char>(right - 'a' + 'A');
    }
    if (left != right) {
      return false;
    }
  }
  return *command == '\0' && *expected == '\0';
}

bool ParseMonitorPageDigit(std::uint8_t byte,
                           std::uint8_t* page) noexcept {
  if (page == nullptr || byte < static_cast<std::uint8_t>('0') ||
      byte > static_cast<std::uint8_t>('9')) {
    return false;
  }
  *page = static_cast<std::uint8_t>(byte - static_cast<std::uint8_t>('0'));
  return true;
}

bool AppendNormalized(char* line, std::size_t capacity,
                      std::size_t* length, const char* name,
                      float value) noexcept {
  if (line == nullptr || length == nullptr || name == nullptr ||
      capacity == 0U || *length >= capacity) {
    return false;
  }
  if (!std::isfinite(value) || value < 0.0f) {
    value = 0.0f;
  } else if (value > 1.0f) {
    value = 1.0f;
  }
  const unsigned milli = static_cast<unsigned>(value * 1000.0f + 0.5f);
  const std::size_t remaining = capacity - *length;
  const int written = std::snprintf(line + *length, remaining,
      " %s=%u.%03u", name, milli / 1000U, milli % 1000U);
  if (written < 0 || static_cast<std::size_t>(written) >= remaining) {
    *length = capacity - 1U;
    return false;
  }
  *length += static_cast<std::size_t>(written);
  return true;
}

bool FormatMonitorValue(char* line, std::size_t capacity,
                        const char* group, unsigned index,
                        const char* name, float value) noexcept {
  if (line == nullptr || capacity == 0U || group == nullptr || name == nullptr) {
    return false;
  }
  if (!std::isfinite(value)) {
    value = 0.0f;
  }
  const int written = std::snprintf(line, capacity, "%s %u %s = %.3f",
                                    group, index, name, value);
  return written >= 0 && static_cast<std::size_t>(written) < capacity;
}

void WriteBootBanner(LineWriter writer, void* context) noexcept {
  if (writer == nullptr) {
    return;
  }
  char identity[96];
  std::snprintf(identity, sizeof(identity), "BOOT %s v%s",
                GOHO_USB_PRODUCT_STRING, GOHO_FIRMWARE_VERSION_LABEL);
  writer(context, identity);
  writer(context, "BOOT USB CDC READY");
  writer(context, "BOOT USB AUDIO READY");
  writer(context, "BOOT USB MIDI READY");
}

void WriteCommonHelp(LineWriter writer, void* context) noexcept {
  if (writer != nullptr) {
    writer(context, "OK common: HELP | PING | STATUS | XXX");
  }
}

bool HandleVirtualDiskCommand(const char* command, const char* argument,
                              const VirtualDiskHooks& hooks) noexcept {
  if (!IsCommand(command, "XXX") || !IsEmptyArgument(argument)) {
    return false;
  }
  if (hooks.request_virtual_disk == nullptr || hooks.write_line == nullptr ||
      hooks.poll_usb == nullptr || hooks.delay_ms == nullptr ||
      hooks.reset_to_bootloader == nullptr) {
    return false;
  }

  hooks.request_virtual_disk(hooks.context);
  hooks.write_line(hooks.context, "OK entering virtual disk");
  for (std::uint32_t i = 0U; i < 100U; ++i) {
    hooks.poll_usb(hooks.context);
    hooks.delay_ms(hooks.context, 1U);
  }
  hooks.reset_to_bootloader(hooks.context);
  return true;
}

}  // namespace cdc
}  // namespace usb
}  // namespace goho
