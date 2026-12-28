# mplsartindustry (libDaisy)

`MplsArtIndustrySeed` wraps a Daisy Seed on the MA&I pcb board, in [`mplsartindustry_seed.h`](mplsartindustry_seed.h).
It extends `DaisySeed`, so all of the `DaisySeed` API is available, and adds the board's controls and LEDs.

| Member | Class | Pin | Notes |
|---|---|---|---|
| `pot1` | `Potentiometer` | A1/D16 | `Parameter` over `AnalogControl`, range 0.0 to 1.0 until `SetRange()` |
| `pot2` | `Potentiometer` | A2/D17 | |
| `pot3` | `Potentiometer` | A3/D18 | |
| `sw1` | `Toggle` | D10 | `On()`, `Changed()` |
| `fs1` | `Footswitch` | D24 | `Pressed()`, `RisingEdge()`, `FallingEdge()`, `TimeHeldMs()` |
| `led1` | `DigitalLed` | D22 | GPIO, `Set(bool)`, `Toggle()` |
| `led2` | `AnalogLed` | D23, DAC OUT 1 | `Set(float)`, 0.0 is off, (0.0, 1.0] maps to 0.55 to 1.0 of 3.3 V, where the LED is visible |


Static `HardClip(x)` and `SoftClip(x)` clip audio samples to [-1.0, 1.0].


## Usage

```cpp
#include "mplsartindustry_seed.h"

using namespace daisy;
using namespace mplsartindustry;

MplsArtIndustrySeed hw;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
  hw.ProcessAllControls();

  hw.led1.Set(hw.sw1.On());
  hw.led2.Set(hw.pot1.Value());
  ...
}

int main(void) {
  // initializes the Seed, SDRAM, ADC, DAC, controls, and LEDs
  hw.Init();

  // set the sample rate and block size through hw, which keeps the pots' update rate in sync
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  hw.pot1.SetRange(1.0f, 2000.0f, Parameter::EXPONENTIAL);

  hw.StartAudio(audioCallback);
  ...
}
```


## Build

Add the directory and source to the sketch Makefile:

```make
MPLSARTINDUSTRY_DIR ?= ../mplsartindustry

CPP_SOURCES = sketch.cpp $(MPLSARTINDUSTRY_DIR)/mplsartindustry_seed.cpp
C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)
```

See [`../seed_chuck`](../seed_chuck) for an example.


## auto-dfu

`make auto-dfu` flashes a sketch without pressing the BOOT and RESET buttons on the Seed. It sends a `D` byte to the
running sketch over USB serial, which resets it into the Daisy bootloader with no timeout, then waits for the
bootloader with `dfu-util -w` and flashes like `program-dfu`. It works with the Daisy bootloader app types,
`BOOT_SRAM` and `BOOT_QSPI`, on the Daisy Seed and the Daisy Patch SM (Patch.Init()).

In the sketch, listen for the trigger after starting USB serial, and check for it in the main loop. With
`MplsArtIndustrySeed`, use its methods:

```cpp
  hw.StartLog(false);
  hw.EnableDfuTrigger();
  ...
  while (1) {
    hw.ProcessDfuTrigger();
    System::Delay(100);
    ...
  }
```

With any other board, like `DaisyPatchSM` for Patch.Init(), include the header only
[`dfu_trigger.h`](dfu_trigger.h) and use its free functions:

```cpp
#include "dfu_trigger.h"
  ...
  DaisyPatchSM::StartLog(false);
  mplsartindustry::EnableDfuTrigger();
  ...
  while (1) {
    mplsartindustry::ProcessDfuTrigger();
    System::Delay(100);
    ...
  }
```

The sketch Makefile needs the include path, `C_INCLUDES += -I$(MPLSARTINDUSTRY_DIR)`, but no extra sources.

In the sketch Makefile, include [`auto_dfu.mk`](auto_dfu.mk) after the libDaisy core Makefile:

```make
include $(SYSTEM_FILES_DIR)/Makefile
include $(MPLSARTINDUSTRY_DIR)/auto_dfu.mk
```

Then:

```bash
make auto-dfu                               # the only /dev/cu.usbmodem* port, if there is exactly one
make auto-dfu PORT=/dev/cu.usbmodemXXXX     # a specific port
```

* With no port, more than one port, or a running sketch without the trigger, `auto-dfu` waits for the bootloader,
  so holding BOOT and pressing RESET still works.
* On macOS use `/dev/cu.usbmodem*` (callout), not `/dev/tty.usbmodem*`, which blocks on open waiting for carrier
  detect.
* Any `D` typed into a serial monitor also resets into the bootloader, which then waits to be flashed.
* `auto-dfu` doesn't build first, run `make` before it.
