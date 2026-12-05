###############################################################################
# STM32F407VG RTOS Watch Makefile
#
# MCU        : STM32F407VG
# CPU        : Arm Cortex-M4F
# Framework  : STM32 HAL
# Middleware : STM32 USB Host CDC
# Toolchain  : ARM GNU Toolchain
# Build tool : GNU Make / mingw32-make
###############################################################################

# -----------------------------------------------------------------------------
# Project settings
# -----------------------------------------------------------------------------

TARGET := stm32f407_rtos_watch

BUILD_DIR := build

DEBUG := 1
OPT   := -Og


# -----------------------------------------------------------------------------
# ARM GNU Toolchain
#
# When the toolchain is in PATH:
#   mingw32-make
#
# Otherwise:
#   mingw32-make GCC_PATH="C:/path/to/arm-gnu-toolchain/bin"
# -----------------------------------------------------------------------------

PREFIX := arm-none-eabi-

ifdef GCC_PATH
TOOLCHAIN := $(GCC_PATH)/
else
TOOLCHAIN :=
endif

CC      := $(TOOLCHAIN)$(PREFIX)gcc
AS      := $(TOOLCHAIN)$(PREFIX)gcc
OBJCOPY := $(TOOLCHAIN)$(PREFIX)objcopy
OBJDUMP := $(TOOLCHAIN)$(PREFIX)objdump
SIZE    := $(TOOLCHAIN)$(PREFIX)size
GDB     := $(TOOLCHAIN)$(PREFIX)gdb


# -----------------------------------------------------------------------------
# MCU settings
# -----------------------------------------------------------------------------

CPU       := -mcpu=cortex-m4
THUMB     := -mthumb
FPU       := -mfpu=fpv4-sp-d16
FLOAT_ABI := -mfloat-abi=hard

MCU := $(CPU) $(THUMB) $(FPU) $(FLOAT_ABI)


# -----------------------------------------------------------------------------
# Preprocessor definitions
# -----------------------------------------------------------------------------

C_DEFS := \
-DUSE_HAL_DRIVER \
-DSTM32F407xx


# -----------------------------------------------------------------------------
# Include directories
#
# Any header added to Core/Inc is automatically available because Core/Inc is
# already present here. Header files are not compiled separately.
# -----------------------------------------------------------------------------

C_INCLUDES := \
-ICore/Inc \
-IUSB_HOST/App \
-IUSB_HOST/Target \
-IDrivers/STM32F4xx_HAL_Driver/Inc \
-IDrivers/STM32F4xx_HAL_Driver/Inc/Legacy \
-IDrivers/CMSIS/Core/Include \
-IDrivers/CMSIS/Device/ST/STM32F4xx/Include \
-IMiddlewares/ST/STM32_USB_Host_Library/Core/Inc \
-IMiddlewares/ST/STM32_USB_Host_Library/Class/CDC/Inc


# -----------------------------------------------------------------------------
# Core sources
#
# Every .c file placed directly in Core/Src is compiled automatically.
#
# Examples:
#   Core/Src/uart.c
#   Core/Src/ring_buffer.c
#   Core/Src/cli.c
#   Core/Src/logger.c
# -----------------------------------------------------------------------------

CORE_SOURCES := $(wildcard Core/Src/*.c)


# -----------------------------------------------------------------------------
# USB Host CDC sources
# -----------------------------------------------------------------------------

USB_HOST_SOURCES := \
USB_HOST/App/usb_host.c \
USB_HOST/Target/usbh_conf.c \
USB_HOST/Target/usbh_platform.c \
Middlewares/ST/STM32_USB_Host_Library/Core/Src/usbh_core.c \
Middlewares/ST/STM32_USB_Host_Library/Core/Src/usbh_ctlreq.c \
Middlewares/ST/STM32_USB_Host_Library/Core/Src/usbh_ioreq.c \
Middlewares/ST/STM32_USB_Host_Library/Core/Src/usbh_pipes.c \
Middlewares/ST/STM32_USB_Host_Library/Class/CDC/Src/usbh_cdc.c


# -----------------------------------------------------------------------------
# STM32 HAL sources
#
# HAL source files remain explicit. This avoids compiling the complete HAL
# package unnecessarily.
#
# UART support is included for the upcoming USART2 implementation.
# USB HCD and LL USB are retained for USB Host.
# -----------------------------------------------------------------------------

HAL_SOURCES := \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_exti.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ramfunc.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_hcd.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2s.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2s_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_spi.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c \
Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_usb.c


# -----------------------------------------------------------------------------
# Complete C source list
# -----------------------------------------------------------------------------

C_SOURCES := \
$(CORE_SOURCES) \
$(USB_HOST_SOURCES) \
$(HAL_SOURCES)


# -----------------------------------------------------------------------------
# Startup assembly and linker script
# -----------------------------------------------------------------------------

ASM_SOURCES := startup_stm32f407xx.s

LDSCRIPT := STM32F407xx_FLASH.ld


# -----------------------------------------------------------------------------
# Compiler flags
# -----------------------------------------------------------------------------

CFLAGS := \
$(MCU) \
$(C_DEFS) \
$(C_INCLUDES) \
$(OPT) \
-std=gnu11 \
-Wall \
-Wextra \
-ffunction-sections \
-fdata-sections \
-fno-common \
-MMD \
-MP

ifeq ($(DEBUG),1)
CFLAGS += -g3 -gdwarf-2
endif


# -----------------------------------------------------------------------------
# Assembler flags
# -----------------------------------------------------------------------------

ASFLAGS := \
$(MCU) \
$(C_DEFS) \
$(C_INCLUDES) \
$(OPT) \
-Wall \
-ffunction-sections \
-fdata-sections \
-x assembler-with-cpp

ifeq ($(DEBUG),1)
ASFLAGS += -g3 -gdwarf-2
endif


# -----------------------------------------------------------------------------
# Linker flags
# -----------------------------------------------------------------------------

LDFLAGS := \
$(MCU) \
-T$(LDSCRIPT) \
--specs=nano.specs \
--specs=nosys.specs \
-Wl,--gc-sections \
-Wl,--cref \
-Wl,-Map=$(BUILD_DIR)/$(TARGET).map \
-Wl,--print-memory-usage

LIBS := \
-Wl,--start-group \
-lc \
-lm \
-lnosys \
-Wl,--end-group


# -----------------------------------------------------------------------------
# Output files
# -----------------------------------------------------------------------------

ELF  := $(BUILD_DIR)/$(TARGET).elf
HEX  := $(BUILD_DIR)/$(TARGET).hex
BIN  := $(BUILD_DIR)/$(TARGET).bin
DUMP := $(BUILD_DIR)/$(TARGET).dump


# -----------------------------------------------------------------------------
# Object files
#
# Source paths are preserved inside build/.
#
# Examples:
#   Core/Src/main.c -> build/Core/Src/main.o
#   USB_HOST/App/usb_host.c -> build/USB_HOST/App/usb_host.o
#
# This avoids collisions when files in different directories have the same name.
# -----------------------------------------------------------------------------

C_OBJECTS := $(addprefix $(BUILD_DIR)/,$(C_SOURCES:.c=.o))
ASM_OBJECTS := $(addprefix $(BUILD_DIR)/,$(ASM_SOURCES:.s=.o))

OBJECTS := $(C_OBJECTS) $(ASM_OBJECTS)

DEPS := $(C_OBJECTS:.o=.d)


# -----------------------------------------------------------------------------
# Platform-specific commands
# -----------------------------------------------------------------------------

ifeq ($(OS),Windows_NT)
MKDIR_P = if not exist "$(subst /,\,$(@D))" mkdir "$(subst /,\,$(@D))"
REMOVE_BUILD = if exist "$(BUILD_DIR)" rmdir /S /Q "$(BUILD_DIR)"
else
MKDIR_P = mkdir -p "$(@D)"
REMOVE_BUILD = rm -rf "$(BUILD_DIR)"
endif


# -----------------------------------------------------------------------------
# Targets
# -----------------------------------------------------------------------------

.PHONY: all clean rebuild size dump flash debug print-sources help

all: $(ELF) $(HEX) $(BIN)


# -----------------------------------------------------------------------------
# Compile C source files
#
# Important: the command lines below must begin with a real TAB.
# -----------------------------------------------------------------------------

$(BUILD_DIR)/%.o: %.c Makefile
	@$(MKDIR_P)
	@echo Compiling $<
	$(CC) $(CFLAGS) -c $< -o $@


# -----------------------------------------------------------------------------
# Compile assembly source files
# -----------------------------------------------------------------------------

$(BUILD_DIR)/%.o: %.s Makefile
	@$(MKDIR_P)
	@echo Assembling $<
	$(AS) $(ASFLAGS) -c $< -o $@


# -----------------------------------------------------------------------------
# Link ELF
# -----------------------------------------------------------------------------

$(ELF): $(OBJECTS) $(LDSCRIPT) Makefile
	@$(MKDIR_P)
	@echo Linking $@
	$(CC) $(OBJECTS) $(LDFLAGS) $(LIBS) -o $@
	$(SIZE) $@


# -----------------------------------------------------------------------------
# Generate Intel HEX
# -----------------------------------------------------------------------------

$(HEX): $(ELF)
	@echo Generating $@
	$(OBJCOPY) -O ihex $< $@


# -----------------------------------------------------------------------------
# Generate raw binary
# -----------------------------------------------------------------------------

$(BIN): $(ELF)
	@echo Generating $@
	$(OBJCOPY) -O binary -S $< $@


# -----------------------------------------------------------------------------
# Firmware size
# -----------------------------------------------------------------------------

size: $(ELF)
	$(SIZE) -A $(ELF)
	$(SIZE) $(ELF)


# -----------------------------------------------------------------------------
# Disassembly
# -----------------------------------------------------------------------------

dump: $(ELF)
	@echo Generating $(DUMP)
	$(OBJDUMP) -h -S $(ELF) > $(DUMP)
	@echo Created $(DUMP)


# -----------------------------------------------------------------------------
# Flash with STM32CubeProgrammer
#
# STM32_Programmer_CLI.exe must be present in PATH.
#
# Alternatively:
#   mingw32-make flash STM32_PROGRAMMER='"C:/full/path/STM32_Programmer_CLI.exe"'
# -----------------------------------------------------------------------------

STM32_PROGRAMMER ?= STM32_Programmer_CLI.exe

flash: $(ELF)
	$(STM32_PROGRAMMER) -c port=SWD -w $(ELF) -v -rst


# -----------------------------------------------------------------------------
# Start GDB
#
# A GDB server must already be running for target communication.
# -----------------------------------------------------------------------------

debug: $(ELF)
	$(GDB) $(ELF)


# -----------------------------------------------------------------------------
# Clean and rebuild
# -----------------------------------------------------------------------------

clean:
	$(REMOVE_BUILD)

rebuild: clean all


# -----------------------------------------------------------------------------
# Display files selected for compilation
# -----------------------------------------------------------------------------

print-sources:
	@echo.
	@echo Core sources:
	@$(foreach src,$(CORE_SOURCES),echo $(src) &)
	@echo.
	@echo USB Host sources:
	@$(foreach src,$(USB_HOST_SOURCES),echo $(src) &)
	@echo.
	@echo HAL sources:
	@$(foreach src,$(HAL_SOURCES),echo $(src) &)


# -----------------------------------------------------------------------------
# Help
# -----------------------------------------------------------------------------

help:
	@echo.
	@echo STM32F407VG Build Commands
	@echo.
	@echo   mingw32-make               Build ELF, HEX and BIN
	@echo   mingw32-make -j4           Build with four parallel jobs
	@echo   mingw32-make clean         Delete the build directory
	@echo   mingw32-make rebuild       Clean and rebuild
	@echo   mingw32-make size          Display firmware size
	@echo   mingw32-make dump          Generate disassembly
	@echo   mingw32-make flash         Flash through ST-LINK SWD
	@echo   mingw32-make debug         Open ELF with ARM GDB
	@echo   mingw32-make print-sources Display compiled source files
	@echo.


# -----------------------------------------------------------------------------
# Dependency files
#
# These cause source files to rebuild when included headers change.
# -----------------------------------------------------------------------------

-include $(DEPS)