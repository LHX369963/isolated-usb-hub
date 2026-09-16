TARGET := usb_switch

CUBE_F1_PATH ?= /home/harry/STM32Cube/Repository/STM32Cube_FW_F1_V1.8.7
TOOLCHAIN_PATH ?= /home/harry/st/stm32cubeclt_1.22.0/GNU-tools-for-STM32/bin
PREFIX := $(TOOLCHAIN_PATH)/arm-none-eabi-
PROGRAMMER ?= /home/harry/st/stm32cubeclt_1.22.0/STM32CubeProgrammer/bin/STM32_Programmer_CLI

CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

BUILD_DIR := build
APP_LD ?= STM32F103C6TX_APP.ld
APP_FLASH_ORIGIN ?= 0x08000400
POWER_LOAD_TEST ?= 0
HAL := $(CUBE_F1_PATH)/Drivers/STM32F1xx_HAL_Driver
CMSIS := $(CUBE_F1_PATH)/Drivers/CMSIS
USB := $(CUBE_F1_PATH)/Middlewares/ST/STM32_USB_Device_Library

SOURCES := \
  Core/Src/main.c \
  Core/Src/fw_update.c \
  Core/Src/switch_control.c \
  Core/Src/stm32f1xx_it.c \
  Core/Src/system_stm32f1xx.c \
  USB_DEVICE/App/usb_device.c \
  USB_DEVICE/App/usbd_cdc_if.c \
  USB_DEVICE/App/usbd_desc.c \
  USB_DEVICE/Target/usbd_conf.c \
  $(HAL)/Src/stm32f1xx_hal.c \
  $(HAL)/Src/stm32f1xx_hal_cortex.c \
  $(HAL)/Src/stm32f1xx_hal_gpio.c \
  $(HAL)/Src/stm32f1xx_hal_rcc.c \
  $(HAL)/Src/stm32f1xx_hal_rcc_ex.c \
  $(HAL)/Src/stm32f1xx_hal_flash.c \
  $(HAL)/Src/stm32f1xx_hal_flash_ex.c \
  $(HAL)/Src/stm32f1xx_hal_pcd.c \
  $(HAL)/Src/stm32f1xx_hal_pcd_ex.c \
  $(HAL)/Src/stm32f1xx_ll_usb.c \
  $(USB)/Core/Src/usbd_core.c \
  $(USB)/Core/Src/usbd_ctlreq.c \
  $(USB)/Core/Src/usbd_ioreq.c \
  $(USB)/Class/CDC/Src/usbd_cdc.c

ASM_SOURCES := $(CMSIS)/Device/ST/STM32F1xx/Source/Templates/gcc/startup_stm32f103x6.s

INCLUDES := \
  -ICore/Inc \
  -IUSB_DEVICE/App \
  -IUSB_DEVICE/Target \
  -I$(HAL)/Inc \
  -I$(HAL)/Inc/Legacy \
  -I$(CMSIS)/Device/ST/STM32F1xx/Include \
  -I$(CMSIS)/Include \
  -I$(USB)/Core/Inc \
  -I$(USB)/Class/CDC/Inc

CPU := -mcpu=cortex-m3 -mthumb
DEFS := -DUSE_HAL_DRIVER -DSTM32F103x6 -DHSE_VALUE=8000000U -DAPP_FLASH_ORIGIN=$(APP_FLASH_ORIGIN) -DPOWER_LOAD_TEST=$(POWER_LOAD_TEST)
CFLAGS := $(CPU) $(DEFS) $(INCLUDES) -std=gnu11 -Os -g3 \
  -ffunction-sections -fdata-sections -flto -Wall -Wextra -Wshadow \
  -Wno-unused-parameter
ASFLAGS := $(CPU) $(DEFS) $(INCLUDES) -x assembler-with-cpp
LDFLAGS := $(CPU) -T$(APP_LD) \
  -flto -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--gc-sections,--print-memory-usage \
  --specs=nano.specs --specs=nosys.specs -Wl,--start-group -lc -lm -Wl,--end-group

OBJECTS := $(addprefix $(BUILD_DIR)/,$(notdir $(SOURCES:.c=.o)))
OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.c $(sort $(dir $(SOURCES)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

.PHONY: all clean flash

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).bin

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/%.o: %.s | $(BUILD_DIR)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD_DIR)/$(TARGET).bin: $(BUILD_DIR)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR):
	mkdir -p $@

flash: all
	$(PROGRAMMER) -c port=SWD mode=HotPlug freq=1000 \
	  -w $(BUILD_DIR)/$(TARGET).bin 0x08000400 -v -rst

clean:
	$(RM) -r $(BUILD_DIR)

-include $(OBJECTS:.o=.d)
