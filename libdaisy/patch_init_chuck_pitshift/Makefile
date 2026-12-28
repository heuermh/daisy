# Project Name
TARGET = patch_init_chuck_pitshift

# ChucK core is ~1.2 MB, too large for internal flash; run from QSPI via the Daisy bootloader
APP_TYPE = BOOT_QSPI

# Library Locations
LIBDAISY_DIR ?= ../libDaisy
CHUCK_DIR ?= ../chuck
MPLSARTINDUSTRY_DIR ?= ../mplsartindustry

# Sources
CHUCK_CPP_SOURCES = $(filter-out $(CHUCK_DIR)/sdram_heap.cpp,$(wildcard $(CHUCK_DIR)/*.cpp))
CHUCK_C_SOURCES = $(wildcard $(CHUCK_DIR)/*.c)

# Note: add sketch sources here
CPP_SOURCES = patch_init_chuck_pitshift.cpp $(CHUCK_DIR)/sdram_heap.cpp $(CHUCK_CPP_SOURCES)
C_SOURCES = $(CHUCK_C_SOURCES)

# Note: add ChucK source here
# ChucK program, wrapped in a C++ raw string literal at build time
CHUCK_PROGRAM = patch_init_chuck_pitshift.ck
C_INCLUDES += -I$(BUILD_DIR)

# ChucK core, embedded configuration
C_INCLUDES += -I$(CHUCK_DIR)
C_DEFS += -D__CHUCK_EMBEDDED__
CPP_STANDARD = -std=gnu++17

# Note: uncomment to allow printf formatting in ChucK <<< >>> log messages
#LDFLAGS += -u _printf_float

# DFU trigger, for make auto-dfu
C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# make auto-dfu, flash without pressing the BOOT and RESET buttons
include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk

# silence warnings from upstream ChucK sources
CHUCK_OBJECTS = $(addprefix $(BUILD_DIR)/,$(notdir $(CHUCK_CPP_SOURCES:.cpp=.o) $(CHUCK_C_SOURCES:.c=.o)))
$(CHUCK_OBJECTS): CFLAGS += -w

# generate $(BUILD_DIR)/patch_init_chuck_pitshift_ck.h from the ChucK program
$(BUILD_DIR)/patch_init_chuck_pitshift_ck.h: $(CHUCK_PROGRAM) Makefile | $(BUILD_DIR)
	{ printf 'R"CHUCK('; cat $<; printf ')CHUCK"\n'; } > $@

$(BUILD_DIR)/patch_init_chuck_pitshift.o: $(BUILD_DIR)/patch_init_chuck_pitshift_ck.h
