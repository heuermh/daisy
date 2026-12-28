# Project Name
TARGET = seed_phasing_delay

# run from SRAM via the Daisy bootloader
APP_TYPE = BOOT_SRAM

# Library Locations
LIBDAISY_DIR ?= ../libDaisy
DAISYSP_DIR ?= ../DaisySP
MPLSARTINDUSTRY_DIR ?= ../mplsartindustry

# Sources
CPP_SOURCES = seed_phasing_delay.cpp $(MPLSARTINDUSTRY_DIR)/mplsartindustry_seed.cpp

# MA&I pcb board
C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# make auto-dfu, flash without pressing the BOOT and RESET buttons
include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk
