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
#include <cstddef>
#include <cstdint>
#include "daisysp.h"

// Supersaw, adapted from arduino/patch_init_saw7
//
// offsets and curves from Szabo
// https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf

constexpr size_t SAWS = 7;
constexpr size_t CENTER = 3;

// Szabo 3.1 Detune, table 1, frequency offsets relative to freq at full detune
constexpr float OFFSETS[SAWS] = {
  -0.11002313f, -0.06288439f, -0.01952356f, 0.0f, 0.01991221f, 0.06216538f, 0.10745242f
};

// Szabo 3.1 Detune, detune curve coefficients, highest degree first
constexpr double DETUNE[12] = {
  10028.7312891634, -50818.8652045924, 111363.4808729368, -138150.6761080548, 106649.6679158292, -53046.9642751875,
  17019.9518580080, -3425.0836591318, 404.2703938388, -24.1878824391, 0.6717417634, 0.0030115596
};

// Szabo 3.3 Shape, the sum goes through a high pass filter that tracks the fundamental
// HIGH_PASS_ORDER is 0 for no filter, 1 for a one pole filter, or 2 for a state variable filter with no resonance
template <size_t HIGH_PASS_ORDER = 2>
class Supersaw {
public:
  // seed the phase randomizer, any value, e.g. from the hardware random number generator
  void Init(float sampleRate, uint32_t seed) {
    this->sampleRate = sampleRate;

    // xorshift state must not be zero
    state = seed != 0 ? seed : 1;
    // discard the first outputs, which are similar for similar seeds
    for (size_t i = 0; i < 8; i++) {
      RandomInt();
    }

    for (size_t i = 0; i < SAWS; i++) {
      saws[i].Init(sampleRate);
      saws[i].SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);
    }
    RandomizePhase();

    onePole.Init();
    onePole.SetFilterMode(daisysp::OnePole::FILTER_MODE_HIGH_PASS);

    // resonance 0.0 is damping 2.0, Q 0.5, critically damped with no peak at the cutoff
    svf.Init(sampleRate);
    svf.SetRes(0.0f);

    SetFreq(220.0f);
    SetDetune(0.0f);
    SetMix(0.0f);
  }

  void SetFreq(float f) {
    freq = f;
    UpdateFreqs();

    // high pass cutoff at the fundamental, the center saw
    if (HIGH_PASS_ORDER == 1) {
      onePole.SetFrequency(f / sampleRate);
    }
    else if (HIGH_PASS_ORDER == 2) {
      svf.SetFreq(f);
    }
  }

  // detune, 0.0 to 1.0, mapped to the offset scale by the detune curve
  void SetDetune(float d) {
    detune = DetuneCurve(d);
    UpdateFreqs();
  }

  // mix between center and side saws, 0.0 to 1.0
  void SetMix(float m) {
    float side = SideMix(m);
    for (size_t i = 0; i < SAWS; i++) {
      saws[i].SetAmp(i == CENTER ? CenterMix(m) : side);
    }
  }

  // Szabo 3.4 Phase, randomize the phase of all saws, as on each note trigger
  void RandomizePhase() {
    for (size_t i = 0; i < SAWS; i++) {
      saws[i].Reset(RandomFloat());
    }
  }

  // inline, called once per sample
  inline float Process() {
    float out = 0.0f;
    for (size_t i = 0; i < SAWS; i++) {
      out += saws[i].Process();
    }

    if (HIGH_PASS_ORDER == 1) {
      return onePole.Process(out);
    }
    else if (HIGH_PASS_ORDER == 2) {
      svf.Process(out);
      return svf.High();
    }
    return out;
  }

private:
  // xorshift32, Marsaglia 2003
  uint32_t RandomInt() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }

  // 0.0 to just under 1.0, from the top 24 bits, exact in float
  float RandomFloat() {
    return static_cast<float>(RandomInt() >> 8) * (1.0f / 16777216.0f);
  }

  void UpdateFreqs() {
    for (size_t i = 0; i < SAWS; i++) {
      saws[i].SetFreq((1.0f + OFFSETS[i] * detune) * freq);
    }
  }

  // Szabo 3.2 Mix, first degree fit of the center oscillator amplitude, y = -0.55366*x + 0.99785
  static float CenterMix(float m) {
    if (m < 0.0f) {
      return 1.0f;
    }
    else if (m > 1.0f) {
      return 0.44419f;
    }
    return -0.55366f * m + 0.99785f;
  }

  // Szabo 3.2 Mix, second degree fit of the side oscillator amplitude, y = -0.73764*x^2 + 1.2841*x + 0.044372
  static float SideMix(float m) {
    if (m < 0.0f) {
      return 0.0f;
    }
    else if (m > 1.0f) {
      return 0.590832f;
    }
    return -0.73764f * m * m + 1.2841f * m + 0.044372f;
  }

  // Szabo 3.1 Detune, 11th degree polyfit of the actual detune amount against the detune control,
  //
  // y = 10028.7312891634*x^11 - 50818.8652045924*x^10 + 111363.4808729368*x^9 - 138150.6761080548*x^8 +
  //     106649.6679158292*x^7 - 53046.9642751875*x^6 + 17019.9518580080*x^5 - 3425.0836591318*x^4 +
  //     404.2703938388*x^3 - 24.1878824391*x^2 + 0.6717417634*x + 0.0030115596
  //
  // evaluated in double, the large coefficients cancel and float is off by up to 0.017 near 1.0, once per block
  static float DetuneCurve(float d) {
    // y is 0.003 at 0.0, below the knob noise snap to no detune
    if (d < 0.0005f) {
      return 0.0f;
    }
    double x = d > 1.0f ? 1.0 : static_cast<double>(d);
    double y = 0.0;
    for (size_t i = 0; i < sizeof(DETUNE) / sizeof(DETUNE[0]); i++) {
      y = y * x + DETUNE[i];
    }
    return static_cast<float>(y);
  }

  static_assert(HIGH_PASS_ORDER <= 2, "HIGH_PASS_ORDER must be 0, 1, or 2");

  daisysp::Oscillator saws[SAWS];
  daisysp::OnePole onePole;
  daisysp::Svf svf;

  uint32_t state;
  float sampleRate;
  float freq;
  float detune;
};
