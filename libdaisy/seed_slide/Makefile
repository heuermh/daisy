# Project Name
TARGET = seed_slide

# run from SRAM via the Daisy bootloader
APP_TYPE = BOOT_SRAM

# Library Locations
LIBDAISY_DIR ?= ../libDaisy
MPLSARTINDUSTRY_DIR ?= ../mplsartindustry
PITSHIFT_DIR ?= ../patch_init_pitshift

# Sources
CPP_SOURCES = seed_slide.cpp $(MPLSARTINDUSTRY_DIR)/mplsartindustry_seed.cpp

# MA&I pcb board
C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)

# PitShift, header only
C_INCLUDES += -I$(PITSHIFT_DIR)

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# make auto-dfu, flash without pressing the BOOT and RESET buttons
include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk
