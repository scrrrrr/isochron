# isochron – firmware build for the uO_C with a Teensy 4.0
#
#   make            builds build/isochron.hex (flash it with PJRC's Teensy Loader)
#   make clean      removes the build folder
#
# Needs the ARM compiler arm-none-eabi-gcc in the PATH. The PJRC Teensy libraries are in
# third_party/teensy; TEENSY=<folder> builds against another copy of them.
# Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE

VERSION ?= 0.9.0
TEENSY  ?= third_party/teensy
F_CPU   ?= 300000000  # the module hardware is laid out and tested for 300 MHz
BUILD   := build
CORE    := $(TEENSY)/cores/teensy4

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
CXX     := $(CROSS)g++
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size

CPU     := -mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-d16 -mthumb
DEFS    := -DF_CPU=$(F_CPU) -DUSB_SERIAL -DTEENSY_INIT_USB_DELAY_AFTER=0 -DLAYOUT_US_ENGLISH \
           -D__IMXRT1062__ -DARDUINO=10813 -DTEENSYDUINO=159 -DARDUINO_TEENSY40 \
           -DTT_VERSION=\"$(VERSION)\"
INC     := -Isrc -Ithird_party/ArduinoJson/src -I$(CORE) -I$(TEENSY)/SPI -I$(TEENSY)/EEPROM -I$(TEENSY)/LittleFS/src
COMMON  := -O2 -g $(CPU) $(DEFS) $(INC) -ffunction-sections -fdata-sections -MMD
CFLAGS  := $(COMMON)
CXXFLAGS:= $(COMMON) -std=gnu++17 -felide-constructors -fno-exceptions -fpermissive \
           -fno-rtti -Wno-error=narrowing
WARN    := -Wall -Wextra -Wno-unused-parameter
LDFLAGS := -Os -Wl,--gc-sections,--relax $(CPU) -T$(CORE)/imxrt1062.ld
LIBS    := -lm -lstdc++

APP_SRC := $(wildcard src/hal/*.cpp) $(wildcard src/ui/*.cpp) $(wildcard src/engine/*.cpp) $(wildcard src/app/isochron/*.cpp)
CORE_C  := $(wildcard $(CORE)/*.c)
CORE_CPP:= $(filter-out $(CORE)/main.cpp,$(wildcard $(CORE)/*.cpp)) $(CORE)/main.cpp

APP_OBJ := $(patsubst %.cpp,$(BUILD)/app/%.o,$(APP_SRC))
CORE_OBJ:= $(patsubst $(CORE)/%.c,$(BUILD)/core/%.o,$(CORE_C)) \
           $(patsubst $(CORE)/%.cpp,$(BUILD)/core/%.o,$(CORE_CPP))
LIB_OBJ := $(BUILD)/lib/SPI.o $(BUILD)/lib/LittleFS.o $(BUILD)/lib/lfs.o $(BUILD)/lib/lfs_util.o

ELF := $(BUILD)/isochron.elf
HEX := $(BUILD)/isochron.hex

all: $(HEX)

# The compiler flags (version included) as a file that only changes when they do:
# a new version number rebuilds every object of isochron.
FLAGS_STAMP := $(BUILD)/flags.txt
$(shell mkdir -p $(BUILD); echo '$(CXXFLAGS) $(WARN)' | cmp -s - $(FLAGS_STAMP) || echo '$(CXXFLAGS) $(WARN)' > $(FLAGS_STAMP))

$(BUILD)/app/%.o: %.cpp $(FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(WARN) -c $< -o $@

$(BUILD)/core/%.o: $(CORE)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w -c $< -o $@

$(BUILD)/core/%.o: $(CORE)/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -w -c $< -o $@

$(BUILD)/lib/SPI.o: $(TEENSY)/SPI/SPI.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -w -c $< -o $@

# LittleFS keeps the presets in the program flash.
LFS := $(TEENSY)/LittleFS/src
$(BUILD)/lib/LittleFS.o: $(LFS)/LittleFS.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -w -c $< -o $@

$(BUILD)/lib/%.o: $(LFS)/littlefs/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w -c $< -o $@

$(ELF): $(APP_OBJ) $(CORE_OBJ) $(LIB_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)
	$(SIZE) $@

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
.PHONY: all clean
