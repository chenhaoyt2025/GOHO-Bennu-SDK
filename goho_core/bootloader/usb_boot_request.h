#ifndef GOHO_CORE_BOOTLOADER_USB_BOOT_REQUEST_H_
#define GOHO_CORE_BOOTLOADER_USB_BOOT_REQUEST_H_

#include <stdint.h>

#include "stm32h7xx_hal.h"

namespace goho {
namespace usb_boot_request {

// Four ASCII X bytes are used by the verified BeadsX CDC command path.
// The application sends XXX, waits briefly for the CDC acknowledgement, then
// resets. The bootloader consumes this one-shot marker before button checks.
constexpr uint32_t kVirtualDiskMagic = 0x58585858UL;
constexpr uint32_t kSystemDfuMagic = 0x44465521UL;
constexpr uint32_t kSkipMediaEntryMagic = 0x4D454449UL;
constexpr uint32_t kUpdateRecoveryMagic = 0x55504454UL;

enum UpdateFailureCode : uint32_t {
  kUpdateFailureNone = 0U,
  kUpdateFailureNoLease = 1U,
  kUpdateFailureImageBounds = 2U,
  kUpdateFailureVector = 3U,
  kUpdateFailureSourceRead = 4U,
  kUpdateFailureSourceChanged = 5U,
  kUpdateFailureFlashProgram = 6U,
  kUpdateFailureFlashVerify = 7U,
};

enum FlashFailureOperation : uint32_t {
  kFlashFailureNoDetail = 0U,
  kFlashFailureInvalidPage = 1U,
  kFlashFailureUnlock = 2U,
  kFlashFailureErase = 3U,
  kFlashFailureProgramWord = 4U,
  kFlashFailureLock = 5U,
};

inline void EnableBackupRegisterAccess() {
  __HAL_RCC_RTC_CLK_ENABLE();
  HAL_PWR_EnableBkUpAccess();
}

inline void RequestVirtualDisk() {
  EnableBackupRegisterAccess();
  RTC->BKP0R = kVirtualDiskMagic;
  __DSB();
}

inline bool ConsumeVirtualDiskRequest() {
  EnableBackupRegisterAccess();
  if (RTC->BKP0R != kVirtualDiskMagic) {
    return false;
  }
  RTC->BKP0R = 0U;
  __DSB();
  return true;
}

// Request a one-shot handoff to the STM32H743 system-memory USB DFU bootloader.
inline void RequestSystemDfu() {
  EnableBackupRegisterAccess();
  RTC->BKP8R = kSystemDfuMagic;
  __DSB();
}

inline bool ConsumeSystemDfuRequest() {
  EnableBackupRegisterAccess();
  if (RTC->BKP8R != kSystemDfuMagic) {
    return false;
  }
  RTC->BKP8R = 0U;
  __DSB();
  return true;
}

// Prevent the Media key used to leave MSC from re-entering MSC after reset.
inline void RequestSkipMediaEntryOnce() {
  EnableBackupRegisterAccess();
  RTC->BKP9R = kSkipMediaEntryMagic;
  __DSB();
}

inline bool ConsumeSkipMediaEntryOnce() {
  EnableBackupRegisterAccess();
  if (RTC->BKP9R != kSkipMediaEntryMagic) {
    return false;
  }
  RTC->BKP9R = 0U;
  __DSB();
  return true;
}

// Keep the GOHO bootloader active after a power loss or failed Flash update.
// BKP1R is separate from the one-shot application request in BKP0R.
inline void MarkUpdateRecoveryRequired() {
  EnableBackupRegisterAccess();
  RTC->BKP1R = kUpdateRecoveryMagic;
  __DSB();
}

inline bool UpdateRecoveryRequired() {
  EnableBackupRegisterAccess();
  return RTC->BKP1R == kUpdateRecoveryMagic;
}

inline void ClearUpdateRecoveryRequired() {
  EnableBackupRegisterAccess();
  RTC->BKP1R = 0U;
  __DSB();
}

// Preserve the last MSC failure across the automatic recovery reset so the
// next virtual-disk README can identify the exact stage that failed.
inline void RecordUpdateFailure(UpdateFailureCode code) {
  EnableBackupRegisterAccess();
  RTC->BKP2R = static_cast<uint32_t>(code);
  __DSB();
}

inline UpdateFailureCode LastUpdateFailure() {
  EnableBackupRegisterAccess();
  return static_cast<UpdateFailureCode>(RTC->BKP2R);
}

inline void ClearUpdateFailure() {
  EnableBackupRegisterAccess();
  RTC->BKP2R = 0U;
  RTC->BKP3R = 0U;
  RTC->BKP4R = 0U;
  RTC->BKP5R = 0U;
  RTC->BKP6R = 0U;
  RTC->BKP7R = 0U;
  __DSB();
}

inline void RecordFlashFailure(FlashFailureOperation operation,
                               uint32_t address, uint32_t hal_status,
                               uint32_t hal_error, uint32_t sector_error) {
  EnableBackupRegisterAccess();
  RTC->BKP3R = static_cast<uint32_t>(operation);
  RTC->BKP4R = address;
  RTC->BKP5R = hal_status;
  RTC->BKP6R = hal_error;
  RTC->BKP7R = sector_error;
  __DSB();
}

inline uint32_t LastFlashFailureOperation() {
  EnableBackupRegisterAccess();
  return RTC->BKP3R;
}

inline uint32_t LastFlashFailureAddress() {
  EnableBackupRegisterAccess();
  return RTC->BKP4R;
}

inline uint32_t LastFlashFailureStatus() {
  EnableBackupRegisterAccess();
  return RTC->BKP5R;
}

inline uint32_t LastFlashFailureFlags() {
  EnableBackupRegisterAccess();
  return RTC->BKP6R;
}

inline uint32_t LastFlashFailureSector() {
  EnableBackupRegisterAccess();
  return RTC->BKP7R;
}

inline void ResetToBootloader() {
  NVIC_SystemReset();
  while (true) {
  }
}

}  // namespace usb_boot_request
}  // namespace goho

#endif  // GOHO_CORE_BOOTLOADER_USB_BOOT_REQUEST_H_
