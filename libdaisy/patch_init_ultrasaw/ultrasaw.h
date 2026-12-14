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

#include <cmath>
#include "daisysp.h"

// Ultrasaw, adapted from LiCK lick/synth/Ultrasaw.ck, without the ADSR
//
// inspired by
// https://atosynth.blogspot.com/2016/07/the-ultrasaw-explained.html
//
// Implemented as a saw mixed with two copies of itself whose phase is swept
// +/- half a cycle by sine LFOs, the first at a fixed 1.0 Hz, the second at lfoRate.
//
// DaisySP Oscillator band limits its saw with polyBLEP. Each Oscillator keeps its own
// phase, which would drift apart in float, so all three saws are reset each sample to one
// shared phase, plus the LFO offset for the phased saws. Their frequency only sets the phase
// step polyBLEP expects, including the LFO's change in offset.
class Ultrasaw {
public:
  void Init(float sampleRate) {
    this->sampleRate = sampleRate;
    phase = 0.0f;
    lastOffset1 = 0.0f;
    lastOffset2 = 0.0f;

    saw.Init(sampleRate);
    phasedSaw1.Init(sampleRate);
    phasedSaw2.Init(sampleRate);

    saw.SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);
    phasedSaw1.SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);
    phasedSaw2.SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);

    saw.SetAmp(1.0f);
    phasedSaw1.SetAmp(PHASED_SAW_GAIN);
    phasedSaw2.SetAmp(PHASED_SAW_GAIN);

    // LFOs output the phase offset in cycles
    lfo1.Init(sampleRate);
    lfo2.Init(sampleRate);
    lfo1.SetWaveform(daisysp::Oscillator::WAVE_SIN);
    lfo2.SetWaveform(daisysp::Oscillator::WAVE_SIN);
    lfo1.SetAmp(PHASE_SWING_CYCLES);
    lfo2.SetAmp(PHASE_SWING_CYCLES);
    lfo1.SetFreq(LFO1_RATE_HZ);

    SetFreq(220.0f);
    SetAmount(1.0f);
    SetLfoRate(0.1f);
  }

  void SetFreq(float f) {
    freq = f;
    phaseInc = f / sampleRate;
    saw.SetFreq(f);
  }

  void SetAmount(float f) {
    amount = f;
    // keep loudness within ~2 dB of a plain saw, average power is 1 + amount^2 if the saws were uncorrelated
    mixGain = 1.0f / sqrtf(1.0f + f * f);
  }

  void SetLfoRate(float f) {
    lfo2.SetFreq(f);
  }

  inline float Process() {
    float offset1 = lfo1.Process();
    float offset2 = lfo2.Process();

    saw.Reset(phase);
    phasedSaw1.Reset(daisysp::fastmod1f(phase + offset1));
    phasedSaw2.Reset(daisysp::fastmod1f(phase + offset2));

    // phase step into this sample, polyBLEP can't handle a negative step
    phasedSaw1.SetFreq(fmaxf(0.0f, phaseInc + offset1 - lastOffset1) * sampleRate);
    phasedSaw2.SetFreq(fmaxf(0.0f, phaseInc + offset2 - lastOffset2) * sampleRate);
    lastOffset1 = offset1;
    lastOffset2 = offset2;

    float phased = phasedSaw1.Process() + phasedSaw2.Process();
    float out = mixGain * (saw.Process() + amount * phased);

    phase += phaseInc;
    if (phase >= 1.0f) {
      phase -= 1.0f;
    }
    return out;
  }

private:
  static constexpr float PHASE_SWING_CYCLES = 0.5f;
  static constexpr float PHASED_SAW_GAIN = 0.5f;
  static constexpr float LFO1_RATE_HZ = 1.0f;

  daisysp::Oscillator saw;
  daisysp::Oscillator phasedSaw1;
  daisysp::Oscillator phasedSaw2;
  daisysp::Oscillator lfo1;
  daisysp::Oscillator lfo2;

  float sampleRate;
  float phase;
  float phaseInc;
  float lastOffset1;
  float lastOffset2;
  float freq;
  float amount;
  float mixGain;
};
