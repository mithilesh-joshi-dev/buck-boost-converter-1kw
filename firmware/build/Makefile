# Makefile — build & flash the converter firmware for STM32F103C8T6
#
# Bare-metal arm-none-eabi-gcc build. Requires:
#   1. arm-none-eabi-gcc toolchain on PATH
#   2. CMSIS headers (ARM CMSIS-Core + ST device header) — see build/README.md
#      Set CMSIS_CORE and CMSIS_DEVICE to the Include dirs, or export them.
#
#   make            build firmware.elf / .bin / .hex
#   make flash      flash via st-flash  (needs stlink tools)
#   make flash-ocd  flash via OpenOCD
#   make size       show memory usage
#   make check      verify toolchain + CMSIS paths are set up
#   make clean

TARGET   = firmware
MCU      = STM32F103xB

# ---- Toolchain ----
PREFIX   = arm-none-eabi-
CC       = $(PREFIX)gcc
OBJCOPY  = $(PREFIX)objcopy
SIZE     = $(PREFIX)size

# ---- CMSIS paths (override on the command line or export as env vars) ----
# Example:
#   make CMSIS_CORE=~/cmsis/CMSIS_6/CMSIS/Core/Include \
#        CMSIS_DEVICE=~/cmsis/cmsis-device-f1/Include
CMSIS_CORE   ?= $(HOME)/cmsis/CMSIS_6/CMSIS/Core/Include
CMSIS_DEVICE ?= $(HOME)/cmsis/cmsis-device-f1/Include

# ---- Sources ----
SRC_DIR  = ..
BUILD    = obj
SOURCES  = $(SRC_DIR)/src/main.c \
           $(SRC_DIR)/src/control.c \
           startup_stm32f103xb.c \
           system_stm32f1xx.c
LDSCRIPT = STM32F103C8Tx_FLASH.ld

INCLUDES = -I$(SRC_DIR)/inc -I$(CMSIS_CORE) -I$(CMSIS_DEVICE)

# ---- Flags ----
ARCH     = -mcpu=cortex-m3 -mthumb
CFLAGS   = $(ARCH) -D$(MCU) -Os -g3 -Wall -Wextra -ffunction-sections \
           -fdata-sections -fno-common $(INCLUDES)
LDFLAGS  = $(ARCH) -T$(LDSCRIPT) -Wl,--gc-sections -Wl,-Map=$(TARGET).map \
           --specs=nano.specs --specs=nosys.specs -lc -lm

OBJECTS  = $(addprefix $(BUILD)/,$(notdir $(SOURCES:.c=.o)))
vpath %.c $(SRC_DIR)/src .

.PHONY: all clean flash flash-ocd size check

all: check $(TARGET).bin $(TARGET).hex size

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD):
	mkdir -p $(BUILD)

size: $(TARGET).elf
	$(SIZE) $<

flash: $(TARGET).bin
	st-flash write $(TARGET).bin 0x08000000

flash-ocd: $(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
	  -c "program $(TARGET).elf verify reset exit"

check:
	@command -v $(CC) >/dev/null 2>&1 || \
	  { echo "ERROR: $(CC) not found. Install the arm-none-eabi toolchain."; exit 1; }
	@test -f "$(CMSIS_CORE)/core_cm3.h" || \
	  { echo "ERROR: CMSIS-Core not found at CMSIS_CORE=$(CMSIS_CORE)"; \
	    echo "       See build/README.md to fetch it, or pass CMSIS_CORE=..."; exit 1; }
	@test -f "$(CMSIS_DEVICE)/stm32f1xx.h" || \
	  { echo "ERROR: ST device header not found at CMSIS_DEVICE=$(CMSIS_DEVICE)"; \
	    echo "       See build/README.md to fetch it, or pass CMSIS_DEVICE=..."; exit 1; }
	@echo "Toolchain + CMSIS OK."

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).bin $(TARGET).hex $(TARGET).map
