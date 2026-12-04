# seed_slide (libDaisy)

Pitch shifter for a Daisy Seed with the MA&I pcb board, built with libDaisy. It is the same effect as
[`../patch_init_pitshift`](../patch_init_pitshift), using its STK `PitShift` port [`pitshift.h`](../patch_init_pitshift/pitshift.h),
with a chaotic LFO in place of the shift CV.

The MA&I pcb board controls and LEDs are wrapped by `MplsArtIndustrySeed` in [`../mplsartindustry`](../mplsartindustry).


## Chaotic LFO

The LFO is the Apathy circuit of the [Nonlinearcircuits Triple Sloth](https://www.nonlinearcircuits.com/modules/p/triple-sloth),
by Andrew Fitch, simulated by [`SlothCircuit.hpp`](SlothCircuit.hpp), by Don Cross. The file is copied unmodified from
the VCV Rack Nonlinearcircuits plugin, [mhetrick/nonlinearcircuits](https://github.com/mhetrick/nonlinearcircuits),
licensed [CC0-1.0](https://github.com/mhetrick/nonlinearcircuits/blob/master/LICENSE.txt). The circuit analysis and
derivation are described at [cosinekitty/sloth](https://github.com/cosinekitty/sloth/blob/main/README.md).

* The simulation runs once per audio block, ~1 kHz at the default block size, and keeps running while the LFO is
  switched off.
* Apathy is the Torpor circuit slowed down ~3.6x. The X output swings about -2.4 to +2.4 V, crossing zero every ~11 s
  on average. -2.5 to +2.5 V is scaled to -1.0 to 1.0, so the LFO adds up to 2 semitones up or down to the shift.


## Memory

* The program is ~100 KB. It runs from SRAM via the Daisy bootloader (`APP_TYPE = BOOT_SRAM`): the bootloader
  copies it from QSPI flash to SRAM at boot. This keeps the bootloader installed for the ChucK sketches, so
  you can switch between them with `make program-dfu` alone.


## Build and flash

The same as [`../seed_chuck`](../seed_chuck/README.md); replace `seed_chuck` with `seed_slide`. Override the location
of `pitshift.h` with `make PITSHIFT_DIR=...`, if necessary.


## Usage

* POT1 (A1/D16) sets the pitch shift, from down one semitone to up one semitone at full depth, with a detent of no shift
  over the center 10% of the knob travel
* POT2 (A2/D17) sets the depth, scaling the pitch shift from POT1 and the LFO, from no shift to full
* POT3 (A3/D18) sets the wet/dry mix, equal power
* SW1 (D10) switches the chaotic LFO on and off; LED1 (D22) shows the LFO on
* LED2 (D23, DAC OUT 1) brightness shows the LFO position while on
* POT1 and the LFO together shift at most 3 semitones up or down
* The output is soft clipped
* USB serial prints audio callback CPU load once per second
