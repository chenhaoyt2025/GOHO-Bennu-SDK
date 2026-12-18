# Shared STM32H743 firmware compiler, linker, and artifact rules.
# Product makefiles provide MODULE_DIR, TARGET, APP_DEFINE, MODULE_CC, and
# any product-specific STMLIB_CC overrides before including this fragment.

SHELL := /bin/sh

include $(ROOT_DIR)/goho_core/build/goho_h743_platform.mk

GOHO_USB_BACKEND ?= st
ifeq ($(GOHO_USB_BACKEND),tinyusb)
ifneq ($(findstring -DGOHO_USB_RUNTIME_HS_ONLY,$(APP_DEFINE)),-DGOHO_USB_RUNTIME_HS_ONLY)
$(error TinyUSB backend currently requires the standard OTG_HS internal Full-Speed PHY route)
endif
GOHO_USB_BACKEND_MK ?= $(ROOT_DIR)/goho_core/usb/tinyusb/backend.mk
APP_DEFINE += -DGOHO_TINYUSB
APP_INCLUDES += -I$(ROOT_DIR)/third_party/tinyusb/src \
  -I$(ROOT_DIR)/goho_core/usb/tinyusb
else ifneq ($(GOHO_USB_BACKEND),st)
ifneq ($(GOHO_USB_BACKEND),none)
$(error Unknown GOHO_USB_BACKEND '$(GOHO_USB_BACKEND)'; select st, tinyusb, or none)
endif
else ifneq ($(GOHO_USB_BACKEND_MK),)
$(error GOHO_USB_BACKEND_MK is only valid with GOHO_USB_BACKEND=tinyusb)
endif

VENDORED_STMLIB_DIR ?= $(ROOT_DIR)/third_party/mutable_instruments/stmlib
STM32_PATH ?= $(ROOT_DIR)/third_party/st
USB_DIR ?= $(ROOT_DIR)/goho_core/usb/stm32h7
TOOLCHAIN_PATH ?= /Library/DaisyToolchain/0.2.0/arm/
TOOLCHAIN_BIN := $(TOOLCHAIN_PATH)bin/

TARGET ?= goho_bennu
BUILD_DIR ?= $(ROOT_DIR)/build/bennu/
OBJ_DIR := $(BUILD_DIR)obj/

CC := $(TOOLCHAIN_BIN)arm-none-eabi-gcc
CXX := $(TOOLCHAIN_BIN)arm-none-eabi-g++
OBJCOPY := $(TOOLCHAIN_BIN)arm-none-eabi-objcopy
SIZE := $(TOOLCHAIN_BIN)arm-none-eabi-size
NM := $(TOOLCHAIN_BIN)arm-none-eabi-nm

ARCHFLAGS := -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-d16 -mthumb-interwork -funroll-loops
APP_DEFINE ?= -DGOHO_BENNU_BUILD
DEFINES := -DGCC_ARMCM7 -DSTM32H7XX -DSTM32H743xx -DARM_MATH_CM7 \
  -D__FPU_PRESENT -DAPPLICATION -DF_CPU=400000000L -DF_CRYSTAL=8000000L \
  -DHSE_VALUE=8000000L -DUSE_STDPERIPH_DRIVER -DSYSCLK_FREQ_400MHz=400000000L \
  $(APP_DEFINE)
INCLUDES := -I$(ROOT_DIR) -I$(MODULE_DIR) -I$(MODULE_DIR)/.. -I$(ROOT_DIR)/goho_lib/include \
  -I$(ROOT_DIR)/goho_dsp/include -I$(VENDORED_STMLIB_DIR)/.. -I$(STM32_PATH) \
  -I$(STM32_PATH)/CM3_h7xx \
  -I$(STM32_PATH)/CM3_h7xx/startup/gcc \
  -I$(STM32_PATH)/STM32H7xx_HAL_Driver/inc $(APP_INCLUDES)
ifeq ($(GOHO_USB_BACKEND),st)
DEFINES += -DHAL_PCD_MODULE_ENABLED -DUSE_USBD_COMPOSITE
INCLUDES += -I$(USB_DIR)/Core/Inc -I$(USB_DIR)/Class/CDC/Inc \
  -I$(USB_DIR)/Class/AUDIO/Inc -I$(USB_DIR)/Class/MIDI/Inc \
  -I$(USB_DIR)/Class/CompositeBuilder/Inc -I$(USB_DIR)/Board \
  -I$(USB_DIR)/STM32H7xx_HAL_Driver/Inc
endif
COMMON_FLAGS := -g -O2 -Wall -Wno-unused-local-typedefs -Wno-strict-aliasing \
  -fasm -finline -finline-functions-called-once -fdata-sections \
  -ffunction-sections -fshort-enums -fno-move-loop-invariants \
  -fno-unwind-tables $(DEFINES) $(INCLUDES) $(ARCHFLAGS)
CXXFLAGS := $(COMMON_FLAGS) -fno-exceptions -fno-rtti -std=gnu++11
CXX17FLAGS := $(COMMON_FLAGS) -fno-exceptions -fno-rtti -std=gnu++17
CFLAGS := $(COMMON_FLAGS) -std=c99

LINKER_SCRIPT := $(VENDORED_STMLIB_DIR)/linker_scripts/stm32h7xx_flash_application_large.ld
LDFLAGS := -Wl,-Map=$(BUILD_DIR)$(TARGET).map -Wl,--gc-sections \
  -T$(LINKER_SCRIPT) $(ARCHFLAGS) $(INCLUDES) -L$(STM32_PATH) --specs=nosys.specs
LDFLAGS += $(EXTRA_LDFLAGS)

MODULE_CC ?= $(shell find $(MODULE_DIR) -type f -name '*.cc' ! -path '*/test/*' | sort)
MODULE_CXX17_CC ?=
STMLIB_CC ?= $(VENDORED_STMLIB_DIR)/dsp/atan.cc $(VENDORED_STMLIB_DIR)/dsp/units.cc \
  $(VENDORED_STMLIB_DIR)/system/bootloader_utils.cc \
  $(VENDORED_STMLIB_DIR)/system/system_clock.cc
HAL_C := $(wildcard $(STM32_PATH)/STM32H7xx_HAL_Driver/src/*.c)
CMSIS_C := $(STM32_PATH)/CM3_h7xx/system_stm32h7xx.c
STARTUP_S := $(STM32_PATH)/CM3_h7xx/startup/gcc/startup_stm32h743xx.s
USB_C := $(USB_DIR)/Core/Src/usbd_core.c \
  $(USB_DIR)/Core/Src/usbd_ctlreq.c \
  $(USB_DIR)/Core/Src/usbd_ioreq.c \
  $(USB_DIR)/Class/CDC/Src/usbd_cdc.c \
  $(USB_DIR)/Class/AUDIO/Src/usbd_audio.c \
  $(USB_DIR)/Class/MIDI/Src/usbd_midi.c \
  $(USB_DIR)/Class/CompositeBuilder/Src/usbd_composite_builder.c \
  $(USB_DIR)/Board/usbd_audio_if.c \
  $(USB_DIR)/Board/usbd_cdc_if.c \
  $(USB_DIR)/Board/usbd_midi_if.c \
  $(USB_DIR)/Board/usbd_conf.c \
  $(USB_DIR)/Board/usbd_desc.c \
  $(USB_DIR)/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pcd.c \
  $(USB_DIR)/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pcd_ex.c \
  $(USB_DIR)/STM32H7xx_HAL_Driver/Src/stm32h7xx_ll_usb.c

ifeq ($(GOHO_USB_BACKEND),none)
override GOHO_CC := $(GOHO_PLATFORM_CC) $(GOHO_BOARD_CC)
override GOHO_USB_CC :=
override USB_C :=
endif

ifneq ($(GOHO_USB_BACKEND_MK),)
include $(GOHO_USB_BACKEND_MK)
else ifeq ($(GOHO_USB_BACKEND),st)
ifneq ($(GOHO_BENNU_USB_AUDIO_DIAG),1)
ifneq ($(GOHO_USB_LEGACY_AUDIO_API),1)
GOHO_CC += $(ROOT_DIR)/goho_core/usb/stm32h7/audio_service.cc
endif
endif
endif

module_obj = $(OBJ_DIR)module/$(subst /,_,$(patsubst $(ROOT_DIR)/%,%,$(1))).o
MODULE_OBJS := $(foreach source,$(MODULE_CC),$(call module_obj,$(source)))
module17_obj = $(OBJ_DIR)module17/$(subst /,_,$(patsubst $(ROOT_DIR)/%,%,$(1))).o
MODULE17_OBJS := $(foreach source,$(MODULE_CXX17_CC),$(call module17_obj,$(source)))
GOHO_OBJS := $(addprefix $(OBJ_DIR)goho/,$(notdir $(GOHO_CC:.cc=.o)))
GOHO17_OBJS := $(addprefix $(OBJ_DIR)goho17/,$(notdir $(GOHO_PLATFORM_CXX17_CC:.cc=.o)))
STMLIB_OBJS := $(addprefix $(OBJ_DIR)stmlib/,$(notdir $(STMLIB_CC:.cc=.o)))
HAL_OBJS := $(addprefix $(OBJ_DIR)hal/,$(notdir $(HAL_C:.c=.o)))
CMSIS_OBJS := $(OBJ_DIR)cmsis/system_stm32h7xx.o
STARTUP_OBJS := $(OBJ_DIR)startup/startup_stm32h743xx.o
USB_OBJS := $(addprefix $(OBJ_DIR)usb/,$(notdir $(USB_C:.c=.o)))
OBJS := $(MODULE_OBJS) $(MODULE17_OBJS) $(GOHO_OBJS) $(GOHO17_OBJS) $(STMLIB_OBJS) $(CMSIS_OBJS) $(HAL_OBJS) $(STARTUP_OBJS) $(USB_OBJS)
DEPS := $(OBJS:.o=.d)

ELF := $(BUILD_DIR)$(TARGET).elf
BIN := $(BUILD_DIR)$(TARGET).bin
HEX := $(BUILD_DIR)$(TARGET).hex
SIZE_FILE := $(BUILD_DIR)$(TARGET).size
SYMBOLS := $(BUILD_DIR)$(TARGET).symbols

.PHONY: all clean bin hex size symbols

all: $(ELF) $(BIN) $(HEX) $(SIZE_FILE) $(SYMBOLS)
bin: $(BIN)
hex: $(HEX)
size: $(SIZE_FILE)
symbols: $(SYMBOLS)

$(BUILD_DIR):
	mkdir -p $@

# Each source family gets a separate object directory so same-named files can
# never silently replace each other during an incremental build.
define make_module_rule
$(call module_obj,$(1)): $(1)
	mkdir -p $$(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(MODULE_CC),$(eval $(call make_module_rule,$(src))))

define make_module17_rule
$(call module17_obj,$(1)): $(1)
	mkdir -p $$(@D)
	$(CXX) $(CXX17FLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(MODULE_CXX17_CC),$(eval $(call make_module17_rule,$(src))))

define make_goho_rule
$(OBJ_DIR)goho/$(notdir $(basename $(1))).o: $(1)
	mkdir -p $$(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(GOHO_CC),$(eval $(call make_goho_rule,$(src))))

define make_goho17_rule
$(OBJ_DIR)goho17/$(notdir $(basename $(1))).o: $(1)
	mkdir -p $$(@D)
	$(CXX) $(CXX17FLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(GOHO_PLATFORM_CXX17_CC),$(eval $(call make_goho17_rule,$(src))))

define make_stmlib_rule
$(OBJ_DIR)stmlib/$(notdir $(basename $(1))).o: $(1)
	mkdir -p $$(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(STMLIB_CC),$(eval $(call make_stmlib_rule,$(src))))

define make_hal_rule
$(OBJ_DIR)hal/$(notdir $(basename $(1))).o: $(1)
	mkdir -p $$(@D)
	$(CC) $(CFLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(HAL_C),$(eval $(call make_hal_rule,$(src))))

$(CMSIS_OBJS): $(CMSIS_C)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -MMD -MP -MF $(@:.o=.d) -MT $@ -c $< -o $@

$(STARTUP_OBJS): $(STARTUP_S)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -MMD -MP -MF $(@:.o=.d) -MT $@ -c $< -o $@

define make_usb_rule
$(OBJ_DIR)usb/$(notdir $(basename $(1))).o: $(1)
	mkdir -p $$(@D)
	$(CC) $(CFLAGS) -MMD -MP -MF $$(@:.o=.d) -MT $$@ -c $$< -o $$@
endef
$(foreach src,$(USB_C),$(eval $(call make_usb_rule,$(src))))

$(ELF): $(OBJS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex $< $@

$(SIZE_FILE): $(ELF)
	$(SIZE) $< > $@

$(SYMBOLS): $(ELF)
	$(NM) -n -C $< > $@

clean:
	find $(BUILD_DIR) -type f -delete 2>/dev/null || true

-include $(DEPS)
