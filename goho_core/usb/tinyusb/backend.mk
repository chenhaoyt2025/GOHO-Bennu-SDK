TUSB := $(ROOT_DIR)/third_party/tinyusb/src
PORT := $(ROOT_DIR)/goho_core/usb/tinyusb
GOHO_CC := $(filter-out %/usb_composite_device.cc %/midi_descriptor.cc %/midi_descriptor_adapter.cc %/stm32h7/audio_service.cc,$(GOHO_CC)) $(PORT)/device.cc $(PORT)/audio.cc
MODULE_CC := $(filter-out %/drivers/usb_audio.cc %/drivers/usb_cdc.cc %/drivers/tiny_audio_adapter.cpp %/drivers/legacy_usb_audio_api_adapter.cpp,$(MODULE_CC))
USB_C := $(TUSB)/tusb.c $(TUSB)/common/tusb_fifo.c $(TUSB)/device/usbd.c \
  $(TUSB)/class/audio/audio_device.c $(TUSB)/class/cdc/cdc_device.c \
  $(TUSB)/class/midi/midi_device.c $(TUSB)/portable/synopsys/dwc2/dcd_dwc2.c \
  $(TUSB)/portable/synopsys/dwc2/dwc2_common.c $(PORT)/usb_descriptors.c
