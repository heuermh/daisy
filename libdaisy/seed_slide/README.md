# seed_slide (libDaisy)

Pitch shifter for a Daisy Seed with the MA&I pcb board, built with libDaisy. It is the same effect as
[`../patch_init_pitshift`](../patch_init_pitshift), using its STK `PitShift` port [`pitshift.h`](../patch_init_pitshift/pitshift.h),
with the shift snapped to musical intervals and a chaotic LFO in place of the shift CV.

The MA&I pcb board controls and LEDs are wrapped by `MplsArtIndustrySeed` in [`../mplsartindustry`](../mplsartindustry).


## Chaotic LFO

The LFO is the Apathy or Inertia circuit of the [Nonlinearcircuits Triple Sloth](https://www.nonlinearcircuits.com/modules/p/triple-sloth),
by Andrew Fitch, simulated by [`SlothCircuit.hpp`](SlothCircuit.hpp), by Don Cross. The file is copied unmodified from
the VCV Rack Nonlinearcircuits plugin, [mhetrick/nonlinearcircuits](https://github.com/mhetrick/nonlinearcircuits),
licensed [CC0-1.0](https://github.com/mhetrick/nonlinearcircuits/blob/master/LICENSE.txt). The circuit analysis and
derivation are described at [cosinekitty/sloth](https://github.com/cosinekitty/sloth/blob/main/README.md).

* Apathy and Inertia are the Torpor circuit slowed down ~3.6x and ~100x. Their X outputs swing about -2.4 to +2.4 V,
  Apathy crossing zero every ~11 s on average, and Inertia every ~5 minutes.
* -2.5 to +2.5 V is scaled to -1.0 to 1.0, so the LFO adds up to 1 semitone up or down to the shift at full depth.
* Both simulations run once per audio block, ~1 kHz at the default block size, so switching between them does not
  restart either.


## Memory

* The program is ~100 KB. It runs from SRAM via the Daisy bootloader (`APP_TYPE = BOOT_SRAM`): the bootloader
  copies it from QSPI flash to SRAM at boot. This keeps the bootloader installed for the ChucK sketches, so
  you can switch between them with `make program-dfu` alone.


## Build and flash

The same as [`../seed_chuck`](../seed_chuck/README.md); replace `seed_chuck` with `seed_slide`. Override the location
of `pitshift.h` with `make PITSHIFT_DIR=...`, if necessary.


## Usage

* POT1 (A1/D16) sets the pitch shift, snapping to an octave, major 6th, 5th, or major 3rd down, no shift at center, or
  a major 3rd, 5th, major 6th, or octave up; the knob travel is divided equally between the nine intervals
* POT2 (A2/D17) sets the LFO depth, from none to 1 semitone up or down
* POT3 (A3/D18) sets the wet/dry mix, equal power
* SW1 (D10) switches the LFO rate between Apathy and Inertia; LED1 (D22) shows Apathy, LED2 (D23, DAC OUT 1) shows
  Inertia
* The output is soft clipped
* USB serial prints audio callback CPU load once per second
