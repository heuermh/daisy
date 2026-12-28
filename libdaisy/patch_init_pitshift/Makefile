# Project Name
TARGET = patch_init_pitshift

# run from SRAM via the Daisy bootloader
APP_TYPE = BOOT_SRAM

# Library Locations
LIBDAISY_DIR ?= ../libDaisy
MPLSARTINDUSTRY_DIR ?= ../mplsartindustry

# Sources
CPP_SOURCES = patch_init_pitshift.cpp

# DFU trigger, for make auto-dfu
C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# make auto-dfu, flash without pressing the BOOT and RESET buttons
include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk
