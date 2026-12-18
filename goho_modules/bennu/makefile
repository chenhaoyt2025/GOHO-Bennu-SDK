# GOHO Bennu STM32H743 target build.
# The shared compiler/linker rules live in goho_core/build.

SHELL := /bin/sh
MODULE_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ROOT_DIR := $(abspath $(MODULE_DIR)/../..)
GOHO_USB_BACKEND ?= st
# The panel calibration candidate is isolated from product and prior test builds.
ifeq ($(GOHO_BENNU_PANEL_CAL_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_PANEL_CAL_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_LED_HW_BETA)$(GOHO_BENNU_LED_FAST_BETA)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)$(GOHO_BENNU_STORAGE_DIAG_BETA)$(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA)),)
$(error GOHO_BENNU_PANEL_CAL_BETA excludes variants and diagnostics)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error GOHO_BENNU_PANEL_CAL_BETA requires an explicit BUILD_DIR)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-panel-cal-001/bennu)
$(error GOHO_BENNU_PANEL_CAL_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-panel-cal-001/bennu/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
endif

# The read-only storage diagnostic candidate has a private identity and tree.
ifeq ($(GOHO_BENNU_STORAGE_DIAG_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_STORAGE_DIAG_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_LED_HW_BETA)$(GOHO_BENNU_LED_FAST_BETA)$(GOHO_BENNU_PANEL_CAL_BETA)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)$(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA)),)
$(error GOHO_BENNU_STORAGE_DIAG_BETA excludes variants and other diagnostics)
endif
ifneq ($(origin GOHO_BENNU_STORAGE_READ_DIAG),undefined)
$(error GOHO_BENNU_STORAGE_READ_DIAG is internal; select it through the B04 gate)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error GOHO_BENNU_STORAGE_DIAG_BETA requires an explicit BUILD_DIR)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-storage-diag-001/bennu)
$(error GOHO_BENNU_STORAGE_DIAG_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-storage-diag-001/bennu/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
else ifneq ($(origin GOHO_BENNU_STORAGE_READ_DIAG),undefined)
$(error GOHO_BENNU_STORAGE_READ_DIAG may only be selected by the B04 gate)
endif

# Keep the B02 test image separate from all previous versions and diagnostics.
ifeq ($(GOHO_BENNU_LED_FAST_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_LED_FAST_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_LED_HW_BETA)$(GOHO_BENNU_VARIANT)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)$(GOHO_BENNU_STORAGE_DIAG_BETA)$(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA)),)
$(error GOHO_BENNU_LED_FAST_BETA excludes B01, variants and diagnostics)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error Set the exact GOHO_BENNU_LED_FAST_BETA build directory)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-led-fast-001/tinyusb)
$(error GOHO_BENNU_LED_FAST_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-led-fast-001/tinyusb/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
endif

# B06 reselects the original Beads scan policy explicitly from Settings::Init.
ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_INIT_BETA),undefined)
ifneq ($(GOHO_BENNU_ORIGINAL_CAL_INIT_BETA),1)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT_BETA accepts only value 1)
endif
endif
ifeq ($(GOHO_BENNU_ORIGINAL_CAL_INIT_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_LED_HW_BETA)$(GOHO_BENNU_LED_FAST_BETA)$(GOHO_BENNU_PANEL_CAL_BETA)$(GOHO_BENNU_STORAGE_DIAG_BETA)$(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)),)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT_BETA excludes variants and other beta/diagnostic builds)
endif
ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_COMPAT),undefined)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT is internal; select it through the B06 gate)
endif
ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_INIT),undefined)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT is internal; select it through the B06 gate)
endif
ifneq ($(origin GOHO_BENNU_STORAGE_READ_DIAG),undefined)
$(error GOHO_BENNU_STORAGE_READ_DIAG is incompatible with the B06 build)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT_BETA requires an explicit BUILD_DIR)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-original-cal-init-001/bennu)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-original-cal-init-001/bennu/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
else ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_INIT),undefined)
$(error GOHO_BENNU_ORIGINAL_CAL_INIT may only be selected by the B06 gate)
endif

# Original Beads CALI compatibility is opt-in for this private Bennu B05 image.
ifeq ($(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_LED_HW_BETA)$(GOHO_BENNU_LED_FAST_BETA)$(GOHO_BENNU_PANEL_CAL_BETA)$(GOHO_BENNU_STORAGE_DIAG_BETA)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)),)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA excludes variants and other beta/diagnostic builds)
endif
ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_COMPAT),undefined)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT is internal; select it through the B05 gate)
endif
ifneq ($(origin GOHO_BENNU_STORAGE_READ_DIAG),undefined)
$(error GOHO_BENNU_STORAGE_READ_DIAG is incompatible with the B05 compatibility build)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA requires an explicit BUILD_DIR)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-original-cal-compat-001/bennu)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-original-cal-compat-001/bennu/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
else ifneq ($(origin GOHO_BENNU_ORIGINAL_CAL_COMPAT),undefined)
$(error GOHO_BENNU_ORIGINAL_CAL_COMPAT may only be selected by the B05 gate)
endif
# A private board check must not reuse the default build's objects or ID.
ifeq ($(GOHO_BENNU_LED_HW_BETA),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_LED_HW_BETA requires standard Bennu TinyUSB)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_TINYUSB_TRACE)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)$(GOHO_BENNU_STORAGE_DIAG_BETA)$(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA)),)
$(error GOHO_BENNU_LED_HW_BETA excludes variant and diagnostic switches)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error Set the exact GOHO_BENNU_LED_HW_BETA build directory)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-bennu-led-hw-001-prep/tinyusb)
$(error GOHO_BENNU_LED_HW_BETA requires BUILD_DIR=$(ROOT_DIR)/build/goho-bennu-led-hw-001-prep/tinyusb/)
endif
override BUILD_DIR := $(abspath $(BUILD_DIR))/
endif
ifeq ($(GOHO_USB_BACKEND),tinyusb)
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)),)
$(error TinyUSB requires standard Bennu without ST diagnostic switches)
endif
override FIRMWARE_VERSION_MAJOR := 0
override FIRMWARE_VERSION_MINOR := 4
override FIRMWARE_VERSION_PATCH := 0
ifeq ($(GOHO_BENNU_LED_HW_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B01
override TARGET := goho_bennu_0.4.0-B01
else ifeq ($(GOHO_BENNU_LED_FAST_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B02
override TARGET := goho_bennu_0.4.0-B02
else ifeq ($(GOHO_BENNU_PANEL_CAL_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B03
override TARGET := goho_bennu_0.4.0-B03
else ifeq ($(GOHO_BENNU_STORAGE_DIAG_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B04
override TARGET := goho_bennu_0.4.0-B04
else ifeq ($(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B05
override TARGET := goho_bennu_0.4.0-B05
else ifeq ($(GOHO_BENNU_ORIGINAL_CAL_INIT_BETA),1)
override GOHO_FIRMWARE_BETA_SUFFIX := -B06
override TARGET := goho_bennu_0.4.0-B06
else
override GOHO_FIRMWARE_BETA_SUFFIX := B
TARGET ?= goho_bennu_0.4.0B
endif
BUILD_DIR ?= $(ROOT_DIR)/build/goho-usb-tinyusb-006/bennu/
GOHO_USB_BACKEND_MK := $(ROOT_DIR)/goho_core/usb/tinyusb/backend.mk
else ifneq ($(GOHO_USB_BACKEND),st)
$(error Unknown GOHO_USB_BACKEND)
endif
ifeq ($(GOHO_BENNU_VARIANT),EX)
TARGET ?= goho_bennu_ex
APP_DEFINE ?= -DGOHO_BENNU_BUILD -DGOHO_BENNU_EX_BUILD -DGOHO_USB_RUNTIME_FS_ONLY
else
TARGET ?= goho_bennu
APP_DEFINE ?= -DGOHO_BENNU_BUILD -DGOHO_USB_RUNTIME_HS_ONLY
endif
ifeq ($(GOHO_BENNU_VARIANT),EX)
FIRMWARE_VERSION_MAJOR ?= 0
FIRMWARE_VERSION_MINOR ?= 3
FIRMWARE_VERSION_PATCH ?= 4
else
FIRMWARE_VERSION_MAJOR ?= 0
FIRMWARE_VERSION_MINOR ?= 3
FIRMWARE_VERSION_PATCH ?= 4
endif
ifeq ($(GOHO_USB_BACKEND),tinyusb)
ifeq ($(GOHO_BENNU_LED_FAST_BETA),1)
APP_DEFINE += -DGOHO_BENNU_LED_FAST_NOTICE=1
endif
APP_DEFINE += -DGOHO_FIRMWARE_BETA_SUFFIX=\"$(GOHO_FIRMWARE_BETA_SUFFIX)\"
ifeq ($(GOHO_BENNU_STORAGE_DIAG_BETA),1)
APP_DEFINE += -DGOHO_BENNU_STORAGE_READ_DIAG=1
endif
ifeq ($(GOHO_BENNU_ORIGINAL_CAL_COMPAT_BETA),1)
APP_DEFINE += -DGOHO_BENNU_ORIGINAL_CAL_COMPAT=1
endif
ifeq ($(GOHO_BENNU_ORIGINAL_CAL_INIT_BETA),1)
APP_DEFINE += -DGOHO_BENNU_ORIGINAL_CAL_COMPAT=1 -DGOHO_BENNU_ORIGINAL_CAL_INIT=1
endif
endif
ifeq ($(GOHO_SDK_ENGINE_CONTROL),1)
APP_DEFINE += -DGOHO_SDK_ENGINE_CONTROL=1
endif
ifeq ($(GOHO_SDK_ABSOLUTE_MIDI),1)
GOHO_SDK_MIDI_CHANNEL ?= 1
APP_DEFINE += -DGOHO_SDK_ABSOLUTE_MIDI=1 -DGOHO_SDK_MIDI_CHANNEL=$(GOHO_SDK_MIDI_CHANNEL)
endif
ifneq ($(GOHO_SDK_DJ_FILTER_POT),)
APP_DEFINE += -DGOHO_SDK_DJ_FILTER_POT=$(GOHO_SDK_DJ_FILTER_POT)
endif
FIRMWARE_VERSION := $(FIRMWARE_VERSION_MAJOR).$(FIRMWARE_VERSION_MINOR).$(FIRMWARE_VERSION_PATCH)
APP_DEFINE += -DGOHO_FIRMWARE_VERSION_MAJOR=$(FIRMWARE_VERSION_MAJOR) \
  -DGOHO_FIRMWARE_VERSION_MINOR=$(FIRMWARE_VERSION_MINOR) \
  -DGOHO_FIRMWARE_VERSION_PATCH=$(FIRMWARE_VERSION_PATCH)
MODULE_CC ?= $(shell find $(MODULE_DIR) -type f -name '*.cc' ! -path '*/test/*' | sort) \
  $(ROOT_DIR)/goho_core/board/goho_h743/user_buttons.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/jack_probe.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/jack_probe_tracker.cc

MODULE_CC := $(filter-out %/drivers/usb_audio.cc %/drivers/usb_cdc.cc,$(MODULE_CC))
ifeq ($(GOHO_BENNU_USB_AUDIO_DIAG),1)
MODULE_CC += $(MODULE_DIR)/drivers/usb_audio.cc \
  $(MODULE_DIR)/drivers/legacy_usb_audio_api_adapter.cpp
endif
VENDORED_STMLIB_DIR ?= $(ROOT_DIR)/third_party/mutable_instruments/stmlib
STM32_PATH ?= $(ROOT_DIR)/third_party/st
USB_DIR ?= $(ROOT_DIR)/goho_core/usb/stm32h7
TOOLCHAIN_PATH ?= /Library/DaisyToolchain/0.2.0/arm/
ifeq ($(GOHO_BENNU_VARIANT),EX)
BUILD_DIR ?= $(ROOT_DIR)/build/bennu_ex/
else
BUILD_DIR ?= $(ROOT_DIR)/build/bennu/
endif

# Use a separate object tree so diagnostic flags never reuse product objects.
ifeq ($(GOHO_BENNU_USB_AUDIO_DIAG),1)
ifneq ($(GOHO_BENNU_VARIANT),)
$(error GOHO_BENNU_USB_AUDIO_DIAG requires the standard USB2 target)
endif
ifeq ($(origin BUILD_DIR),file)
$(error Set BUILD_DIR explicitly to a dedicated diagnostic output directory)
endif
APP_DEFINE += -DGOHO_BENNU_USB_AUDIO_DIAG
DIAG_USB_WRAPS := Transmit PrepareReceive DataOutStage DataInStage \
  IsoOUTIncomplete IsoINIncomplete SetupStage Reset Suspend Resume
EXTRA_LDFLAGS += $(foreach fn,$(DIAG_USB_WRAPS),-Wl,--wrap=USBD_LL_$(fn))
endif

ifeq ($(GOHO_BENNU_CAPTURE_SYNC),1)
ifneq ($(GOHO_BENNU_USB_AUDIO_DIAG),1)
$(error GOHO_BENNU_CAPTURE_SYNC requires the standard USB2 diagnostic build)
endif
APP_DEFINE += -DGOHO_BENNU_CAPTURE_SYNC
endif

ifeq ($(GOHO_BENNU_SAMPLE_TRACE),1)
ifneq ($(GOHO_BENNU_USB_AUDIO_DIAG),1)
$(error GOHO_BENNU_SAMPLE_TRACE requires GOHO_BENNU_USB_AUDIO_DIAG=1)
endif
ifneq ($(GOHO_BENNU_CAPTURE_SYNC),1)
$(error GOHO_BENNU_SAMPLE_TRACE requires GOHO_BENNU_CAPTURE_SYNC=1)
endif
APP_DEFINE += -DGOHO_BENNU_SAMPLE_TRACE
endif

# This diagnostic target is opt-in, standard Bennu/TinyUSB only, and always
# uses a dedicated object tree and a distinct artifact identity.
ifeq ($(GOHO_BENNU_TINYUSB_TRACE),1)
ifneq ($(GOHO_USB_BACKEND),tinyusb)
$(error GOHO_BENNU_TINYUSB_TRACE requires GOHO_USB_BACKEND=tinyusb)
endif
ifneq ($(strip $(GOHO_BENNU_VARIANT)$(GOHO_BENNU_SAMPLE_TRACE)$(GOHO_BENNU_USB_AUDIO_DIAG)$(GOHO_BENNU_CAPTURE_SYNC)),)
$(error GOHO_BENNU_TINYUSB_TRACE requires standard Bennu and excludes ST diagnostic switches)
endif
ifneq ($(origin BUILD_DIR),command line)
$(error GOHO_BENNU_TINYUSB_TRACE requires an explicit command-line BUILD_DIR)
endif
ifneq ($(abspath $(BUILD_DIR)),$(ROOT_DIR)/build/goho-usb-trace-001/bennu)
$(error GOHO_BENNU_TINYUSB_TRACE requires BUILD_DIR=$(ROOT_DIR)/build/goho-usb-trace-001/bennu/)
endif
override TARGET := goho_bennu_0.4.0B_TRACE001
APP_DEFINE += -DGOHO_BENNU_TINYUSB_TRACE=1
EXTRA_LDFLAGS += -Wl,--wrap=dcd_edpt_xfer_fifo \
  -Wl,--wrap=dcd_event_handler
endif

include $(ROOT_DIR)/goho_core/build/goho_h743_target.mk
