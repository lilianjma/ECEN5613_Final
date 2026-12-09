# Author:       Lilian Ma
# Project:      split_flap_display
# Year:         Fall 2026
# Class:        ECEN 5613
# References:

# ---------------------------------------------------------------------------
# Project Defines
# ---------------------------------------------------------------------------

TARGET      = split_flap_display
SRC_DIR     = src
BUILD_DIR   = build

# Device Setup
# Get-PnpDevice -PresentOnly -Class Ports |  Select-Object Status, FriendlyName, InstanceId
FLASH_PORT      ?= COM10
FLASH_DEVICE    ?= AT89C51RC2
FLASH_BAUD      ?= 9600
PUTTY           ?= C:/Program Files/PuTTY/putty.exe
PAULMON_HEX     ?= ./resources/combined.hex

# Detect the host unless a platform is explicitly selected.
ifeq ($(origin MAC),undefined)
ifeq ($(OS),Windows_NT)
MAC := 0
else ifeq ($(shell uname -s),Darwin)
MAC := 1
else
MAC := 0
endif
endif

# Code Configuration
DEBUG               ?= 1
DEBUGPORT_ENABLE    ?= 0

# ---------------------------------------------------------------------------
# Files
# ---------------------------------------------------------------------------
HEADERS = $(wildcard include/*.h)

# Compile all C source files currently in the source directory.
SOURCES = $(wildcard $(SRC_DIR)/*.c)

OBJECTS  = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.rel)

# ---------------------------------------------------------------------------
# SDCC Set Up: Host platform is detected automatically; MAC=1 can override it.
# ---------------------------------------------------------------------------

ifeq ($(MAC),1)
SDCC_DIR        = /Users/lilian/sdcc/bin
SDCC            = $(SDCC_DIR)/sdcc
PACKIHX         = $(SDCC_DIR)/packihx
BATCHISP        ?= batchisp
MKDIR           = mkdir -p
CLEAN           = rm -rf
else
SDCC            = sdcc
PACKIHX         = packihx
BATCHISP        ?= "C:/Program Files (x86)/Atmel/Flip 3.4.7/bin/batchisp.exe"
MKDIR           = mkdir
CLEAN           = rmdir /s /q
endif

# ---------------------------------------------------------------------------
# Compiler and linker settings
# ---------------------------------------------------------------------------

CFLAGS = -mmcs51 \
         --std-sdcc99 \
         --model-large \
         -I$(SRC_DIR) \
         -Iinclude \
         -DDEBUG=$(DEBUG) \
         -DDEBUGPORT_ENABLE=$(DEBUGPORT_ENABLE)

LDFLAGS = -mmcs51 \
          --model-large \
          --out-fmt-ihx \
          --code-loc 0x2000 \
          --code-size 0x6000 \
          --xram-loc 0x0001 \
          --xram-size 0x7FFE \

IHX = $(BUILD_DIR)/$(TARGET).ihx
HEX = $(BUILD_DIR)/$(TARGET).hex
ZERO_IHX = $(BUILD_DIR)/$(TARGET)_at_zero.ihx
ZERO_HEX = $(BUILD_DIR)/$(TARGET)_at_zero.hex
ZERO_LDFLAGS = -mmcs51 \
               --model-large \
               --out-fmt-ihx \
               --code-loc 0x0000 \
               --code-size 0x8000 \
               --xram-loc 0x0001 \
               --xram-size 0x7FFE

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------

.PHONY: all clean flash flash-putty flash-paulmon flash-at-zero putty open-putty

all: $(HEX)

# Create build directory
$(BUILD_DIR):
	$(MKDIR) $(BUILD_DIR)

# Compile each C file separately
$(BUILD_DIR)/%.rel: $(SRC_DIR)/%.c $(HEADERS) | $(BUILD_DIR)
	$(SDCC) $(CFLAGS) -c $< -o $@

# Link all .rel object files
$(IHX): $(OBJECTS)
	$(SDCC) $(LDFLAGS) $(OBJECTS) -o $@

# Link a separate image with its reset vector and application at address zero.
$(ZERO_IHX): $(OBJECTS)
	$(SDCC) $(ZERO_LDFLAGS) $(OBJECTS) -o $@

# Convert IHX to standard Intel HEX
$(HEX): $(IHX)
	$(PACKIHX) < $< > $@

$(ZERO_HEX): $(ZERO_IHX)
	$(PACKIHX) < $< > $@

# Fully erase the device, then install the Paulmon image.
flash-paulmon: $(PAULMON_HEX)
	$(BATCHISP) -device $(FLASH_DEVICE) -hardware RS232 -port $(FLASH_PORT) -baudrate $(FLASH_BAUD) -operation erase f memory flash blankcheck loadbuffer $(PAULMON_HEX) program verify start reset 1

# Program only addresses present in the application HEX; do not erase flash.
flash: $(HEX)
	$(BATCHISP) -device $(FLASH_DEVICE) -hardware RS232 -port $(FLASH_PORT) -baudrate $(FLASH_BAUD) -operation loadbuffer $(HEX) program verify start reset 1

# Rebuild at address zero, erase the full device (including Paulmon), and program split_flap_display.
flash-no-paulmon: $(ZERO_HEX)
	powershell -NoProfile -Command "$$p = @(Get-Process -Name putty -ErrorAction SilentlyContinue); if ($$p.Count -gt 0) { $$ids = $$p.Id; Stop-Process -Id $$ids -Force -ErrorAction Stop; Wait-Process -Id $$ids -ErrorAction Stop }; exit 0"
	$(BATCHISP) -device $(FLASH_DEVICE) -hardware RS232 -port $(FLASH_PORT) -baudrate $(FLASH_BAUD) -operation erase f memory flash blankcheck loadbuffer $(ZERO_HEX) program verify start reset 1

# Open PuTTY directly on the configured serial port.
open-putty:
	@start "" "$(PUTTY)" -serial $(FLASH_PORT) -sercfg $(FLASH_BAUD),8,n,1,N

# Close PuTTY, flash the application, then reopen PuTTY on the configured serial port.
flash-putty: $(HEX)
	powershell -NoProfile -Command "$$p = @(Get-Process -Name putty -ErrorAction SilentlyContinue); if ($$p.Count -gt 0) { $$ids = $$p.Id; Stop-Process -Id $$ids -Force -ErrorAction Stop; Wait-Process -Id $$ids -ErrorAction Stop }; exit 0"
	$(BATCHISP) -device $(FLASH_DEVICE) -hardware RS232 -port $(FLASH_PORT) -baudrate $(FLASH_BAUD) -operation loadbuffer $(HEX) program verify start reset 1
	$(MAKE) open-putty

# Remove generated files
clean:
	$(CLEAN) $(BUILD_DIR)
