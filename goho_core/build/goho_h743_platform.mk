# Reusable GOHO-owned source set for H743 product targets.
# Include this file after defining ROOT_DIR in the product makefile.

GOHO_PLATFORM_CC := \
  $(ROOT_DIR)/goho_lib/src/driver/ws2812_encoder.cc \
  $(ROOT_DIR)/goho_lib/src/dsp/random.cc \
  $(ROOT_DIR)/goho_lib/src/platform/cv_calibration.cc \
  $(ROOT_DIR)/goho_lib/src/platform/user_data.cc
GOHO_PLATFORM_CXX17_CC := \
  $(ROOT_DIR)/goho_lib/src/platform.cc \
  $(ROOT_DIR)/goho_lib/src/composed_provider.cc \
  $(ROOT_DIR)/goho_lib/src/platform/user_data_journal.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/legacy_bennu_storage.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/user_data_flash.cc

GOHO_BOARD_CC := \
  $(ROOT_DIR)/goho_core/board/goho_h743/system.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/audio_runtime.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/cv_adc.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/pots_adc.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/ws2812_transmitter.cc \
  $(ROOT_DIR)/goho_core/board/goho_h743/ws2812_panel_display.cc

GOHO_USB_CC := \
  $(ROOT_DIR)/goho_core/usb/usb_cdc.cc \
  $(ROOT_DIR)/goho_core/usb/cdc_service.cc \
  $(ROOT_DIR)/goho_core/usb/midi_descriptor.cc \
  $(ROOT_DIR)/goho_core/usb/midi_descriptor_adapter.cc \
  $(ROOT_DIR)/goho_core/usb/usb_midi.cc \
  $(ROOT_DIR)/goho_core/usb/user_data_console.cc \
  $(ROOT_DIR)/goho_core/usb/usb_composite_device.cc

GOHO_CC := $(GOHO_PLATFORM_CC) $(GOHO_BOARD_CC) $(GOHO_USB_CC)
