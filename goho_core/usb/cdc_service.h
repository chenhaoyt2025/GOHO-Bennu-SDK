#ifndef GOHO_CORE_USB_CDC_SERVICE_H_
#define GOHO_CORE_USB_CDC_SERVICE_H_

#include <cstddef>
#include <cstdint>

namespace goho {
namespace usb {
namespace cdc {

typedef void (*LineWriter)(void* context, const char* line);
typedef void (*ServiceAction)(void* context);
typedef void (*DelayMs)(void* context, std::uint32_t milliseconds);

struct VirtualDiskHooks {
  void* context;
  LineWriter write_line;
  ServiceAction request_virtual_disk;
  ServiceAction poll_usb;
  DelayMs delay_ms;
  ServiceAction reset_to_bootloader;
};

/** Case-insensitive command comparison shared by GOHO product CDC consoles. */
bool IsCommand(const char* command, const char* expected) noexcept;

/** Converts a single ASCII monitor-page key (`0` through `9`) to its page. */
bool ParseMonitorPageDigit(std::uint8_t byte,
                           std::uint8_t* page) noexcept;

/** Appends a finite normalized value as ` name=0.000` into a text row. */
bool AppendNormalized(char* line, std::size_t capacity,
                      std::size_t* length, const char* name,
                      float value) noexcept;

/** Formats one monitor item using the established BEADS row layout. */
bool FormatMonitorValue(char* line, std::size_t capacity,
                        const char* group, unsigned index,
                        const char* name, float value) noexcept;

/** Writes the common product/version/release startup banner. */
void WriteBootBanner(LineWriter writer, void* context) noexcept;

/** Writes the shared command summary before a module adds its own commands. */
void WriteCommonHelp(LineWriter writer, void* context) noexcept;

/** Handles XXX with the GOHO one-shot marker and Bootloader reset sequence. */
bool HandleVirtualDiskCommand(const char* command, const char* argument,
                              const VirtualDiskHooks& hooks) noexcept;

}  // namespace cdc
}  // namespace usb
}  // namespace goho

#endif  // GOHO_CORE_USB_CDC_SERVICE_H_
