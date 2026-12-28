# auto-dfu, flash a sketch without pressing the BOOT and RESET buttons
#
# Sends a 'D' byte to the running sketch over USB serial, which resets it into the Daisy bootloader (DFU) with
# no timeout, then waits for the bootloader to appear and flashes it, like program-dfu. The running sketch must
# call hw.EnableDfuTrigger() after hw.StartLog(), and hw.ProcessDfuTrigger() in its main loop.
#
# Include after the libDaisy core Makefile:
#
#   include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk
#
# Usage:
#
#   make auto-dfu                               # the only /dev/cu.usbmodem* port, if there is exactly one
#   make auto-dfu PORT=/dev/cu.usbmodemXXXX     # a specific port
#
# Without a port, or if the running sketch has no DFU trigger, auto-dfu waits for the bootloader, so pressing
# the buttons still works. On macOS use /dev/cu.usbmodem* (callout), not /dev/tty.usbmodem*, which blocks on
# open waiting for carrier detect.

USB_MODEM_PORTS := $(wildcard /dev/cu.usbmodem*)
PORT ?= $(if $(word 2,$(USB_MODEM_PORTS)),,$(USB_MODEM_PORTS))

auto-dfu:
ifneq ($(PORT),)
	@echo "Sending DFU trigger to $(PORT)"
	printf D > $(PORT)
else ifneq ($(word 2,$(USB_MODEM_PORTS)),)
	@echo "More than one USB serial port, set PORT to one of: $(USB_MODEM_PORTS)"
	@echo "Waiting for the bootloader..."
else
	@echo "No USB serial port, waiting for the bootloader (hold BOOT, press RESET)..."
endif
	dfu-util -w -a 0 -s $(FLASH_ADDRESS):leave -D $(BUILD_DIR)/$(TARGET_BIN) -d ,0483:$(USBPID)

.PHONY: auto-dfu
