/*

    mplsartindustry/daisy
    Copyright (c) 2024-2026 held jointly by the individual authors.

    This file is part of mplsartindustry/daisy.

    mplsartindustry/daisy is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    mplsartindustry/daisy is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with mplsartindustry/daisy.  If not, see <http://www.gnu.org/licenses/>.

*/
#pragma once

#include <cstdint>
#include "daisy.h"

// DFU trigger, for make auto-dfu, works on any Daisy board that logs over the internal USB port, like the Daisy Seed
// and Daisy Patch SM
//
// A 'D' byte received over USB serial resets into the Daisy bootloader (DFU) with no timeout, so auto-dfu can flash
// without pressing the BOOT and RESET buttons. The USB receive callback runs in interrupt context, so it only sets
// a flag, and the reset happens in the main loop.
//
//   hw.StartLog(false);
//   EnableDfuTrigger();
//   ...
//   while (1) {
//     ProcessDfuTrigger();
//     System::Delay(100);
//   }

namespace mplsartindustry {

namespace detail {

// one flag shared by every translation unit, a function local static in an inline function
inline volatile bool & dfuRequested() {
  static volatile bool requested = false;
  return requested;
}

inline void onUsbReceive(uint8_t * buffer, uint32_t * length) {
  for (uint32_t i = 0; i < *length; i++) {
    if (buffer[i] == 'D') {
      dfuRequested() = true;
    }
  }
}

} // namespace detail

/** Listens on USB serial for a 'D' byte, sent by `make auto-dfu`; call after StartLog(). */
inline void EnableDfuTrigger() {
  // the receive callback is global in libDaisy, any UsbHandle registers it
  daisy::UsbHandle usb;
  usb.SetReceiveCallback(detail::onUsbReceive, daisy::UsbHandle::FS_INTERNAL);
}

/** Call from the main loop, resets into the Daisy bootloader (DFU) once a 'D' byte has been received. */
inline void ProcessDfuTrigger() {
  if (detail::dfuRequested()) {
    // stays in the bootloader until flashed, rather than its 2 s grace period
    daisy::System::ResetToBootloader(daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
  }
}

} // namespace mplsartindustry
