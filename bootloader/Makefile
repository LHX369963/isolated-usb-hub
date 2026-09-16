ROOT := /home/harry/Desktop/dev-board/程控隔离hub
CUBE := /home/harry/STM32Cube/Repository/STM32Cube_FW_F1_V1.8.7
TC := /home/harry/st/stm32cubeclt_1.22.0/GNU-tools-for-STM32/bin
P := $(TC)/arm-none-eabi-
CC := $(P)gcc
OBJCOPY := $(P)objcopy
SIZE := $(P)size
BUILD := build
CPU := -mcpu=cortex-m3 -mthumb
INC := -I$(CUBE)/Drivers/CMSIS/Device/ST/STM32F1xx/Include -I$(CUBE)/Drivers/CMSIS/Include
DEF := -DSTM32F103x6 -DHSE_VALUE=8000000U
CFLAGS := $(CPU) $(DEF) $(INC) -std=gnu11 -Os -ffunction-sections -fdata-sections -flto -Wall
LDFLAGS := $(CPU) -TSTM32F103C6TX_BOOT.ld -flto -nostartfiles -nodefaultlibs -nostdlib \
  -Wl,--gc-sections,-Map=$(BUILD)/bootloader.map -lgcc

all: $(BUILD)/bootloader.bin

$(BUILD):
	mkdir -p $@

$(BUILD)/main.o: Core/Src/main.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/startup.o: startup_stm32f103x6.s | $(BUILD)
	$(CC) $(CPU) $(DEF) $(INC) -x assembler-with-cpp -c $< -o $@

$(BUILD)/bootloader.elf: $(BUILD)/main.o $(BUILD)/startup.o
	$(CC) $(BUILD)/main.o $(BUILD)/startup.o $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/bootloader.bin: $(BUILD)/bootloader.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
